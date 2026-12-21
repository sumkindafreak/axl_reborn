// AXL PTT review build. Waveshare ESP32-P4-WIFI6-DEV-KIT only.
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <driver/i2s_std.h>
#include <esp_heap_caps.h>
#include <sys/time.h>
#include "es8311.h"

#if __has_include("axl_local.h")
#include "axl_local.h"
#else
#define AXL_PAIRED 0
static constexpr char AXL_SSID[] = "", AXL_WIFI_PASSWORD[] = "", AXL_URL[] = "";
static constexpr char AXL_TOKEN[] = "", AXL_CERT[] = "";
static constexpr unsigned long AXL_PAIR_EPOCH = 0;
#endif

static constexpr int BUTTON = 27, AMP = 53;
static constexpr uint32_t RATE = 16000;
static constexpr size_t MIN_IN = 6400, MAX_IN = 320000, MAX_OUT = 640000;
static constexpr uint32_t DEBOUNCE = 30, MAX_HOLD = 10000;
static constexpr char PCM_TYPE[] = "application/vnd.axl.pcm16le";
static i2s_chan_handle_t tx = nullptr, rx = nullptr;
static uint8_t *audio = nullptr;
static bool ready = false, armed = false;
static bool rawPressed = false, stablePressed = false;
static uint32_t changed = 0;

static bool init_audio() {
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channel.auto_clear = true;
  channel.dma_frame_num = 160;
  if (i2s_new_channel(&channel, &tx, &rx) != ESP_OK) return false;
  i2s_std_config_t config = {};
  config.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE);
  config.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  config.gpio_cfg.mclk = GPIO_NUM_13;
  config.gpio_cfg.bclk = GPIO_NUM_12;
  config.gpio_cfg.ws = GPIO_NUM_10;
  config.gpio_cfg.dout = GPIO_NUM_9;
  config.gpio_cfg.din = GPIO_NUM_11;
  if (i2s_channel_init_std_mode(tx, &config) != ESP_OK ||
      i2s_channel_init_std_mode(rx, &config) != ESP_OK) return false;
  if (!Wire.begin(7, 8, 100000)) return false;
  auto codec = es8311_create(0, 0x18);
  const es8311_clock_config_t clock = {false, false, true, RATE * 256, RATE};
  return codec &&
         es8311_init(codec, &clock, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) == ESP_OK &&
         es8311_microphone_config(codec, false) == ESP_OK &&
         es8311_microphone_gain_set(codec, ES8311_MIC_GAIN_18DB) == ESP_OK &&
         es8311_voice_volume_set(codec, 20, nullptr) == ESP_OK;
}

static void update_button() {
  bool level = digitalRead(BUTTON) == LOW;
  if (level != rawPressed) {
    rawPressed = level;
    changed = millis();
  }
  if (millis() - changed >= DEBOUNCE) stablePressed = rawPressed;
}

static size_t record_turn() {
  if (i2s_channel_enable(rx) != ESP_OK) return 0;
  size_t used = 0;
  bool good = true;
  const uint32_t start = millis();
  int16_t stereo[320];
  while (true) {
    update_button();
    if (!stablePressed) break;
    if (millis() - start >= MAX_HOLD) { good = false; break; }
    // Don't start another sample read once the physical button is released.
    if (!rawPressed) { delay(2); continue; }
    size_t read = 0;
    esp_err_t err = i2s_channel_read(rx, stereo, sizeof(stereo), &read, 35);
    if ((err != ESP_OK && err != ESP_ERR_TIMEOUT) || read % 4) { good = false; break; }
    if (digitalRead(BUTTON) != LOW) continue;
    if (used + read / 2 > MAX_IN) { good = false; break; }
    for (size_t i = 0; i < read / 2; i += 2) {
      int16_t l = stereo[i], r = stereo[i + 1];
      // ES8311 is mono; keep the populated slot regardless of slot wiring.
      int16_t s = abs((int)l) >= abs((int)r) ? l : r;
      uint16_t word = static_cast<uint16_t>(s);
      audio[used++] = word & 255;
      audio[used++] = word >> 8;
    }
  }
  if (i2s_channel_disable(rx) != ESP_OK) { ready = false; return 0; }
  return good && used >= MIN_IN ? used : 0;
}

static size_t request_reply(size_t n) {
  if (WiFi.status() != WL_CONNECTED) return 0;
  WiFiClientSecure net;
  net.setCACert(AXL_CERT);
  net.setHandshakeTimeout(8);
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(65000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(net, AXL_URL)) return 0;
  const char *keys[] = {"Content-Type", "Transfer-Encoding"};
  http.collectHeaders(keys, 2);
  http.addHeader("Content-Type", PCM_TYPE);
  http.addHeader("Authorization", String("Bearer ") + AXL_TOKEN);
  int code = http.POST(audio, n);
  int count = http.getSize();
  size_t got = 0;
  if (code == 200 && http.header("Content-Type") == PCM_TYPE &&
      http.header("Transfer-Encoding").isEmpty() &&
      count >= static_cast<int>(MIN_IN) && count <= static_cast<int>(MAX_OUT) && count % 2 == 0) {
    auto *stream = http.getStreamPtr();
    const uint32_t start = millis();
    while (stream && got < static_cast<size_t>(count) && millis() - start < 8000) {
      int avail = stream->available();
      if (avail > 0) {
        int nread = stream->read(audio + got, min(static_cast<size_t>(avail), static_cast<size_t>(count) - got));
        if (nread > 0) got += static_cast<size_t>(nread);
      } else if (!stream->connected()) break;
      else delay(2);
    }
  }
  http.end();
  if (code != 200) Serial.printf("Relay turn failed (%d)\n", code);
  return got == static_cast<size_t>(count) ? got : 0;
}

static void play_reply(size_t n) {
  if (i2s_channel_enable(tx) != ESP_OK) return;
  digitalWrite(AMP, HIGH);
  int16_t stereo[320];
  bool good = true;
  for (size_t offset = 0; offset < n && good;) {
    size_t frames = min(size_t(160), (n - offset) / 2);
    for (size_t i = 0; i < frames; ++i, offset += 2) {
      uint16_t word = uint16_t(audio[offset]) | (uint16_t(audio[offset + 1]) << 8);
      stereo[2 * i] = stereo[2 * i + 1] = static_cast<int16_t>(word);
    }
    size_t written = 0;
    good = i2s_channel_write(tx, stereo, frames * 4, &written, 45) == ESP_OK && written == frames * 4;
  }
  if (good) delay(75); // Drain DMA before muting the amp.
  digitalWrite(AMP, LOW);
  if (i2s_channel_disable(tx) != ESP_OK) ready = false;
}

void setup() {
  Serial.begin(115200);
  if (!AXL_PAIRED) {
    Serial.println("AXL PTT unpaired: no audio or networking enabled.");
    return;
  }
  pinMode(BUTTON, INPUT_PULLUP);
  rawPressed = stablePressed = digitalRead(BUTTON) == LOW;
  changed = millis();
  pinMode(AMP, OUTPUT);
  digitalWrite(AMP, LOW);
  audio = static_cast<uint8_t *>(heap_caps_malloc(MAX_OUT, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!audio || !init_audio()) {
    Serial.println("AXL PTT audio/PSRAM initialization failed; no capture.");
    return;
  }
  // Pairing time is an offline clock floor for TLS; no external NTP dependency.
  // Certificate trust is scoped to this pairing's private certificate only.
  if (time(nullptr) < static_cast<time_t>(AXL_PAIR_EPOCH)) {
    timeval tv = {static_cast<time_t>(AXL_PAIR_EPOCH), 0};
    if (settimeofday(&tv, nullptr) != 0) return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(AXL_SSID, AXL_WIFI_PASSWORD);
  ready = true;
  Serial.println("AXL PTT ready. Hold to talk once Wi-Fi is connected.");
}

void loop() {
  if (!ready) { delay(200); return; }
  update_button();
  if (!stablePressed && !rawPressed && millis() - changed >= DEBOUNCE) armed = true;
  if (stablePressed && armed) {
    armed = false;
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("Wi-Fi unavailable; did not record.");
    } else {
      Serial.println("PTT recording");
      size_t n = record_turn();
      size_t received = 0;
      if (n) {
        Serial.println("PTT released; asking local relay");
        received = request_reply(n);
        if (received) play_reply(received);
        else Serial.println("No reply received.");
      } else Serial.println("PTT discarded (too short, held too long, or audio error).");
      memset(audio, 0, MAX_OUT);
    }
    // A press that began while busy cannot become a new turn.
    rawPressed = stablePressed = digitalRead(BUTTON) == LOW;
    changed = millis();
  }
  delay(2);
}
