# AXL pose preview (v0.1.2 development)

This is a model, not a robot controller. It cannot open a port, write a PWM
position, arm an actuator or generate piston positions. Arduino serial output
starts with `SIM ONLY` and the offline trace uses `SIM_ONLY`; neither is a
measurement. Ordinary PCA9685 full-off and MPU6050 diagnostic commands remain
separate. Keep servo V+ and all servo leads disconnected and support the neck if
checking the Arduino build. Do not replace an installed sketch just to run the
offline simulator.

## Run without a board

From a checkout with Bash and a C++17 compiler:

```sh
bash scripts/preview-axl.sh NOD
bash scripts/preview-axl.sh SPEAKING 600 4 80 900
bash scripts/preview-axl.sh CURIOUS 1000 2
bash scripts/test-host.sh
```

The preview prints a CSV trace every 50 ms. Use `IDLE`, `NOD`, `SHAKE`,
`CURIOUS`, `THINKING`, `LISTENING` or `SPEAKING`. Unsupported FRITZ-only
names (e.g. blink, wink or brow flash) are rejected, not remapped to
unrelated mechanics. Intensity is 0–1000; an optional capability mask is
1=eye X, 2=eye Y, 4=jaw, 8=yaw, 16=pitch, 32=roll. The refusal of unsupported
gestures and the suppression mask for partial gestures distinguish unavailable
features from measured neutral values. The default enables all *model* axes,
not physical capabilities.

Eye, yaw, pitch and roll coordinates are signed indices; jaw is a one-way
closed-to-open index. The software-only JawRange accepts distinct 0–1000
endpoints (optional final CLI arguments, in closed/open order), rejects edits during an active preview, and clamps nothing silently
at the intent boundary. Speaking consumes one bounded envelope sample at a time
and returns to the model's closed position after 500 ms without a new sample.
One-shot gestures settle to neutral after 400 ms. The figures are preview
timing, not rates, degrees, safe servo limits or an approved trajectory.

## Arduino bench serial commands

Use the same `AXL_Bench.ino` sketch and Arduino-ESP32 3.3.11 as documented
in [the bench guide](ARDUINO-BENCH.md). `SIM <GESTURE>` starts a simulation
with intensity 700. `SIM STATUS` samples that simulation and `SIM RESET`
discards it. Use the offline trace to see the full frames without typing
against a timer. The SIM code owns no reference to I2C, GPIO, the PCA9685 or
the diagnostic core; there is no serial arm or physical command. Hardware
and model data must not share a status field in a future Studio UI.

## Boundary for the next adapter

The existing ArduinoBus plus BenchCore remain the logic-only hardware adapter.
The semantic preview is deliberately not connected to the older host
pulse-planning model or to ArduinoBus. No physical calibration parser,
transport, gesture actuation or three-piston trajectory is approved. Do not
connect a future semantic adapter to the PCA9685 until calibration, coordinated
geometry, interlocks and independent support/stop have been separately reviewed.
