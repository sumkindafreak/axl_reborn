# AXL Reborn

**AXL OS v0.1.0 — The Reawakening** · Arduino IDE bench commissioning

An independent AI animatronic control platform for AXL, an existing InMoov robot with the original head, motorised eyes and jaw, and a three-piston neck. The intended system reuses ASTRO's conversation, browser Studio, motion scheduling and transport while replacing its FRITZ-specific hardware mapping with an AXL-specific implementation.

## Current status

The v0.1.2 development branch adds a software-only named pose preview via an offline CSV trace or the Arduino Serial Monitor. It never arms the head. The v0.1.1 diagnostic baseline is preserved below.

The repository now includes **AXL Bench v0.1.1**, a complete Arduino IDE sketch for logic-only ESP32-S3 commissioning, PCA9685 diagnostics and optional MPU6050 tilt telemetry. This is not a powered-motion release; disconnect servo power and support the neck. The host simulation and its regression tests remain available. No physical servo has been driven or calibrated. The upstream submodule is unchanged. MyRobotLab is not a runtime dependency of the planned system.

## Start here

- [Run AXL Local Brain Studio on Windows](docs/LOCAL-BRAIN.md)

- [Arduino IDE bench setup and command guide](docs/ARDUINO-BENCH.md)
- [Architecture and work plan](docs/ARCHITECTURE.md)
- [Hardware and bench commissioning](docs/BENCH-COMMISSIONING.md)
- [Run the logic-only pose preview](docs/POSE-PREVIEW.md)
- [P4 motion scheduler simulation](docs/P4-MOTION-SIMULATION.md)
- [Development tracker](docs/DEVELOPMENT.md)
- [Provisional hardware profile](hardware/axl-head-v0.1.json)
- [Upstream attribution and licence](NOTICE.md)

## Run the host tests

On a machine with Bash and a C++17 compiler installed:

```bash
bash scripts/test-host.sh
```

No API keys, internet access, servos, ESP32 or external C++ libraries are required. The tests exercise simulated pulse planning and the Arduino bench core with a fake I2C bus. They do not prove mechanical safety.

## Upstream reference

The ASTRO source is pinned to commit `aa0123fb196847f33c0604a3f0cc083ecdbc19de` in `upstream/ASTRO` (see `upstream.lock`). Initialise it with `git submodule update --init --recursive` when working from a Git clone. Do not upload the upstream firmware unchanged to AXL.

## Non-negotiable development boundaries

- Existing Showduino repositories and firmware remain untouched.
- AXL boots motion-disabled; only explicit local operator authority may arm physical movement after validated commissioning.
- AI may request supported named expressions, gaze and gestures, never raw servo pulses, safety operations or firmware changes.
- No assumed servo ranges, pinout, current rating or neck geometry may become usable physical defaults.
- The three neck pistons are a coupled mechanism; independent live jogging and generic servo sweeps are prohibited while linked.
- Keep credentials, Wi-Fi details, local calibration and private diagnostic logs out of Git.
