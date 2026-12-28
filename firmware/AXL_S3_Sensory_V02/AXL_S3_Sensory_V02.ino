#include <Arduino.h>
#include <esp_camera.h>
#include <FS.h>
#include <SD_MMC.h>
#include "src/Notebook.hpp"
#include <WiFi.h>
#include <WebServer.h>
#include <esp_random.h>
#include "src/PreviewPolicy.hpp"
#include "src/PreviewPage.hpp"
#if defined(CONFIG_CAMERA_AF_SUPPORT) && CONFIG_CAMERA_AF_SUPPORT && __has_include(<esp_camera_af.h>)
#include <esp_camera_af.h>
#define AXL_NATIVE_AF 1
#else
#define AXL_NATIVE_AF 0
#endif

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "This bench sketch is only for the ESP32-S3."
#endif

// Physically tested V1695 / S3-EYE mapping; no actuator output.
// Do not connect actuators. No wireless services or camera on boot.
static constexpr char Directory[] = "/AXL_S3_TEST";
static bool cameraReady = false;
static bool sdReady = false;
static std::string line;
static bool overflow = false;
static bool previewOn=false;
static bool previewWifiRequested=false;
static bool previewWifiShutdownUncertain=false;
static axl::PreviewPolicy previewPolicy;
static WebServer previewServer(80);
#if AXL_NATIVE_AF
static bool focusReady=false;
#endif

static bool directoryReady() {
  if (!sdReady) { Serial.println("ERR SD not mounted; send SD"); return false; }
  if (!SD_MMC.exists(Directory) && !SD_MMC.mkdir(Directory)) {
    Serial.println("ERR cannot create test directory"); return false;
  }
  File d = SD_MMC.open(Directory, FILE_READ);
  bool ok = d && d.isDirectory();
  d.close();
  if (!ok) Serial.println("ERR test directory unavailable");
  return ok;
}
static void status() {
  Serial.printf("Flash=%lu PSRAM=%lu bytes Heap=%lu bytes\n",
    (unsigned long)ESP.getFlashChipSize(), (unsigned long)ESP.getPsramSize(),
    (unsigned long)ESP.getFreeHeap());
  Serial.printf("CAMERA=%s SD=%s WiFi=%s SERVOS=not controlled\n",
    cameraReady ? "initialised" : "off", sdReady ? "mounted" : "off", previewOn ? "private AP preview" : (previewWifiShutdownUncertain ? "shutdown unconfirmed; reset required" : "off"));
  Serial.printf("Native autofocus API=%s\n", AXL_NATIVE_AF ? "compiled" : "not enabled in core");
  if (sdReady) Serial.printf("Card=%llu MiB\n", (unsigned long long)(SD_MMC.cardSize() / 1048576ULL));
}
static void help() {
  Serial.println("HELP | STATUS | CAMERA | SD | SDTEST | SNAP | UNMOUNT");
  Serial.println("REMEMBER key=value | RECALL key | FORGET key");
  Serial.println("FOCUS | PREVIEW | PREVIEWOFF (private Wi-Fi, timed session)");
  Serial.println("Lowercase keys: a-z, 0-9, _ or -, maximum 24; values 1-120 printable ASCII chars.");
  Serial.println("Nothing captures or writes on boot. SNAP saves a JPEG only on request.");
}
static bool validJpeg(const uint8_t* p, size_t n) {
  return p && n >= 4 && p[0] == 0xff && p[1] == 0xd8 && p[n-2] == 0xff && p[n-1] == 0xd9;
}
static void stopPreview() {
  if(previewOn) previewServer.stop();
  previewPolicy.stop();
  previewOn=false;
  // Do not clear/reconfigure the AP immediately before stopping it.
  // ESP_ERR_WIFI_STOP_STATE can occur if another Wi-Fi operation overlaps stop.
  if(previewWifiShutdownUncertain) {
    Serial.println("ERR Wi-Fi shutdown unconfirmed; power cycle before restarting preview.");return;
  }
  if(!previewWifiRequested) { Serial.println("Preview already off.");return; }
  previewWifiRequested=false;
  const bool stopped=WiFi.mode(WIFI_OFF);
  const bool modeOff=WiFi.getMode()==WIFI_MODE_NULL;
  if(stopped && modeOff) Serial.println("PASS preview off; Wi-Fi reports disabled.");
  else {
    previewWifiShutdownUncertain=true;
    Serial.println("ERR Wi-Fi shutdown unconfirmed; power cycle before restarting preview.");
  }
}
static void frameResponse() {
  previewServer.sendHeader("Cache-Control","no-store, max-age=0");
  if(!previewOn || !previewPolicy.active(millis()) || !cameraReady) {
    previewServer.send(503,"text/plain","Preview off"); return;
  }
  if(!previewPolicy.allowFrame(millis())) { previewServer.send(429,"text/plain","One frame per second"); return; }
  camera_fb_t* fb=esp_camera_fb_get();
  if(!fb) { previewServer.send(503,"text/plain","No frame"); return; }
  if(fb->format!=PIXFORMAT_JPEG || !validJpeg(fb->buf,fb->len)) {
    esp_camera_fb_return(fb); previewServer.send(503,"text/plain","Invalid JPEG"); return;
  }
  // No SD writes, only one returned frame. Core WebServer owns synchronous response.
  previewServer.setContentLength(fb->len);
  previewServer.send(200,"image/jpeg","");
  auto client=previewServer.client();
  size_t n=client.write(fb->buf,fb->len);
  if(n!=fb->len) Serial.println("WARN preview client disconnected before complete frame");
  esp_camera_fb_return(fb);
}
static void preparePreviewRoutes() {
  previewServer.on("/",HTTP_GET,[]{
    previewServer.sendHeader("Cache-Control","no-store");
    if(!previewOn || !previewPolicy.active(millis())) { previewServer.send(503,"text/plain","Preview off"); return; }
    previewServer.send_P(200,"text/html",AXL_PREVIEW_PAGE);
  });
  previewServer.on("/frame",HTTP_GET,frameResponse);
  previewServer.onNotFound([]{previewServer.send(404,"text/plain","Not found");});
}
static void startPreview() {
  if(!cameraReady) { Serial.println("ERR send CAMERA first");return; }
  if(previewOn) { Serial.println("Preview already active; PREVIEWOFF before restarting");return; }
  if(previewWifiShutdownUncertain) { Serial.println("ERR power cycle before restarting preview");return; }
  WiFi.persistent(false);
  previewWifiRequested=true;
  if(!WiFi.mode(WIFI_AP)) { Serial.println("ERR Wi-Fi AP mode");stopPreview();return; }
  char ssid[32], pass[25];
  snprintf(ssid,sizeof(ssid),"AXL-Bench-%04lx",(unsigned long)(esp_random()&0xffffu));
  snprintf(pass,sizeof(pass),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
  // Protected direct AP, exactly one station, no router connection, no stored credentials.
  if(!WiFi.softAP(ssid,pass,1,false,1)) { Serial.println("ERR AP start");stopPreview();return; }
  previewPolicy.start(millis());previewOn=true;previewServer.begin();
  Serial.printf("PASS preview AP %s\n",ssid);
  Serial.printf("Temporary Wi-Fi password (do not share): %s\n",pass);
  Serial.print("Open http://");Serial.println(WiFi.softAPIP());
  Serial.println("Select Start preview in browser; five minute session. PREVIEWOFF to stop.");
}
static void focusOnce() {
  if(!cameraReady) { Serial.println("ERR send CAMERA first");return; }
  if(previewOn) { Serial.println("ERR PREVIEWOFF before FOCUS");return; }
#if AXL_NATIVE_AF
  sensor_t* sensor=esp_camera_sensor_get();
  if(!sensor || sensor->id.PID!=0x5640 || !esp_camera_af_is_supported(sensor)) {
    Serial.println("ERR autofocus not supported by driver/sensor");return;
  }
  if(!focusReady) {
    esp_camera_af_config_t cfg={};
    cfg.mode=ESP_CAMERA_AF_MODE_MANUAL;cfg.timeout_ms=3000;
    esp_err_t rc=esp_camera_af_init(sensor,&cfg);
    if(rc!=ESP_OK) { Serial.printf("ERR AF init %s\n",esp_err_to_name(rc));return; }
    focusReady=true;
  }
  esp_err_t rc=esp_camera_af_trigger(sensor);
  if(rc!=ESP_OK) { Serial.printf("ERR AF trigger %s\n",esp_err_to_name(rc));return; }
  esp_camera_af_status_t result={};
  rc=esp_camera_af_wait(sensor,3000,&result);
  Serial.printf("AF result=%s raw=0x%02x focused=%u busy=%u\n",esp_err_to_name(rc),result.raw,(unsigned)result.focused,(unsigned)result.busy);
  if(rc==ESP_OK && result.focused) Serial.println("AF sensor reported focus; compare a fresh image to verify optics.");
  else Serial.println("Focus not confirmed. Leave wiring unchanged.");
#else
  Serial.println("AF unavailable in this Arduino camera build; preview still works. No sensor registers changed.");
#endif
}
static void cameraTest() {
  if (!cameraReady) {
    if (!psramFound()) { Serial.println("ERR PSRAM unavailable; Enable OPI PSRAM"); return; }
    camera_config_t cfg = {};
    cfg.ledc_channel = LEDC_CHANNEL_0; cfg.ledc_timer = LEDC_TIMER_0;
    cfg.pin_d0 = 11; cfg.pin_d1 = 9; cfg.pin_d2 = 8; cfg.pin_d3 = 10;
    cfg.pin_d4 = 12; cfg.pin_d5 = 18; cfg.pin_d6 = 17; cfg.pin_d7 = 16;
    cfg.pin_xclk = 15; cfg.pin_pclk = 13; cfg.pin_vsync = 6; cfg.pin_href = 7;
    cfg.pin_sccb_sda = 4; cfg.pin_sccb_scl = 5;
    cfg.pin_pwdn = -1; cfg.pin_reset = -1;
    cfg.xclk_freq_hz = 20000000; cfg.pixel_format = PIXFORMAT_JPEG;
    cfg.frame_size = FRAMESIZE_QVGA; cfg.jpeg_quality = 12;
    cfg.fb_count = 1; cfg.fb_location = CAMERA_FB_IN_PSRAM; cfg.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
    esp_err_t err = esp_camera_init(&cfg);
    if (err != ESP_OK) { Serial.printf("ERR camera init 0x%x; stop and verify camera/profile\n", (unsigned int)err); return; }
    cameraReady = true;
    sensor_t* sensor = esp_camera_sensor_get();
    if (sensor) Serial.printf("Camera sensor PID=0x%04x\n", (unsigned int)sensor->id.PID);
  }
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) { Serial.println("ERR no camera frame"); return; }
  bool ok = fb->format == PIXFORMAT_JPEG && validJpeg(fb->buf,fb->len);
  Serial.printf("%s camera frame %ux%u, %u bytes\n", ok ? "PASS" : "ERR invalid",
    (unsigned)fb->width, (unsigned)fb->height, (unsigned)fb->len);
  esp_camera_fb_return(fb);
}
static void mountSd() {
  if (sdReady) { Serial.println("SD already mounted"); return; }
  if (!SD_MMC.setPins(39,38,40)) { Serial.println("ERR SD pin setup"); return; }
  // 1-bit mode, format_if_mount_failed=false. Never format user's card.
  if (!SD_MMC.begin("/sdcard",true,false)) { Serial.println("ERR SD mount; check card/profile, do not format"); return; }
  if (SD_MMC.cardType() == CARD_NONE) { SD_MMC.end(); Serial.println("ERR no SD card"); return; }
  sdReady = true;
  Serial.printf("PASS SD mounted; %llu MiB\n",(unsigned long long)(SD_MMC.cardSize()/1048576ULL));
}
static bool readRecord(const std::string& path, std::string& result, size_t maxLen) {
  result.clear();
  File f = SD_MMC.open(path.c_str(),FILE_READ);
  if (!f || f.isDirectory() || f.size() > maxLen || !f.size()) { f.close(); return false; }
  size_t expected=f.size();
  char buf[64];
  while (result.size() < expected) {
    size_t wanted = expected-result.size();
    if (wanted > sizeof(buf)) wanted=sizeof(buf);
    size_t n=f.read(reinterpret_cast<uint8_t*>(buf),wanted);
    if (!n || n>wanted) { f.close(); return false; }
    result.append(buf,n);
  }
  f.close();
  return result.size()==expected;
}
static bool writeNew(const char* path, const uint8_t* bytes, size_t len) {
  if (!sdReady || SD_MMC.exists(path)) return false;
  File f=SD_MMC.open(path,FILE_WRITE);
  if (!f) return false;
  size_t written = f.write(bytes,len);
  f.flush(); f.close();
  File verify=SD_MMC.open(path,FILE_READ);
  if (!verify || verify.isDirectory() || verify.size()!=len || written!=len) { verify.close(); return false; }
  uint8_t check[128];
  size_t offset=0;
  bool match=true;
  while(offset<len) {
    size_t n=len-offset; if(n>sizeof(check)) n=sizeof(check);
    if(verify.read(check,n)!=n || memcmp(check,bytes+offset,n)!=0) { match=false; break; }
    offset+=n;
  }
  verify.close();
  return match && offset==len;
}
static void testSd() {
  if (!directoryReady()) return;
  const char* path="/AXL_S3_TEST/probe.tmp";
  const char* data="AXL SD test v1";
  if (SD_MMC.exists(path)) { Serial.println("ERR probe already exists; no overwrite"); return; }
  if (!writeNew(path,reinterpret_cast<const uint8_t*>(data),strlen(data))) {
    Serial.println("ERR SD write/read verification; inspect probe.tmp"); return;
  }
  if (!SD_MMC.remove(path)) { Serial.println("ERR probe cleanup; data verification passed"); return; }
  Serial.println("PASS SD write/read/delete");
}
static void snapshot() {
  if (!cameraReady) { Serial.println("ERR send CAMERA first"); return; }
  if (!directoryReady()) return;
  char path[48]; bool found=false;
  for(unsigned i=0; i<1000; ++i) {
    snprintf(path,sizeof(path),"/AXL_S3_TEST/frame_%03u.jpg",i);
    if (!SD_MMC.exists(path)) { found=true; break; }
  }
  if (!found) { Serial.println("ERR snapshot limit reached; back up card"); return; }
  camera_fb_t* fb=esp_camera_fb_get();
  if (!fb) { Serial.println("ERR no frame"); return; }
  bool ok = fb->format==PIXFORMAT_JPEG && validJpeg(fb->buf,fb->len);
  size_t bytes=fb->len;
  if(ok) ok=writeNew(path,fb->buf,fb->len);
  esp_camera_fb_return(fb);
  if(ok) Serial.printf("PASS saved %s (%u bytes)\n",path,(unsigned)bytes);
  else Serial.println("ERR frame or write verification failed");
}
static void remember(const std::string& args) {
  std::string key, value;
  if(!axl::parseRemember(args,key,value)) { Serial.println("ERR use REMEMBER key=value"); return; }
  if(!directoryReady()) return;
  const std::string path=axl::path(key), record=axl::encode(value);
  if(SD_MMC.exists(path.c_str())) { Serial.println("ERR key already exists; RECALL or FORGET first"); return; }
  if(writeNew(path.c_str(),reinterpret_cast<const uint8_t*>(record.data()),record.size())) Serial.println("PASS remembered on SD");
  else Serial.println("ERR memory write/read verification failed");
}
static void recall(const std::string& key) {
  if(!sdReady || !axl::validKey(key)) { Serial.println("ERR mount SD and use a valid key"); return; }
  const std::string path=axl::path(key);
  if(!SD_MMC.exists(path.c_str())) { Serial.println("NOT FOUND"); return; }
  std::string record, value;
  if(!readRecord(path,record,axl::MaxRecord) || !axl::decode(record,value)) { Serial.println("ERR memory unreadable/corrupt"); return; }
  Serial.printf("MEMORY %s=%s\n",key.c_str(),value.c_str());
}
static void forget(const std::string& key) {
  if(!sdReady || !axl::validKey(key)) { Serial.println("ERR mount SD and use a valid key"); return; }
  const std::string path=axl::path(key);
  if(!SD_MMC.exists(path.c_str())) { Serial.println("NOT FOUND"); return; }
  if(SD_MMC.remove(path.c_str()) && !SD_MMC.exists(path.c_str())) Serial.println("PASS forgotten (logical deletion, not secure erase)");
  else Serial.println("ERR forget failed");
}
static void command(const std::string& cmd) {
  if(cmd=="HELP") help();
  else if(cmd=="STATUS") status();
  else if(cmd=="CAMERA") cameraTest();
  else if(cmd=="SD") mountSd();
  else if(cmd=="SDTEST") testSd();
  else if(cmd=="SNAP") snapshot();
  else if(cmd=="PREVIEW") startPreview();
  else if(cmd=="PREVIEWOFF") stopPreview();
  else if(cmd=="FOCUS") focusOnce();
  else if(cmd=="UNMOUNT") { if(sdReady) SD_MMC.end(); sdReady=false; Serial.println("SD unmounted; power off before removing card."); }
  else if(cmd.compare(0,9,"REMEMBER ")==0) remember(cmd.substr(9));
  else if(cmd.compare(0,7,"RECALL ")==0) recall(cmd.substr(7));
  else if(cmd.compare(0,7,"FORGET ")==0) forget(cmd.substr(7));
  else Serial.println("ERR unknown command; HELP");
}
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nAXL S3 sensory / SD notebook bench v0.2.1-dev");
  Serial.println("V1695 tested profile; motors disconnected; Wi-Fi off until PREVIEW; no automatic recording.");
  preparePreviewRoutes(); status(); help();
}
void loop() {
  if(previewOn && previewPolicy.expired(millis())) { Serial.println("Preview session expired.");stopPreview(); }
  while(Serial.available()) {
    int c=Serial.read();
    if(c=='\r' || c=='\n') {
      if(overflow) Serial.println("ERR command too long");
      else if(!line.empty()) command(line);
      line.clear(); overflow=false;
    } else if(c>=32 && c<=126) {
      if(!overflow && line.size()<170) line.push_back((char)c);
      else overflow=true;
    } else if(c>=0) overflow=true;
  }
  if(previewOn && previewPolicy.expired(millis())) stopPreview();
  if(previewOn) previewServer.handleClient();
  delay(5);
}
