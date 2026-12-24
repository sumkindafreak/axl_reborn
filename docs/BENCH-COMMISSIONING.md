# AXL bench commissioning — required before powered motion

This is a planning and recording checklist, not an instruction to energise unknown hardware. The [Arduino bench guide](ARDUINO-BENCH.md) covers logic-only testing with servo power disconnected.

## 1. Inventory with power disconnected

- Photograph and identify the head rotation actuator, eye linkage, jaw actuator and all three neck pistons. Confirm whether the eyes are mechanically linked on each axis.
- For the new single-P4 target, identify the delivered Waveshare PCB and chip revision, actual 16-channel controller and exposed pins. For the legacy S3 diagnostic only, record the exact ESP32-S3 model. In either case record servo models, rated voltage and current, power distribution and fuse protection.
- Record each actuator's control type (position servo vs continuous rotation or modified feedback). Confirm the existing wiring supports the planned controller before connecting it.
- If an MPU6050 is installed in the skull, record mounting orientation and confirm 3.3 V-compatible I2C logic. Treat static tilt as diagnostic until independently calibrated.
- Mechanically support the head/neck against gravity. Identify pinch and crush points. Keep hands and faces clear during any motion.
- Determine a safe physical stop design including power interruption, support against falling, and local reset. A software stop alone must not be treated as a hardware emergency stop.

## 2. Isolated commissioning (future phase)

- Check logic and the actual PWM breakout with servo power and leads disconnected. Verify boot output is disabled on a logic analyzer; verify the real OE polarity and external bias before relying on it. If it is a PCA9685, it can retain/output programmed PWM after a P4-only reset or bus failure while remaining separately powered. A board-level default OE state varies. Verify the hardware inhibit and independent stop concept on dummy outputs first; no powered servos until mechanical support and physical release gates are satisfied.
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

- New single-P4 target: exact Waveshare board and silkscreen revision, detected chip revision, USB mode, flash/PSRAM, sensor marking and matching Arduino profile. Legacy S3-only diagnostic: exact ESP32-S3 board/module and usable GPIO; do not require a second S3 for the P4 target.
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

## Single-P4 fault-test additions (planning only)

- With all servos disconnected and motor rail isolated, use dummy signal loads or a logic analyzer to check boot, P4-only reset with the PWM logic kept powered, bus disconnection/stuck transaction, loss of the local command link, and recovery without automatic re-arm. No real pulse values or pin allocation are specified here. Record the observed result including output inhibit timing and failure behavior. A software full-off register write cannot be the only stop mechanism because the bus may not respond.
- If the breakout is PCA9685, verify grouped frame application using its update-on-STOP behavior with synthetic fixture values only; inject partial writes in a fake driver before any physical signal test. Never assume an I2C STOP rolls back previous register writes. Treat a failed/partial update as a latched fault, not as a known pose. See [NXP datasheet sections 7.3–7.4](https://www.nxp.com/docs/en/data-sheet/PCA9685.pdf). The eventual neck's path and support must be verified independently.
