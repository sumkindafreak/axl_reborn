# S3 sensory bench — hardware results

Date: 2026-12-28 (UTC). Temporary ESP32-S3 board; final controller remains ESP32-P4. No powered actuators, Wi-Fi, always-on capture or hardware changes to P4/Showduino.

## Source provenance

- Review firmware commit `7c01102389797fc670e01bf18216eff69d96cdf3`; Arduino core 3.3.11 target and host notebook checks passed, [run 52173207508](https://github.com/sumkindafreak/axl_reborn/actions/runs/52173207508).
- Owner-provided `axl_reborn-main.zip` is an earlier archive of `ff094f097497ab4971a2b9f0556a0be60def38b5`. All 19 regular files match that Git tree byte-for-byte. SHA-256 `427cb858000111ab2d6cb1c4a6a05deaf8efea03a58e35ac447e2d318035eb1b`. It does not contain the S3 sensory sketch. Preserve it unchanged. Await the complete local flashed sketch folder before using it as an exact local-source baseline.
- Test logs identify `AXL S3 sensory / SD notebook bench v0.1.0-dev`. They establish hardware behavior, not an independently read-back binary hash or the exact IDE version/configuration.

## Owner-reported physical bench results

| Test | Observed | Status |
|---|---|---|
| Flash | 16,777,216 bytes | PASS |
| PSRAM | 8,388,608 bytes after OPI selection | PASS |
| Camera | PID 0x5640, JPEG 320 x 240, 3,246 bytes | PASS (frame and boundary check) |
| Card | 480 MiB, mounted | PASS |
| SD probe | Write/read/delete reported pass | PASS |
| Snapshot | `/AXL_S3_TEST/frame_000.jpg`, 3,250 bytes; write/read verification | PASS |
| JPEG on PC | Opens as a recognisable but blurred desk image | PASS (viewability); focus quality pending |
| Notebook | Explicit remember, power-cycle/reset and remount, same value recalled | PASS |
| Forget | Not yet tested with disposable key | PENDING |

Unknown-command messages before successful capture did not prevent the subsequent tests. The recall attempt before mounting correctly failed; recall after mount returned the expected value. Preserve the existing explicit-memory behavior and no-format/no-overwrite controls. No personally identifying memory content, images, credentials or SD contents are published in this report.

## Next stage

Investigate sensor/driver autofocus support and an explicitly started local-network camera preview. Keep the known-good sketch recoverable, camera/SD pin map unchanged, no automatic image retention, no public endpoint and no actuator output. Compile and test every new stage separately before physical acceptance.

### Baseline clarification (same date)
The second owner archive contained the identical 19 earlier files. The owner confirmed the installed v0.1.0 sketch had not been edited; the only reported change was the OPI PSRAM setting. Use the exact delivered v0.1.0 source as the next development baseline; preserve both original archives and the prior firmware. This is owner-confirmed source provenance, not independent readback of the flashed program.

## V0.2.0-dev physical smoke test — 19:40 UTC

Source delivered: `fb035f84fa5fe0059e9f52cc9faaabd6fee6203b`; [CI 52366950273](https://github.com/sumkindafreak/axl_reborn/actions/runs/52366950273) passed original and V0.2 Arduino core 3.3.11 compilation and host tests. Owner serial output identifies V0.2.0-dev.

| Test | Observed | Status |
|---|---|---|
| Boot with PSRAM off | 0 bytes; CAMERA refused with explicit OPI PSRAM error | PASS (guard) |
| Boot after enabling OPI | 16,777,216 bytes flash; 8,388,608 bytes PSRAM; 303,748 bytes free heap | PASS |
| Boot peripheral state | Camera, SD and Wi-Fi off; servos not controlled | PASS (reported state) |
| Camera | OV5640 PID 0x5640, JPEG 320 x 240, 3,806 bytes | PASS |
| FOCUS | Native autofocus API not enabled in Arduino core; diagnostic reports unavailable without changing registers | PASS (guard); physical focus unverified |
| Live preview | Await explicitly started private AP and browser test | PENDING |
| SD notebook V0.2 | No new card tests reported | PENDING |

Do not diagnose a lens fault from the unavailable API. Assess live preview first and investigate a pinned Arduino-compatible autofocus path without changing the known-good camera/SD configuration. The prior V0.1 physical pass remains independently recoverable. No credentials or images included.

### Autofocus compatibility investigation

- [Espressif camera driver](https://github.com/espressif/esp32-camera) documents its optional OV5640 autofocus API and compile-time configuration. Enabling a macro in the sketch alone cannot add support to precompiled Arduino camera libraries.
- [0015/ESP32-OV5640-AF release 0.1.1](https://github.com/0015/ESP32-OV5640-AF/releases/tag/0.1.1) (MIT-licensed project) provides an independent Arduino-compatible candidate using the existing sensor register callbacks. Audit before use: its current implementation stores signed bus errors in unsigned variables, performs unchecked writes, and selects continuous autofocus. Do not adopt it unchanged as a verified diagnostic. Prefer an explicitly triggered, bounded operation with checked bus transactions, no changes on boot, and recovery to the previous camera mode. Alternatively evaluate a compatible official driver build without overriding the known-good core.
- Camera PID is not proof of motor supply or lens hardware. Do not apply the third-party project's AI-Thinker wiring modification to this V1695 board. First assess the live picture in good light and at a stable distance; if necessary identify this specific module's AF power path from documentation. No wiring change authorized or performed.

## V0.2 private Wi-Fi preview — 19:44 UTC

- Owner confirmed the live camera picture displayed on the phone. Serial log also reports AP successfully started and the local browser URL. **PASS: private live preview, first session.**
- End of session reported preview off and Wi-Fi disabled. A Wi-Fi default network-stack callback registration error (12308) appeared near shutdown. The firmware prints the shutdown message unconditionally, so independent radio-off verification and a second start/stop cycle remain pending. Investigate the exact Arduino-core teardown path before claiming repeatable operation.
- No Wi-Fi credential, actual SSID, image, or raw log containing credentials is retained here. Image quality and physical autofocus are still unverified. SD notebook V0.2 regression test remains pending.

### Image quality clarification — 20:01 UTC

Owner discovered a plastic protective cover on the camera. This may explain the initial blurred image independently of autofocus support. Pause any autofocus driver change pending a new live picture after removal of the protective cover. Do not remove fixed optical parts or change wiring. Image improvement is not yet confirmed. The prior valid-frame and phone preview passes remain valid.

At 20:05 UTC the owner reported the image is much clearer after removing the protective cover, although image quality is not ideal. The S3 camera is only a temporary test unit; the final AXL camera will be the same type, not this physical unit. Defer autofocus driver changes until the final module needs them. Next milestone: one explicitly requested picture interpreted by a local PC vision model, without modifying the working S3 firmware.
