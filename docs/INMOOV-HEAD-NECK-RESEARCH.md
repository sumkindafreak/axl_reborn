# AXL original head and three-piston neck — actuator research (2026-12-24)

Research and proposed logical integration only. No powered-motion firmware, calibration, physical result or release is introduced. AXL remains independent of Showduino. Preserve the existing P4 push-to-talk and S3 logic-only diagnostics.

## Identifying the mechanism

Gaël Langevin's earlier head uses two linked eye axes, one jaw, a nod/pitch actuator and a separate head swivel/yaw actuator. The 2018 revised neck is derived from Bob Houston's articulated mechanism and adds a sideways-tilt (roll) mechanism. The visible three pistons do not prove three independent control channels: Gaël documents several rear-roll hardware arrangements, including an electrically master/slaved pair and a motor plus passive follower. Bob's remix is a distinct mechanism; do not assume their geometry or wiring is interchangeable. The newer i2Head is not AXL's original head.

Sources:
- [Original eye mechanism](https://inmoov.fr/eye-mechanism-to-download/)
- [Original neck and jaw](https://inmoov.fr/neck-and-jaw/)
- [2018 revised neck, creator's explanation](https://groups.google.com/g/inmoov/c/NPedcaiYIc4)
- [Creator's three rear-roll arrangements](https://groups.google.com/g/inmoov/c/_rFuXCv_5Xc)
- [InMoov software's six semantic head axes and optional eyelids](https://inmoov.fr/mrl-head-with-voice-control/)
- [Classic hardware BOM](https://inmoov.fr/default-hardware-map/)

## Proposed channel inventory (not a wiring instruction)

| Logical driver slot | Function | Fitted evidence |
|---|---|---|
| 0 | Linked eye horizontal | Model, linkage and connector unknown |
| 1 | Linked eye vertical | Model, linkage and connector unknown |
| 2 | Jaw opening | Model and horn orientation unknown |
| 3 | Separate head rotation/yaw | Inspect actuator and coupling |
| 4 | Front piston/pitch | Inspect front link and servo |
| 5 | Left rear roll piston / roll master | Inspect controller, feedback and linkage |
| 6 | Right rear roll piston, only when independently controllable | May be master-slaved or passive; not automatically a PWM output |
| 7–8 | Optional original-head eyelids, if actually fitted and individually controlled | No AXL evidence yet |

Full independent three-piston plus separate yaw and linked eyes/jaw would use seven position outputs for six logical axes (eye X/Y, jaw, yaw, pitch, roll). A paired master/slave roll arrangement exposes one roll-control input; the seventh channel stays unused. A passive follower consumes none. Optional eyelids would add output(s), not mandatory hardware. If the eyes differ from the classic two-servo linkage, revise based on hardware evidence. Keep slots disabled unless explicitly verified.

Reference servo models, not a shopping list: classic InMoov specifies two HS-805BB for pitch/yaw, HK15298B for jaw and DS929HV-type eye servos. Revised roll variants use different actuators, e.g. HK15298B or PDI-6225MG-300. Check every fitted label, including whether an actuator was internally modified. Do not copy the original MyRobotLab pulse mappings or ranges.

## Proposed motion architecture

- PC local AI sends only named intents. Toby confirmed the target is one ESP32-P4 for audio, camera, Wi-Fi and motion, plus one external 16-channel PWM servo controller (2026-12-24). PCA9685 is the expected chip, pending actual breakout identification. No second ESP32-S3 required in the new target; preserve the existing S3 logic-only reference. Use the PWM controller as a signal generator, not a servo power supply. [NXP PCA9685 datasheet](https://www.nxp.com/docs/en/data-sheet/PCA9685.pdf). One 16-output device has capacity for all expected signals if their actual control types and common PWM frequency are compatible. Separate suitably rated and fused motor distribution from logic; verify actual servo voltage, connector and simultaneous-load requirements before specifying supply. Do not power head servos from ESP32 pins or assume an arbitrary breakout can carry neck current. OE is signal inhibit only and cannot prevent a gravity-loaded head falling.
- Map logical pitch and roll to the proven mechanical variant; rear pistons share a coupled mechanism with front support. No independent in-place jogging or generic sweep. Coordinate all relevant actuators through validated trajectories with bounds enforced across the complete path and verified transitions. No motion limit, direction, neutral, voltage or pin is inferred from public diagrams.
- MPU6050 is optional read-only tilt/rate telemetry first; it cannot measure absolute yaw or all joint positions. Do not implement automatic levelling or face tracking of the physical head until separately verified. Keep existing local arm, stop/fault and disconnect release gates; no language-model power/arm authority.
- Staged future behaviour: eye gaze, jaw synchronized to actual playback (including interruptions), then controlled yaw, nod and curiosity tilt, then combined movements. Blinks only if eyelids exist. All commands initially simulation-only. Physical movement requires measured safe trajectories, local approval and independently supported/guarded head; no automatic motion on reboot or link restore.

### Single-P4 partitioning and pin audit

- Retain the current P4 PTT build as a separately tested baseline. Add an isolated motion scheduler task with bounded deadlines and a narrow intent/status queue. No blocking network, voice or camera operations in motion scheduling. Audio, Wi-Fi and future camera/SD work must not share motion timing responsibility. Task isolation is not an independent safety system; P4 reset or failure must not leave hazardous holding or motion.
- ESP32-P4 has two standard hardware I2C controllers ([Espressif I2C guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/peripherals/i2c.html)). Prefer reserving a separate controller/bus for the PWM board and any optional IMU, subject to actual board pin availability and pull-ups. Do not reconfigure the existing audio-codec control bus. Cross-check the exact Waveshare revision against audio, camera, SD, C6 Wi-Fi, UART, Ethernet and button usage before nominating GPIO. No new physical pin assignments yet.
- Confirm PWM chip and board label, 3.3 V logic compatibility, I2C address, compatible single PWM frequency across fitted servos, logic/output inhibit arrangement and separate rated fused motor rail. A hardware-local stop and head support must be verified before any powered movement. On boot, timeout, reset or loss of link, motion remains unarmed; no automatic re-arm or move to unverified neutral.

## One power-off inventory to resolve remaining ambiguity

Collect the rear neck photo showing all three pistons and their cable connections, front/back skull photos showing eye/jaw and yaw layout, and clear servo labels. Trace whether the two rear rolls have separate intact three-wire position control, a master/slave connection, or a passive mechanical follower. Record the original controller/connector channel labels, servo manufacturer's rated voltage and current, supply label and protective arrangements. Note actual mounting geometry and keep the neck mechanically supported. Keep private evidence and calibration out of public Git.

After inventory, use the logic-only bench on the selected exact board, validate unloaded actuator separately under local supervision and classify roll mechanism before proposing any powered test. This supersedes the assumption that all seven slots must be energized. Existing hardware profile remains provisional, no calibration defaults added. See [bench commissioning](BENCH-COMMISSIONING.md) for physical gates.
