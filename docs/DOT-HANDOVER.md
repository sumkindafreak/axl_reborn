# DOT — AXL Reborn development assignment

Date: 20 December 2026  
Project: AXL OS — The Reawakening  
Repository: https://github.com/sumkindafreak/axl_reborn  
Deployment state: logic-only bench v0.1.1; powered motion NOT released.

## Assignment

Dot, take ownership of continuing AXL Reborn, the independent AI control platform for an existing original InMoov head, motorised eyes/jaw and three-piston neck. Be proactive: inspect the repository, implement tested software rather than merely recommend it, use separate development branches, and keep the tracker current. Work independently wherever software simulation permits. Ask the owner only for meaningful hardware measurements, physical commissioning and creative decisions. Never compromise the separate Showduino schedule or repository. No paid services, hardware purchases or automatic physical movement without owner approval.

## Verified starting point

- Code baseline commit: `ff094f097497ab4971a2b9f0556a0be60def38b5` on main. Compare it with the latest main before editing; this document may add a later documentation-only commit.
- Upstream ASTRO: `aa0123fb196847f33c0604a3f0cc083ecdbc19de`, pinned as `upstream/ASTRO`. Preserve attribution and third-party terms; do not copy FRITZ/InMoov mechanical assets. New AXL code licensing awaits owner decision.
- The repository is public for now. Never commit secrets, API keys, Wi-Fi credentials, local calibration, release signing keys or private logs.
- Host regression tests: 1,903 motion-gate tests and 51 Arduino diagnostic-core checks, total 1,954 local checks on the baseline; [GitHub host run](https://github.com/sumkindafreak/axl_reborn/actions/runs/50668739588) passed.
- [Arduino compile run](https://github.com/sumkindafreak/axl_reborn/actions/runs/50668739638) passed on generic ESP32S3 Dev Module, Espressif Arduino core 3.3.11. Earlier equivalent test on the same commit used 330,222 bytes (25%) program storage and 23,912 bytes (7%) global RAM.
- [Arduino source sketch](../firmware/AXL_Bench/AXL_Bench.ino) and [bench guide](ARDUINO-BENCH.md) are complete for logic-only use. It has `setup()`, `loop()`, optional MPU6050 detection and telemetry, serial commands and PCA9685 full-off diagnostics. It never enables PWM. No powered servo, physical IMU, real neck motion, hardware e-stop or OTA test has been conducted.

## Architecture and constraints

- ESP32-S3 Arduino framework (Arduino IDE 2.x, target Espressif 3.3.11), PCA9685 on I2C and optional MPU6050 on the same logic bus.
- Proposed I2C: GPIO8 SDA / GPIO9 SCL; PCA9685 0x40, MPU6050 0x68 or 0x69. Exact user board, pins, power and actuators are unconfirmed.
- Proposed seven actuator channels: horizontal eyes 0, vertical eyes 1, jaw 2, head yaw 3, front/left/right neck pistons 4/5/6. Verify linked eyes and separate yaw; do not treat these assignments as verified wiring.
- Adapt ASTRO's PC-hosted voice/AI, semantic gestures and Studio where appropriate. Keep the Arduino controller independent of MyRobotLab and cloud availability. Do not enable paid OpenAI usage or home automation by default.
- MPU6050 measures acceleration and angular rates and can estimate gravity-relative pitch/roll in static conditions. It cannot supply absolute yaw or actual actuator positions. No automated levelling until geometry, mounting transform, control limits, and fault behaviour are physically validated.

## Priority development stages

1. **Audit and preserve working baseline:** read README, architecture, tracker, hardware profile, bench sketch, tests and pinned ASTRO source. Re-run host and Arduino builds. Confirm final branch head and CI; do not reset or overwrite any unrelated owner changes.
2. **AXL simulation and interface:** design logical pose/gesture adapter, named gestures (nod, shake, curious, thinking, listening, speaking) and capability-based suppression of unsupported FRITZ expressions. Build an AXL-specific simulator and calibration interface with clear simulated versus real-device state. Test jaw mapping, endpoint limits, deterministic behaviour and timeouts. Simulator poses never energise hardware.
3. **Physical motion adapter development:** develop isolated Arduino hardware abstraction, verified profile validation, local arming, hardware independent power isolation and stop handling, stale-link handling, speed/acceleration limits, and group trajectory validation. Use mocks/host tests and logic-only firmware variants first. Review the exact board, servos, supply and stop circuit before any hardware-enabled build. No generic servo sweep or guessed safe calibration.
4. **Three-piston neck:** obtain photographs, actual measurements/geometry, individual calibrated actuator limits and support/stop arrangements. Determine coordinated kinematics and complete trajectories, not independent raw servo positions. Validate intermediate geometry, loads and collision envelope offline. Request owner approval and supported, guarded bench testing before enabling real movement. Add optional IMU telemetry first; closed-loop correction only after separate validation.
5. **Studio and AI:** reuse or adapt the upstream conversation and motion intent layers, create AXL-specific live status/calibration controls, personality, interruption-aware jaw synchronisation, named gestures and local manual priority. No AI access to raw PWM, arming, calibration, clearing faults or firmware changes. Test simulated conversation before any powered integration. Add authenticated local transport; never expose access publicly by default.
6. **Reliability and release:** maintain build gates (host checks + Arduino CI), document installation on the owner's Arduino IDE, regression tests, hardware checks, release ZIP and changelog. Implement safe authenticated OTA only when explicitly scoped and verified; do not permit updates during armed/moving operation.

## Hardware confirmation needed from owner

Request model/board photos or exact names for ESP32-S3, PCA9685 and MPU module; servo models, supply voltage/current and power distribution; neck linkage photos and dimensions; eye mechanism; physical stop/guard and head support. The owner can verify the logic-only bench with servo V+ and leads disconnected. Do not use arbitrary calibration numbers, unverified pinouts or copy ASTRO's servo power rating. A safety stop that removes holding power can cause a gravity-loaded head to fall: mechanical support and safe stop must be independently addressed.

## Permanent development requirements

- Never sacrifice existing working behaviour or regression coverage.
- Full compile-ready Arduino sketches with all headers, actual setup/loop, clear pin definitions and useful serial diagnostics. No stubs in release candidates.
- All hardware movement remains disarmed after boot, disconnect, stop, fault and reset; explicit local operator arm and verified calibration required. Preserve physical independent safeguards; software is not a substitute.
- Do not flash FRITZ firmware unchanged onto AXL. Preserve current working logic-only firmware until hardware development is separately verified.
- Clearly distinguish planned, implemented, host-tested, compiled, physically tested and released.
- Build after each material edit; verify GitHub workflows and exact commit. Never promote a failed change to main. Use reviewable branches and small commits; update the tracker and document known limitations.
- Keep development in AXL Reborn only; leave Showduino untouched.
- Continue until a verified milestone or genuine hardware/approval blocker, not merely a list of recommendations.

## First requested milestone from Dot

Deliver an AXL-specific simulation and hardware-adapter development branch that builds against Arduino-ESP32 3.3.11, retains the current bench diagnostics, and passes both existing and new regression tests. Produce an updated development tracker with concrete evidence, an exact list of required hardware information, and a bench commissioning checklist. Do not power or enable the head until the owner can perform the required real tests.

Start by reading the repository. Report meaningful progress and ask for the owner only when a physical measurement or approval is essential.
