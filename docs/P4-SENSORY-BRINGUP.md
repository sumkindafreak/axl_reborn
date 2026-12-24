# AXL Reborn — P4 eyes and ears revamp

Status: architecture and bench plan; no P4 firmware, compile, flash or hardware test in this change. The previous S3 sketch and local AI Studio remain available and unchanged. This work is independent of Showduino.

## Target
Toby ordered the pictured Waveshare ESP32-P4-WIFI6-DEV-KIT, apparently bundle A. The listing shows a camera, ribbon and separate speaker; confirm the actual PCB revision, camera sensor marking and included speaker when the kit arrives. Waveshare documents a 2-lane MIPI CSI port supporting the OV5647, ES8311 audio codec, onboard mic, speaker amp/connector and an ESP32-C6 wireless companion. Use the board-specific vendor camera/audio demos; a similar P4 board name is not evidence of a matching pinout.

## Responsibilities
- **P4 sensory front end:** local mic capture, speaker playback, camera capture and eventually wake-word/face-presence experiments. First firmware has no servo driver, AI-to-motion route, or public streaming. Local face detection is an optional later experiment, not face recognition.
- **PC brain:** retain existing local Ollama conversation. Initially keep typed or local Studio speech as a fallback. Move audio input/output to the P4 only after proving each device and then a consented local connection. General conversation stays on the PC, not the microcontroller.
- **Motion:** retain the independent S3 logic-only bench, where available. Keep real actuators disconnected. Do not inherit Showduino pin maps or reuse the AXL S3 sketch unchanged on P4. Optional later handoff requires measured geometry, independent support, locally verified arming and an operator-approved motion controller. A camera or language model never grants motion authority.

## Bring-up order
1. Confirm delivered kit and exact revision. Preserve shipped firmware if practical. Establish the vendor demo toolchain and record its version. Use Waveshare's board-specific ESP-IDF multimedia path if needed, as an isolated new target; do not change the existing Arduino IDE workflow or claim Arduino camera/audio parity without a compile and hardware evidence.
2. **Speaker only:** play a short, low-volume local test clip through the shipped/verified speaker. **Mic only:** make a short requested recording or inspect levels locally. Start half-duplex (no simultaneous playback and listening) to avoid self-triggering; confirm no capture when idle. No servo rail.
3. **Camera only:** with the correct vendor sensor/demo and board powered off before connecting the ribbon, capture one local frame of a test card. Confirm the sensor ID, image orientation, and actual stream format. Keep camera off by default, with a clear indicator when active. No remote stream or retention by default.
4. Add the isolated P4 media firmware/adapter only after those baselines are recorded. Trial a manual listen/speak round trip over a local link; add wake detection only after mic quality and echo behaviour are measured. ESP-SR supports P4 wake-word models; a custom “Hey AXL” model is not assumed. Check reconnect, latency, muted/disabled state and the no-device-output invariant before combining features.

References: [Waveshare kit hardware and demos](https://www.waveshare.com/wiki/ESP32-P4-WIFI6-DEV-KIT), [Espressif ESP-SR on P4](https://docs.espressif.com/projects/esp-sr/en/latest/esp32p4/getting_started/readme.html), [WakeNet support](https://docs.espressif.com/projects/esp-sr/en/latest/wake_word_engine/README.html).

## 24 December architecture decision
Toby confirmed a single-P4 target for media, Wi-Fi and motion, with an external 16-channel PWM servo controller. This supersedes the earlier proposed separate S3 motion-controller path for the new target, but the S3 logic-only baseline and the tested P4 PTT firmware remain untouched. Ollama remains on the PC. The [head/neck research](INMOOV-HEAD-NECK-RESEARCH.md) defines the proposed logical slots, separate motion-task and I2C planning; no powered motion or pin allocation is released.

### Camera development reference (Arduino-first)

Waveshare's [Arduino 3.3.11 examples](https://github.com/waveshareteam/ESP32-P4-Platform/blob/main/examples/arduino/README.md) include an OV5647 [preview sketch](https://github.com/waveshareteam/ESP32-P4-Platform/blob/main/examples/arduino/examples/Camera_Preview/Camera_Preview.ino) using the Platform control bus. The preview assumes a display; the AXL target is a separate headless, operator-requested one-frame diagnostic. Keep it separate from PTT until compile and physical frame tests pass. No need to buy a screen. The existing PTT codec initializes the board I2C bus on GPIO7/8; verify one owner and camera driver compatibility before combining. Do not instantiate two independent drivers on those same pads. Reserve the second controller for motion subject to exact GPIO audit. No camera is enabled in PTT, and no camera frames or vision-based physical motion have been tested.
