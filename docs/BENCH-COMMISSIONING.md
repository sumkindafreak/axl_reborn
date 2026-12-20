# AXL bench commissioning — required before powered motion

This is a planning and recording checklist, not an instruction to energise unknown hardware. The [Arduino bench guide](ARDUINO-BENCH.md) covers logic-only testing with servo power disconnected.

## 1. Inventory with power disconnected

- Photograph and identify the head rotation actuator, eye linkage, jaw actuator and all three neck pistons. Confirm whether the eyes are mechanically linked on each axis.
- Record the exact ESP32-S3 board model and exposed pins, PCA9685 wiring, servo models, manufacturer-rated voltage and current, power distribution and fuse protection.
- Record each actuator's control type (position servo vs continuous rotation or modified feedback). Confirm the existing wiring supports the planned controller before connecting it.
- If an MPU6050 is installed in the skull, record mounting orientation and confirm 3.3 V-compatible I2C logic. Treat static tilt as diagnostic until independently calibrated.
- Mechanically support the head/neck against gravity. Identify pinch and crush points. Keep hands and faces clear during any motion.
- Determine a safe physical stop design including power interruption, support against falling, and local reset. A software stop alone must not be treated as a hardware emergency stop.

## 2. Isolated commissioning (future phase)

- Check logic and the PCA9685 with servo power disconnected; verify boot output remains disabled.
- Calibrate individual unloaded/disconnected linkages under local operator control; do not apply a generic pulse sweep or arbitrary centre. Establish direction, safe range, neutral, rate and intended voltage for each actuator.
- Verify jaw closed and open endpoints conservatively; prevent linkage strain.
- Reconnect only after confirming mechanical alignment and a supported, stable neutral pose. Never independently sweep a connected neck piston.
- Establish the neck's physical geometry and supported coordinated trajectories for pitch and roll. Start with conservative envelopes; inspect every intermediate point and stall risk. Verify movement and loads with appropriate physical safeguards before expanding the envelope.
- Confirm power capacity from actual servo ratings, wiring capability, connector limits and measured simultaneous loads. Do not copy ASTRO supply size blindly for a larger InMoov neck.

## 3. Release gates

- All real calibration explicitly verified; default and corrupt/missing config remain disarmed.
- Manual-only low-energy commissioning, physical stop and safe support proved before AI is enabled.
- Stop while moving, power loss, boot/reset, timeout, disconnect, repeated play, interrupted speech, invalid commands, mechanical collision bounds and exclusive operator control tested.
- Record firmware version, board, servo config revision, test method, result and any remaining limitations. No deployment label until hardware testing passes.

Local hardware calibration should not be published without review. Store private values outside Git using `local-calibration.json` or `local-hardware.json`.

## Assignment 002 hardware evidence to collect when the bench phase starts

Record each as verified or unknown. Leave hardware photos and calibration
private unless their publication is approved.

- Exact ESP32-S3 board/module, USB mode, usable GPIO and flash/PSRAM.
- PCA9685 breakout model, logic supply and bus pull-up voltage, I2C address and
  independently verified OE/output inhibit arrangement.
- MPU6050 breakout and its identity, selected address and physical mounting
  orientation; record whether it is absent.
- Servo make/model and feedback type for both eye axes, jaw, yaw and each
  piston; eye linkage arrangement, separate yaw confirmation, channel labels
  and cable mapping.
- Servo rail labelled voltage/current, branch fusing and connector ratings;
  diagram of logic versus actuator power, grounding and local power isolation.
- Neck geometry with a scale: fixed and moving attachment positions, pivot and
  linkage travel, assembled neutral and where support, hard stops and guards
  act. No guessed sweep, range or actuator coupling.
- Document a supported, isolated state after stop, disconnect and loss of
  motor power. Software Full Off does not prove the neck cannot fall.

For logic-only acceptance, document independent support and disconnected
servo V+ and servo leads, then use the existing diagnostic guide to record
boot/status, the expected device identity where available, Full Off readback,
optional MPU diagnostics (or absence), and SIM-only serial output. No head
movement is expected or requested. Stop if isolation or board identity cannot
be established; do not connect any actuator to resolve a diagnostic.
