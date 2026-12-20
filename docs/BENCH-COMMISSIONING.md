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
