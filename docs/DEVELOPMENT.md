# Development tracker

Milestone: **AXL OS v0.1.0 — The Reawakening**

| Work item | Status | Evidence / exit gate |
| --- | --- | --- |
| Independent `axl_reborn` repository | Established | Existing owner commit preserved |
| Upstream ASTRO mapping audit | Complete for initial design | Pinned source and architecture notes |
| AXL provisional head/neck inventory | Draft, owner mechanics confirmed | Confirm models, electrical ratings, wiring and exact mechanisms |
| Host-only motion gate and pose mapping | Implemented | Run `bash scripts/test-host.sh`; synthetic calibration only |
| ESP32-S3/ESP-IDF hardware adapter | Planned | Compile on selected board; verify disabled outputs, safe local arming |
| Real neck kinematics and coordinated trajectories | Blocked on mechanical measurements | Verify geometry and safe motion envelopes, load support, speed and acceleration |
| Studio calibration and simulator adaptation | Planned | AXL-specific anatomy and group commissioning; simulator parity |
| Brain, voice, jaw and named gestures | Planned | Test simulated dialogue then physical commissioning with AI disabled until approved |
| Camera/face tracking | Future | Vision design and privacy review |
| Full hardware verification | Not performed | Owner bench run, recorded stop and fault tests, release approval |

No release firmware is included yet. Do not flash upstream ASTRO's FRITZ firmware on the assembled InMoov.
