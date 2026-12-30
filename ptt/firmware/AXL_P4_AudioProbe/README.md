# AXL P4 audio-output probe v0.1.0-dev

This isolated bench sketch tests **output only**, without a microSD card, PTT button, network, camera, servo controller or robot head. No RX I2S channel is allocated and no microphone samples are captured or stored. The amplifier is held off until an explicit speaker test; no audio plays automatically at boot. A single 600 ms, ramped 440 Hz diagnostic tone is generated in code.

## Preparation

* Target only the confirmed Waveshare ESP32-P4-WIFI6-DEV-KIT Rev1.2 (physical chip v3.2). Preserve the previous firmware/factory backup. Keep all motors disconnected, and remove the SD card with power off.
* With USB power disconnected, plug the vendor-matched 8 Ω / 2 W speaker into the board's labeled SPK header, **or** plug existing wired headphones into the separate 3.5 mm jack. Leave headphones off your ears for the first test. Use only one output for the initial check. No other wiring is required. Never connect either speaker output lead to ground or use the speaker header for headphones.
* See [exact kit hardware description](https://docs.waveshare.com/ESP32-P4-WIFI6-DEV-KIT), which documents both output connectors.

## Arduino IDE

Open AXL_P4_AudioProbe.ino in its own folder with the supplied ES8311 source, headers and license alongside it. Do not overwrite the boot/SD probe or PTT firmware. Use ESP32 Arduino core 3.3.11, ESP32P4 Dev Module, **v3.00 or newer** (postv3), 16 MB flash, PSRAM enabled, USB CDC On Boot disabled, erase-all disabled, select the known UART port (COM5 in the prior test). Keep working boot settings; check flash/partition settings before changing anything. First Verify, then upload normally. Serial Monitor: 115200 baud, Newline (or Both NL & CR).

1. Expect banner `AXL P4 audio-output probe v0.1.0-dev` with no tone.
2. Type `STATUS`. Output should say AUDIO=off and AMP=off.
3. Type **HEADPHONES** for the headphone jack, or **SPEAKER** for the correct vendor speaker. The selected test plays one short tone, mutes, and stops I2S. Headphone test leaves the speaker amplifier off. Do not increase volume or change wiring while powered if the tone is inaudible.
4. Paste the serial output and report whether the tone was audible, clear, and from the intended output. A software PASS confirms transmission only; actual sound is the physical acceptance gate. A headphone pass does not verify the speaker amplifier. Neither verifies mic, PTT, or speech recognition.
5. A failure locks out further tests until reset. Leave power off before rechecking connections; no continual fault retries.

The probe uses the same known PTT reference pin map (I2C SDA7/SCL8, ES8311 address 0x18; I2S MCLK13/BCLK12/WS10/DOUT9, amplifier GPIO53) with no DIN. The bundled Apache-2.0 ES8311 files are byte-for-byte copies of the existing AXL PTT reference driver; keep their license with the sketch. Test volume and sample amplitude are fixed and conservative, not an assertion of measured acoustic level.

## Status

Development candidate only. Compilation tracked by the AXL PTT GitHub Actions gate. Physical output acceptance pending. No PTT, S3, Showduino or main branch changes.
