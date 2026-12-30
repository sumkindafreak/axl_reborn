// AXL P4 first-boot probe: UART and memory reporting only.
// No camera, audio, SD, network, GPIO output or motor control.
#include <Arduino.h>
#include <esp_chip_info.h>

static void reportStatus() {
  esp_chip_info_t chip = {};
  esp_chip_info(&chip);
  Serial0.printf("AXL P4 boot probe v0.1.0-dev\nChip=%s revision=%u.%u cores=%u CPU=%u MHz\n",
                  ESP.getChipModel(), static_cast<unsigned>(chip.revision / 100),
                  static_cast<unsigned>(chip.revision % 100), static_cast<unsigned>(chip.cores),
                  static_cast<unsigned>(ESP.getCpuFreqMHz()));
  Serial0.printf("Flash=%lu PSRAM=%lu Heap=%lu FreePSRAM=%lu\n",
                  static_cast<unsigned long>(ESP.getFlashChipSize()),
                  static_cast<unsigned long>(ESP.getPsramSize()),
                  static_cast<unsigned long>(ESP.getFreeHeap()),
                  static_cast<unsigned long>(ESP.getFreePsram()));
  Serial0.println("CAMERA=off AUDIO=off SD=off WIFI=not started SERVOS=not controlled");
}

void setup() {
  Serial0.begin(115200);
  delay(300);
  reportStatus();
}

void loop() {
  delay(5000);
  reportStatus();
}
