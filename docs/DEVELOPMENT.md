# Development tracker

Milestone: **AXL OS v0.1.0 — The Reawakening**

| Work item | Status | Evidence / exit gate |
| --- | --- | --- |
| Independent `axl_reborn` repository | Established | Existing owner commit preserved |
| Upstream ASTRO mapping audit | Complete for initial design | Pinned source and architecture notes |
| AXL provisional head/neck inventory | Draft, owner mechanics confirmed | Confirm models, electrical ratings, wiring and exact mechanisms |
| Host-only motion gate and pose mapping | Implemented | Run `bash scripts/test-host.sh`; synthetic calibration only |
| ESP32-S3 Arduino logic-only bench | Implemented | Compile against Espressif core 3.3.11; no servo-power bench test yet |
| MPU6050 optional diagnostics | Implemented | Fake-I2C tests; verify sensor identity, axes and zero on the physical bench |
| Arduino physical motion adapter | Planned | Verify real hardware, disabled output circuitry, safe local arming and trajectories |
| Real neck kinematics and coordinated trajectories | Blocked on mechanical measurements | Verify geometry and safe motion envelopes, load support, speed and acceleration |
| Studio calibration and simulator adaptation | Planned | AXL-specific anatomy and group commissioning; simulator parity |
| Brain, voice, jaw and named gestures | Planned | Test simulated dialogue then physical commissioning with AI disabled until approved |
| Camera/face tracking | Future | Vision design and privacy review |
| Full hardware verification | Not performed | Owner bench run, recorded stop and fault tests, release approval |

The Arduino logic-only commissioning sketch is included, but no powered-motion release firmware is provided. Do not flash upstream ASTRO's FRITZ firmware on the assembled InMoov.
