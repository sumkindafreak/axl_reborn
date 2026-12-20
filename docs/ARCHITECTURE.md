# Architecture — v0.1

## Target stack

```text
Microphone / speaker
         |
ASTRO Brain (PC, OpenAI Realtime; personality and named behaviours)
         | authenticated, bounded semantic commands
AXL Studio (browser; monitoring, simulation and local calibration)
         | USB or authenticated local Wi-Fi
AXL motion controller (ESP32-S3, Arduino framework; bench sketch available)
         | logical pose -> calibrated physical actuator group
PCA9685 -> independent eyes/jaw/yaw + coupled three-piston neck
```

The AI service initially remains PC-hosted, as in ASTRO; a future onboard brain is an investigation, not a v0.1 requirement. No MyRobotLab process is required. Internet loss must not interrupt the local safety controller. Cloud conversation uses separately billed API usage; no paid services are enabled by this commit.

## Upstream impact audit

At the pinned upstream commit:

| Upstream location | Finding | AXL work |
| --- | --- | --- |
| `astroos/components/astro_core/fritz_core/joints.{h,cpp}` | 13 fixed FRITZ joint IDs; built-in uncalibrated pulse defaults | Keep semantic compatibility where useful, separate calibrated physical outputs; remove physical use of assumed ranges |
| `astroos/components/astro_core/fritz_core/controller.{h,cpp}` | Fixed-size pose/calibration arrays and per-channel PWM mapping | Introduce hardware-profile adapter, independent physical arming and grouped neck trajectory execution |
| `astroos/components/astro_core/fritz_core/behaviour.*` | FRITZ expression and gaze library | Translate supported motions; no-op unsupported anatomy without fake telemetry |
| `hardware/astro-hardware.json` and local-services hardware generator | Single FRITZ hardware description | Separate AXL profile and board pinout; no guessed ratings |
| `studio/src/components/servo/NeckPad.tsx` | Pan/tilt control, no roll or coupled calibration | Add coordinated yaw/pitch/roll request and separate guided safe commissioning flow |
| `brain/src/server/robot/intents.ts` | Named expressions, gaze, jaw and gestures; no raw AI pulses | Retain intent allowlist, map unsupported lip/brow/lid motions out |
| `brain/src/client/lipsync.ts` and `speechMotion.ts` | Speech amplitude and transcript motion | Map bounded jaw openness; interruption must close jaw only via safe trajectory |

## Physical and logical separation

- Semantic eye X and Y are coordinated (assuming linked eyes); do not map two competing logical eye values to one channel.
- Jaw input is closed-to-open, not a generic signed axis.
- Head yaw may be a separate axis; actual mechanism must be inspected.
- Neck pitch and roll require a measured, coordinated trajectory across all three pistons. There is no generic conversion from degrees to pulses for an unmeasured linkage.
- Host-only simulation currently accepts individually bounded axes and named measured **endpoint** triples. Endpoint validity is insufficient for real motion: trajectories, speed/acceleration, intermediate constraints and load support still need physical validation.

## Trust and fail-safe design

Firmware must own arming and command timeout, calibration validation and range limits, fault latches, local physical stop sensing, and coherent group updates. AI must not control calibration, raw PWM, arming, reset, update signing or physical stop clearing. USB/Wi-Fi loss must transition to a verified physical safe state. A disabled PWM or power rail may allow a gravity-loaded head to fall; mechanical support and safe-stop design must be demonstrated before powering the complete neck. No automatic re-arm after a reset, fault, disconnect, or stop.

The host foundation models explicit operator arm/clear authority, calibration validity, timeout, latched stop and complete group frames. It does not implement electrical stop circuitry, real motion output, trajectory kinematics, network authentication, or physical safety certification. The Arduino logic-only bench firmware implements checked PCA9685 full-off diagnostics and optional MPU6050 telemetry without a PWM-enable path. The upstream ESP-IDF implementation remains reference material; the AXL firmware target is Arduino-ESP32.

## Semantic preview (v0.1.2 development)

The new shared C++ preview models linked gaze, jaw openness and logical yaw/pitch/roll. ASTRO at the pinned revision has 13 FRITZ-specific joints and separate semantic intents; its pulse defaults and unsupported facial anatomy are not imported. The offline CLI and Arduino SIM serial path use the same preview and never link it to a hardware writer. There is no translation from model pitch or roll to individual pistons. See [the preview guide](POSE-PREVIEW.md).

## Optional skull IMU

MPU6050 shares the I2C bus at 0x68 or 0x69. The Arduino commissioning sketch detects it by identity, samples acceleration and angular velocity and estimates gravity-relative pitch/roll with a temporary zero reference. It reports invalid/stale data and does not drive the neck. Absolute yaw, motor position, closed-loop control and calibrated sensor-to-head transform remain future work.
