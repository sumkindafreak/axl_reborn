# AXL S3 Vision Bench — v0.2.0-dev

This is the next **isolated temporary S3** stage. V0.1.0 remains intact as the known-good local/remote rollback. The owner confirmed that the sketch was unmodified and tested the camera, SD mount/read/write/delete, one saved viewable image, and reboot recall. V0.2 changes are not yet hardware accepted. No P4/Showduino changes or servo output.

## Install (same board/settings as v0.1)
Extract to its own folder. Open AXL_S3_Sensory_V02/AXL_S3_Sensory_V02.ino with its src folder intact. ESP32 by Espressif Systems 3.3.11; ESP32S3 Dev Module; Flash Size 16MB; OPI PSRAM; USB-UART COM port; USB CDC on boot Disabled, Hardware CDC/JTAG; Partition Scheme 16M Flash (3MB APP/9.9MB FATFS). Keep the same flash settings that booted v0.1. Do not erase all flash. Use a backed-up spare SD card, motors disconnected, powered off when disconnecting/reconnecting camera or card. Verify before upload.

## Bring up one step at a time
At 115200 baud, select Newline. Send:
- STATUS: Verify 16 MB flash and 8 MB PSRAM. Wi-Fi should be off.
- CAMERA: Check PID and a valid frame (same QVGA config).
- SD, then SDTEST, then RECALL owner: confirm the existing notebook was preserved. Never overwrite existing memories or format.
- FOCUS: With preview off, this tests the OV5640 native autofocus API **only if compiled and enabled in this installed Arduino camera core**. It loads the vendor AF support and requests one focus cycle. The driver-reported status is not proof of lens movement or image quality; compare before/after at 30–60 cm with good lighting and still camera. If unavailable, the firmware reports it explicitly. Do not alter camera ribbon, supply, or lens to force autofocus.
- PREVIEW: Starts AXL’s own temporary password-protected Wi-Fi. Read the SSID and one-time password in Serial Monitor (do not paste them into chat or GitHub). Connect your phone or PC to that network; the PC may temporarily lose internet on Wi-Fi, so using a phone while keeping the PC on its home connection is easiest. Open the address shown (normally http://192.168.4.1). Press Start preview. The browser requests approximately one frame per second, at 320x240; there is no audio, no SD recording or telemetry, no router connection or internet endpoint. Radio remains off on boot. Only one Wi-Fi station can connect and the password changes each activation.
- Stop preview button stops browser frame requests; Serial command PREVIEWOFF turns Wi-Fi off. Session automatically expires at five minutes; reset also stops it. Browser background tab stops its own preview. Serial SD/SNAP commands remain explicit. To inspect a saved photo, use SNAP, then UNMOUNT, power off before removing the card. Existing filenames are not overwritten.
- Optional forget test: use a fresh disposable key (do not erase owner): REMEMBER bench_tmp=delete-me, RECALL bench_tmp, FORGET bench_tmp, RECALL bench_tmp. Reset, SD, RECALL bench_tmp should still say NOT FOUND.

## Limits and verification
No automatic recording, live cloud AI, face identification, external connection, motion or always-on network. Direct AP is a temporary preview, not a home-network integration. HTTP on the private WPA2 access point is not end-to-end TLS; no router port forward, keep radio stopped when not actively using it. Current known-good v0.1.0 source remains separate. V0.2 portable tests cover notebook record compatibility and preview session/rate rules including millisecond rollover. Target Arduino compile and physical focus/preview checks are distinct gates. Sources:
- https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera_af.h
- https://github.com/espressif/esp32-camera/blob/master/README.md
- https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html
