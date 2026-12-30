// AXL P4 SD commissioning probe, Waveshare ESP32-P4-WIFI6-DEV-KIT.
#include <Arduino.h>
#include <SD_MMC.h>
#include <esp_chip_info.h>
#include <cstring>

static bool mounted = false;
static bool faulted = false;
static char command[24] = {};
static size_t n = 0;
static bool overflow = false;

static void status() {
  esp_chip_info_t chip = {};
  esp_chip_info(&chip);
  Serial0.printf("AXL P4 SD probe v0.1.2-dev\nChip=%s revision=%u.%u cores=%u CPU=%u MHz\n",
    ESP.getChipModel(), unsigned(chip.revision / 100), unsigned(chip.revision % 100),
    unsigned(chip.cores), unsigned(ESP.getCpuFreqMHz()));
  Serial0.printf("Flash=%lu PSRAM=%lu Heap=%lu SD=%s\n",
    (unsigned long)ESP.getFlashChipSize(), (unsigned long)ESP.getPsramSize(),
    (unsigned long)ESP.getFreeHeap(), mounted ? "mounted" : "off");
  Serial0.println("CAMERA=off AUDIO=off WIFI=not started SERVOS=not controlled");
}

static void mountSD() {
  if (faulted) { Serial0.println("ERR previous write failed; power off and check card before retry"); return; }
  if (mounted) { Serial0.println("SD already mounted"); return; }
  // Exact kit schematic pin mapping; this diagnostic uses one-bit mode.
  // Its SD card power switch has a hardware pull-down; leave GPIO45 untouched.
  if (!SD_MMC.setPins(43, 44, 39, 40, 41, 42) ||
      !SD_MMC.begin("/sdcard", true, false, SDMMC_FREQ_DEFAULT)) {
    Serial0.println("FAIL SD mount; no format or write attempted");
    return;
  }
  mounted = true;
  Serial0.printf("PASS SD mounted (1-bit, standard speed), %llu MiB\n",
    (unsigned long long)(SD_MMC.cardSize() / 1048576ULL));
}

static void testSD() {
  if (!mounted) { Serial0.println("ERR send SD first"); return; }
  char path[32];
  bool unused = false;
  for (unsigned i = 0; i < 100; ++i) {
    snprintf(path, sizeof(path), "/AXL_P4_TEST_%02u.TXT", i);
    if (!SD_MMC.exists(path)) { unused = true; break; }
  }
  if (!unused) { Serial0.println("ERR no unused test path"); return; }
  const char payload[] = "AXL-P4-SD-TEST\n";
  File f = SD_MMC.open(path, FILE_WRITE);
  if (!f) { Serial0.println("FAIL test open"); return; }
  bool ok = f.write((const uint8_t*)payload, sizeof(payload)-1) == sizeof(payload)-1;
  f.flush();
  f.close();
  f = SD_MMC.open(path, FILE_READ);
  char actual[sizeof(payload)] = {};
  if (f) {
    ok = ok && f.size() == sizeof(payload)-1 &&
         f.read((uint8_t*)actual, sizeof(payload)-1) == sizeof(payload)-1 &&
         memcmp(actual, payload, sizeof(payload)-1) == 0;
    f.close();
  } else ok = false;
  if (!ok) {
    Serial0.printf("FAIL SD read/write; leaving test path %s; unmounting\n", path);
    SD_MMC.end(); mounted = false; faulted = true;
    return;
  }
  if (SD_MMC.remove(path) && !SD_MMC.exists(path)) {
    Serial0.println("PASS SD write/read/delete");
  } else {
    Serial0.printf("FAIL SD cleanup; leaving test path %s; unmounting\n", path);
    SD_MMC.end(); mounted = false; faulted = true;
  }
}

static void dispatch() {
  if (!strcmp(command, "SD")) mountSD();
  else if (!strcmp(command, "SDTEST")) testSD();
  else if (!strcmp(command, "STATUS")) status();
  else if (!strcmp(command, "UNMOUNT")) {
    if (mounted) { SD_MMC.end(); mounted = false; }
    Serial0.println("SD unmounted; power off before removing card");
  } else if (!strcmp(command, "HELP")) Serial0.println("STATUS | SD | SDTEST | UNMOUNT");
  else Serial0.println("ERR unknown command; HELP");
}

void setup() {
  Serial0.begin(115200);
  delay(300);
  status();
  Serial0.println("STATUS | SD | SDTEST | UNMOUNT");
  Serial0.println("No automatic SD mount, write, format or recording.");
}
void loop() {
  while (Serial0.available()) {
    int c = Serial0.read();
    if (c == '\r' || c == '\n') {
      if (overflow) Serial0.println("ERR command too long");
      else if (n) { command[n] = 0; dispatch(); }
      n = 0;
      overflow = false;
    } else if (!overflow && n < sizeof(command)-1) command[n++] = char(c);
    else overflow = true;
  }
  delay(5);
}
