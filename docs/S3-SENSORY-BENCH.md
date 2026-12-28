# AXL Reborn — S3 sensory and SD notebook bench v0.1.0-dev

Temporary bench prototype, separate from the intended ESP32-P4. No Showduino code, motor output, Wi-Fi, automatic capture, AI conversation, or firmware changes to the P4.

## Hardware and scope

Photo evidence: ESP32-S3-N16R8, rear "V1695" and "127294G_Y1127_231016", USB-UART and USB-OTG, microSD reader, ribbon marked DC5640-AF (possible OV5640 family; sensor PID is the firmware confirmation). Candidate board profile uses the documented Freenove/S3-EYE camera bus and one-bit SDMMC. It is a matching candidate, not a physically verified pinout. Similar boards can differ. No automatic peripheral initialisation; commands explicitly select each test. Never attach servos or other loads. Do not connect/disconnect the camera or SD while powered.

Reference:
- https://docs.keyestudio.com/projects/MB0184/en/latest/docs/MB0184%20ESP32-S3%20CAM%20Development%20Board.html (similar board pin map)
- https://github.com/Freenove/Freenove_ESP32_S3_WROOM_Board/blob/main/C/Sketches/Sketch_07.3_Camera_SDcard/camera_pins.h (camera mapping)
- https://github.com/espressif/arduino-esp32/blob/3.3.11/boards.txt (IDE settings)

Camera: XCLK 15, PCLK 13, VSYNC 6, HREF 7, SCCB SDA 4/SCL 5; D0..D7 11,9,8,10,12,18,17,16; PWDN and RESET not driven. SD MMC CLK 39, CMD 38, D0 40, one-bit mode. Avoid default SD pins used by PSRAM. No autofocus commands; a fixed image should still be a useful first test.

## Arduino IDE

1. Back up any needed firmware and SD contents. Use a spare FAT32 microSD if possible. Never format a card just because the sketch reports failure. On a powered-off board, insert the spare card. Connect only USB-UART to the PC (there are two USB ports; rear labels identify USB-UART and USB-OTG).
2. Unzip, open AXL_S3_Sensory/AXL_S3_Sensory.ino with its src folder intact.
3. Select ESP32 by Espressif Systems 3.3.11, board ESP32S3 Dev Module, Flash Size 16MB (128Mb), Flash Mode QIO 80MHz, PSRAM OPI PSRAM, USB Mode Hardware CDC and JTAG, USB CDC On Boot Disabled (UART port), Partition Scheme 16M Flash (3MB APP/9.9MB FATFS). Select the USB-UART COM port. Verify first. Upload only to the spare board; do not erase all flash.
4. Open Serial Monitor 115200 baud and select Newline. Reset if necessary. Send commands separately and copy output if a step fails. Never switch jumpers or pins based on guesses.
5. STATUS shows memory and peripheral state. Send CAMERA and expect a reported sensor PID and JPEG frame dimensions/bytes. Capture is one frame on request; not saved. If it fails, stop camera testing and report.
6. Send SD, then SDTEST. Expect a mount and write/read/delete PASS. Only /AXL_S3_TEST/probe.tmp is used; no overwrite, no format. On error report exact serial output.
7. Send SNAP, which saves and verifies one frame under /AXL_S3_TEST/frame_000.jpg or next unused number.
8. Send REMEMBER owner=Toby, then RECALL owner. RESET the board, send SD, RECALL owner again. Expected MEMORY owner=Toby. This tests actual persistent SD storage. Then FORGET owner and verify RECALL returns NOT FOUND after reset/remount.
9. Send UNMOUNT, disconnect USB, move the card to a reader and open the saved JPEG. Never remove the card during an operation.

All writes are explicit. New files only; existing memories must be forgotten before replacing. An interruption can leave an incomplete file; recall rejects corrupt records. Forget is logical deletion, not secure erasure. No secrets or personal data in test facts or photos. No auto-snapshot, network, AI or servo commands. Do not use for production or safety functions.

## Test status
Host notebook tests exercise validation, checksummed record round trips, path rejection, corruption and truncation. Arduino target compile and hardware verification are separate gates. If not yet verified on this exact version, use Verify before upload and report any compiler error. SD card and sensor are not confirmed until actual tests pass.
