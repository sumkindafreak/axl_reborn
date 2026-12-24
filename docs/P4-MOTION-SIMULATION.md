# AXL P4 motion scheduler — simulation-only development

This standalone Arduino IDE sketch and host model prepare the timing structure for the single-P4 architecture. The previous PTT and ESP32-S3 bench sketches remain unchanged. No actuator outputs, calibration, pins, I2C, PCA9685 access, AI network link, or camera are implemented here. No physical motion is requested. Keep the head supported and servo cables/power disconnected; this is not a replacement for the PTT firmware or a physical safety controller.

## What the model does

- Runs a nominal 20 ms scheduler task on P4; serial input and status printing are in the Arduino loop, not the task. Bounded eight-event input queue and single latest-frame output queue. No bus or media workload in this sketch; timing with camera/audio/Wi-Fi is not measured.
- Separate body and jaw preview lanes are combined as one coherent *logical* snapshot. A jaw envelope sample does not overwrite a nod/shake/tilt. Jaw samples expire at 500 ms, and one-shot body gestures at 400 ms. This makes later speech interruption and gaze choreography testable without physical motion.
- The model discards commands older than 100 ms (including invalid future timestamps), detects a scheduling gap exceeding 100 ms, and latches a preview fault for deliberately injected journal rejection or queue overflow. STOP is a separate task notification, processed at the next scheduler iteration; it purges the queue and stops both previews. CLEAR clears a model fault to stopped, not running. START starts the model only; no power or arming is available.
- The in-memory journal records a complete snapshot or rejects it; rejection leaves its prior complete frame intact and the scheduler reports fault with inactive model coordinates. This is a software transaction test only, not a model of PCA9685 I2C atomicity, real OE state or safe motion.
- Existing PosePreview header is mirrored byte-for-byte in the stand-alone sketch to work in Arduino IDE without special additional includes. Host and Arduino jobs require equality with the original header; do not edit a single copy in isolation.

The six coordinates are dimensionless, not servo angles or pulses. No three-piston mapping is attempted. All supported axes are enabled in the demo model, not confirmed hardware.

## Test without a board

From the repository run `bash scripts/test-host.sh`. The new focused test covers independent jaw/body gestures, stale and invalid input, capability suppression, silence, stop, fault/clear/restart, journal failure, clock rollover, range and simultaneous lane updates. It retains all existing test commands.

## P4 standalone serial preview (only after board profile is identified)

Core 3.3.11 as used by PTT. Use the detected silicon profile: Waveshare Rev1.1/chip v1.3 uses prev3; Rev1.2/chip v3.1 uses postv3. Refer to the existing PTT README and board FAQ. Keep motor power and all servo cables disconnected; don't flash the existing PTT setup merely to run a simulation. The CI compile gates for both profiles are separate from physical testing.

Open `firmware/AXL_P4_Sim/AXL_P4_Sim.ino`. Serial Monitor 115200, newline. Type commands:

| Command | Model result |
| --- | --- |
| STATUS | Latest model frame, state 0=stopped, 1=running, 2=faulted |
| START | Begin model preview from stopped |
| STREAM ON / STREAM OFF | Toggle 10 Hz serial display |
| NOD / SHAKE / CURIOUS / THINKING / LISTENING / IDLE | Body gesture or body-only idle |
| SPEECH 0..1000 | One jaw envelope sample, not a recording or speech engine |
| SILENCE | Close the model jaw without ending the body gesture |
| STOP | Stop and purge preview, not a physical stop |
| CLEAR | Clear a model fault, still stopped until START |

Fault 0=none, 1=deadline, 2=queue overflow, 3=journal. Commands are queued and state appears in STATUS or STREAM; the serial sketch does not acknowledge completion of a physical operation. A failed create of the task leaves the simulation unavailable. No raw PWM, network or physical arm commands are accepted.

## Before physical integration

Use the actual board and servo inventory and [commissioning gates](BENCH-COMMISSIONING.md). First a separate P4 logic-only PWM diagnostic and dummy-output reset/bus-fault tests; then measured actuator ranges and coordinated neck geometry and independent mechanical support/protection. Hardware inhibit is not guaranteed by a software task; an independently powered PWM breakout can retain outputs after host reset. Keep existing PTT code and the separate camera diagnostic milestone isolated until tested. This simulation is a development scaffold, not a physical release.
