# Development tracker

Milestone: **AXL OS v0.1.0 — The Reawakening**

| Work item | Status | Evidence / exit gate |
| --- | --- | --- |
| Independent `axl_reborn` repository | Established | Existing owner commit preserved |
| Upstream ASTRO mapping audit | Complete for initial design | Pinned source and architecture notes |
| AXL provisional head/neck inventory | Reference research complete; fitted hardware unverified | [Original InMoov servo research](INMOOV-HEAD-NECK-RESEARCH.md); confirm roll master/slave vs independent vs passive, actual models, supply and linkage |
| Host-only motion gate and pose mapping | Implemented | Run `bash scripts/test-host.sh`; synthetic calibration only |
| ESP32-S3 Arduino logic-only bench | Implemented | Compile against Espressif core 3.3.11; no servo-power bench test yet |
| MPU6050 optional diagnostics | Implemented | Fake-I2C tests; verify sensor identity, axes and zero on the physical bench |
| Arduino diagnostic adapter | Preserved in v0.1.2 development | 51 fake-I2C checks; serial preview has no actuator route |
| P4 physical motion adapter | Single-P4 + 16-channel PWM target agreed; hardware commissioning pending | Separate bounded motion task and pin/bus audit; verify breakout, output inhibit, independent support/stop and trajectories |
| Real neck kinematics and coordinated trajectories | Blocked on mechanical measurements | Verify geometry and safe motion envelopes, load support, speed and acceleration |
| Single-P4 simulation scheduler | Implemented; model tests | [Motion simulation](P4-MOTION-SIMULATION.md); standalone task with two preview lanes and fault handling; compiler and hardware gates separate |
| AXL semantic pose preview | Implemented and host-tested | 2,065 model checks and 6 CLI checks; software-only simulated endpoints and capability masks |
| Studio calibration and local transport | Planned | Editable physical calibration and authenticated transport not implemented |
| Local Brain Studio | Implemented; mock integration tested | PC-hosted Ollama, bounded recent dialogue, optional on-device voice, virtual jaw. Verify on Toby’s PC with a real model. |
| Powered AI-to-motion link | Not implemented | Physical commissioning and operator approval required first |
| Camera/face tracking | Future | Vision design and privacy review |
| Full hardware verification | Not performed | Owner bench run, recorded stop and fault tests, release approval |

The Arduino logic-only commissioning sketch is included, but no powered-motion release firmware is provided. Do not flash upstream ASTRO's FRITZ firmware on the assembled InMoov.

## Assignment 002 evidence

Baseline `ff094f0` to `554a181` changes only the handover document. Re-ran 1,903 existing motion-gate and 51 fake-I2C checks before development. On this branch all 1,954 baseline checks still pass, plus 2,065 pose preview checks and 6 CLI checks (4,025 total). The pinned Arduino-ESP32 3.3.11 job is the Arduino build gate; see [branch workflow results](https://github.com/sumkindafreak/axl_reborn/actions?query=branch%3Adot%2Faxl-simulation-001) for the exact tested SHA. A compiler pass is not physical acceptance.
