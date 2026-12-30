# AXL PTT 0.1 — review build

Hold the physical button to record; release to send one utterance and hear AXL answer through his speaker. The P4 never captures through the application while idle or processing a reply. This version does not use the camera, SD card, wake word, motor controller, cloud AI, or Showduino. The existing S3 Arduino and Windows Studio projects are unaffected.

**Evidence:** Python relay tested locally with HTTPS and mock speech/model providers. Arduino compilation is tracked separately by CI. No Windows recognition, P4 hardware, or end-to-end spoken test is claimed.

## 1. Windows PC

Use Windows 10/11 with Python 3.11+, Windows PowerShell 5.1, an installed desktop English speech recognizer/dictation engine and an installed local voice. Use the normal Windows local speech components, not an online dictation service. Keep Ollama bound to loopback; install a local model independently and get its exact name from `ollama list`. The relay probes local model/voice availability at startup, but recognition quality must be tested on the PC. No model or packages are downloaded at runtime.

To check voice on the PC before the board arrives, run `py -3 relay\check_pc.py --model YOUR_LOCAL_MODEL` from this folder. It makes a known test WAV in memory, runs it through Windows recognition and the installed local model, and plays the reply on the PC speakers. No microphone, LAN listener, Wi-Fi credentials or P4 needed. If it stops, the last `PASS` shows which stage to check next.

**Owner PC note:** the default `py -3` selects a damaged Python 3.15 installation; explicit `py -3.14` imports and local Ollama check passed. On that PC use `py -3.14` for every command, including `py -3.14 relay\server.py --bind YOUR_PRIVATE_IP --model qwen2.5:0.5b` instead of `start-relay.cmd`. Do not replace the known-good interpreter or expose Ollama to LAN.

In a terminal in this folder, use `ipconfig` to find the PC's home network IPv4. Substitute that address and your model name below. A router DHCP reservation avoids having to pair again when Windows changes address.

```bat
py -3 -m pip install cryptography
py -3 relay\pair.py --bind 192.168.1.42
start-relay.cmd --bind 192.168.1.42 --model YOUR_LOCAL_MODEL
```

The pairing program prompts locally for Wi-Fi credentials and generates the Arduino configuration plus a private certificate/token. Don't send either folder, paired firmware, or the credentials to anyone. The relay binds only to the selected private IP and TCP 8766. If Windows Firewall needs a rule, scope it to the **Private** profile and the P4's IP (or Local Subnet during bench validation); do not change Public profile rules or forward the port. Keep the Windows console open while using AXL. If Windows marks an extracted script as downloaded, review it first and use Windows' per-file unblock option if needed; don't disable execution safeguards system-wide.

## 2. P4, after hardware identification

Target: **Waveshare ESP32-P4-WIFI6-DEV-KIT**, with C6 Wi-Fi companion and ES8311 audio; verify the printed board revision and check the pin labels against the [exact kit schematic](https://files.waveshare.net/wiki/ESP32-P4-WIFI6-DEV-KIT/ESP32-P4-WIFI6-DEV-KIT.pdf). Confirm the vendor's silicon profile, firmware and C6 compatibility before flashing. Preserve the shipped P4 firmware where practical; do not flash the ESP32-C6 or the S3 for this test.

- Disconnect servo power and servo leads; mechanically support the head if nearby. No camera connection is required.
- With power off, wire a plain normally-open momentary switch between **GPIO27 (use the board's printed GPIO27 label, not GPIO45 or header pin 37)** and **GND**, only if the delivered schematic agrees. The sketch uses the internal pull-up. Don't connect the switch to 5 V or repurpose BOOT/RST. Plug only the matching vendor speaker into the speaker header.
- Select the chip profile only after confirming the actual board and chip. The [exact-kit FAQ](https://docs.waveshare.com/ESP32-P4-WIFI6-DEV-KIT/FAQ) maps silkscreen Rev1.1 to chip v1.3 (`prev3`) and Rev1.2 nominally to chip v3.1 (`postv3`). The owner's actual Rev1.2 board was measured as v3.2 and verified on `postv3`. For a new board, verify actual chip with esptool before selecting the matching profile; do not use a pre-v3 image for v3.x. Never force a revision mismatch. CI compiles the profiles separately; it cannot establish which you have.
- In Arduino IDE choose Espressif Arduino core 3.3.11 and ESP32P4 Dev Module (assuming the delivered revision matches that profile), PSRAM Enabled, 16 MB flash and the 8M / 3 MB app partition scheme. The larger flash setting describes the fitted chip; the selected partition occupies less than that. Use the vendor UART connector and Serial Monitor at 115200. Open `firmware/AXL_PTT/AXL_PTT.ino`; `axl_local.h` should have been generated beside it. With no pairing header the sketch runs inert. This review build is not an instruction to flash an unidentified board.
- First prove the vendor speaker and microphone demos individually. Then try a one- to three-second press, speak, release, and expect one reply. Boot with the switch held, tap it briefly, hold longer than ten seconds, disconnect Wi-Fi and retry. These should not upload audio. Disconnect the PC relay and check bounded failure and recovery. Reconnect, repeat three turns, and measure time from release to first sound.

## Behaviour and limits

Half-duplex mono 16 kHz signed PCM; quiet playback default. No saved recordings, transcript logs, conversation history or SD memories; RAM is used for a single turn. The relay accepts a bounded PCM upload only after the press ends, over HTTPS with a device pairing token. It sends text only to loopback Ollama and returns PCM to the board. P4 retries do not replay recordings. There is no insecure TLS fallback; IP changes require re-pairing. The board seeds its clock from pairing time to work without online time sync. That is not a tamper-resistant clock; rotate the pairing periodically and if a key, token, or paired binary is exposed.

## References

[Waveshare kit](https://docs.waveshare.com/ESP32-P4-WIFI6-DEV-KIT) · [Waveshare Arduino audio reference](https://github.com/waveshareteam/ESP32-P4-Platform/tree/e789f22890e3cb83f1fcc25f63c64dad3373f69c/examples/arduino/examples/Audio_Playback) · [Windows desktop speech API](https://learn.microsoft.com/en-us/dotnet/api/system.speech.recognition.speechrecognitionengine.setinputtowavestream?view=netframework-4.8). The three ES8311 source files are taken unchanged from that pinned reference and retain their Apache-2.0 notices; see `LICENSE-ES8311.txt`.

## Owner's first P4 commissioning (29 December 2026)

Full original 16 MiB flash backup was read and hashed locally before uploading. Rev1.2 board, actual v3.2 chip, COM5 UART: repeated early LP watchdog reset with wrong `Before v3.00` Tools setting; changing only the chip variant to v3.00+ resolved it. `AXL_P4_BootProbe` printed revision 3.2, 400 MHz, 16 MiB flash and 32 MiB PSRAM repeatedly; no other hardware initialized. Keep that sketch and factory backup. `AXL_P4_SDProbe` is a separate candidate for explicit SD mount and disposable read/write/delete on a backed-up card. Exact P4 kit schematic: [manufacturer PDF](https://files.waveshare.com/wiki/ESP32-P4-WIFI6-DEV-KIT/ESP32-P4-WIFI6-DEV-KIT-datasheet.pdf); SD CLK43 CMD44 D0-3 39-42, card power GPIO45 is not a PTT input. No format or write on startup. Physical SD, camera, audio, LAN relay and motion remain unverified.
