// AXL P4 audio-output probe v0.1.0-dev.
// Waveshare ESP32-P4-WIFI6-DEV-KIT Rev1.2, motor-disconnected bench only.
// No SD, camera, network, audio input or automatic playback.
#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s_std.h>
#include <math.h>
#include <string.h>
#include "es8311.h"

static constexpr int AMP = 53;
static constexpr uint32_t RATE = 16000;
static constexpr size_t FRAMES = 160;
static constexpr unsigned TONE_BLOCKS = 60; // 600 ms
static constexpr int CODEC_VOLUME = 60;
static constexpr int AMPLITUDE = 4096; // one-eighth full-scale PCM
static i2s_chan_handle_t tx = nullptr;
static es8311_handle_t codec = nullptr;
static bool enabled = false, configured = false, fault = false;
static int16_t samples[FRAMES * 2] = {};
static char command[24];
static size_t used = 0;
static bool discard = false;

static bool check(esp_err_t err, const char *step) {
  if (err == ESP_OK) return true;
  Serial0.printf("FAIL %s: %s\n", step, esp_err_to_name(err));
  return false;
}

static bool initialize() {
  if (!Wire.begin(7, 8, 100000)) {
    Serial0.println("FAIL I2C init");
    return false;
  }
  Wire.beginTransmission(0x18);
  if (Wire.endTransmission() != 0) {
    Serial0.println("FAIL ES8311 I2C address 0x18");
    return false;
  }
  Serial0.println("PASS codec I2C ACK 0x18");
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channel.auto_clear = true;
  channel.dma_frame_num = FRAMES;
  if (!check(i2s_new_channel(&channel, &tx, nullptr), "I2S channel")) return false;
  i2s_std_config_t config = {};
  config.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE);
  config.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  config.gpio_cfg.mclk = GPIO_NUM_13;
  config.gpio_cfg.bclk = GPIO_NUM_12;
  config.gpio_cfg.ws = GPIO_NUM_10;
  config.gpio_cfg.dout = GPIO_NUM_9;
  config.gpio_cfg.din = I2S_GPIO_UNUSED; // transmit only
  if (!check(i2s_channel_init_std_mode(tx, &config), "I2S format")) return false;
  codec = es8311_create(0, 0x18);
  if (!codec) {
    Serial0.println("FAIL codec allocation");
    return false;
  }
  const es8311_clock_config_t clock = {false, false, true, RATE * 256, RATE};
  if (!check(es8311_init(codec, &clock, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16), "codec init")) return false;
  configured = true;
  if (!check(es8311_voice_mute(codec, true), "codec mute") ||
      !check(es8311_voice_volume_set(codec, CODEC_VOLUME, nullptr), "codec volume")) return false;
  Serial0.println("PASS codec and transmit-only I2S initialized; output muted");
  return true;
}

static bool write_block() {
  size_t written = 0;
  if (!check(i2s_channel_write(tx, samples, sizeof(samples), &written, 100), "I2S write")) return false;
  if (written != sizeof(samples)) {
    Serial0.println("FAIL short I2S write");
    return false;
  }
  return true;
}

static bool silence(unsigned blocks) {
  memset(samples, 0, sizeof(samples));
  for (unsigned block = 0; block < blocks; ++block) {
    if (!write_block()) return false;
  }
  return true;
}

static bool shut_output() {
  // Switch the speaker amplifier off even if I2C or I2S has failed.
  digitalWrite(AMP, LOW);
  bool good = true;
  if (configured && !check(es8311_voice_mute(codec, true), "codec mute")) good = false;
  if (enabled) {
    if (!check(i2s_channel_disable(tx), "I2S stop")) good = false;
    enabled = false;
  }
  return good;
}

static void play(bool speaker) {
  if (fault) {
    Serial0.println("ERR audio fault latched; reset before another test");
    return;
  }
  bool ok = configured || initialize();
  if (ok) {
    ok = check(i2s_channel_enable(tx), "I2S start");
    enabled = ok;
  }
  // Prime the DMA with silence before unmuting.
  if (ok) ok = silence(8);
  if (ok) ok = check(es8311_voice_mute(codec, false), "codec unmute");
  if (ok && speaker) {
    digitalWrite(AMP, HIGH);
    ok = silence(8);
  }
  // A single 440-Hz diagnostic tone, ramped over 20 ms at either end.
  for (unsigned block = 0; ok && block < TONE_BLOCKS; ++block) {
    for (size_t i = 0; i < FRAMES; ++i) {
      const size_t frame = block * FRAMES + i;
      constexpr size_t end = TONE_BLOCKS * FRAMES - 1;
      constexpr size_t ramp = RATE / 50;
      const size_t distance = frame < end - frame ? frame : end - frame;
      const float envelope = distance < ramp ? float(distance) / float(ramp) : 1.0f;
      const float phase = 6.28318530718f * 440.0f * float(frame) / float(RATE);
      const int16_t sample = static_cast<int16_t>(AMPLITUDE * envelope * sinf(phase));
      samples[2 * i] = samples[2 * i + 1] = sample;
    }
    ok = write_block();
  }
  // Eight zero blocks and a further wait drain any queued tone frames.
  if (ok) {
    ok = silence(8);
    if (ok) delay(80);
  }
  if (!shut_output()) ok = false;
  fault = !ok;
  if (ok) {
    Serial0.printf("PASS %s PCM transmitted; output muted. Did you hear the tone?\n",
                   speaker ? "SPEAKER" : "HEADPHONES");
  } else {
    Serial0.println("FAIL audio test; speaker amp off; reset required");
  }
}

static void handle(const char *line) {
  if (strcmp(line, "HELP") == 0) {
    Serial0.println("HELP | STATUS | HEADPHONES | SPEAKER");
  } else if (strcmp(line, "STATUS") == 0) {
    Serial0.printf("AUDIO=%s AMP=off INPUT=off SD=off CAMERA=off WIFI=not started SERVOS=not controlled\n",
                   fault ? "fault" : configured ? "configured/muted" : "off");
  } else if (strcmp(line, "HEADPHONES") == 0) {
    play(false);
  } else if (strcmp(line, "SPEAKER") == 0) {
    play(true);
  } else {
    Serial0.println("ERR unknown command; HELP");
  }
}

void setup() {
  pinMode(AMP, OUTPUT);
  digitalWrite(AMP, LOW);
  Serial0.begin(115200);
  delay(250);
  Serial0.println("AXL P4 audio-output probe v0.1.0-dev");
  Serial0.println("HELP | STATUS | HEADPHONES | SPEAKER");
  Serial0.println("No automatic playback or audio capture. Start with headphones off ears.");
}

void loop() {
  while (Serial0.available()) {
    const int c = Serial0.read();
    if (c == '\r' || c == '\n') {
      if (discard) Serial0.println("ERR invalid command");
      else if (used) {
        command[used] = '\0';
        handle(command);
      }
      used = 0;
      discard = false;
    } else if (!discard) {
      if (c < 32 || c > 126 || used >= sizeof(command) - 1) {
        discard = true;
      } else {
        command[used++] = char(c);
      }
    }
  }
  delay(5);
}
