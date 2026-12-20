# AXL Arduino IDE bench v0.1.1

**This is a logic-only commissioning release, not a powered-motion release.** Do not connect the servo V+ supply or the head's servo leads to the PCA9685 during this test. Mechanically support the full neck against gravity. The sketch never sends an output-enable, servo position, pulse test, or arm command. It cannot prove that an independently powered controller is already safe.

## Arduino IDE setup

1. Install Arduino IDE 2.x. In Boards Manager install **esp32 by Espressif Systems 3.3.11**, the version selected for this build. If the board package is not listed, add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` to Additional Boards Manager URLs.
2. Download the repository ZIP and extract it, or download the `AXL_Bench_Arduino_0.1.1` workflow artifact. Open `firmware/AXL_Bench/AXL_Bench.ino` from the repository (or `AXL_Bench/AXL_Bench.ino` in the artifact). Keep its `src` folder alongside the sketch.
3. Select **ESP32S3 Dev Module** only if that matches your board; choose the correct port and flash/PSRAM settings for the actual module. For native USB use USB Mode **Hardware CDC and JTAG**, USB CDC On Boot **Enabled**. For a USB-UART bridge use that board's documented upload/serial settings instead. The automated build targets the generic ESP32-S3 with native USB CDC.
4. Verify the exact board's pins. GPIO8 and GPIO9 are only the proposed S3 defaults. Change `PIN_I2C_SDA` and `PIN_I2C_SCL` near the top of the sketch if needed. The optional OE pin is `-1` by default, meaning no OE line is driven. Never assume a disconnected OE means outputs are disabled.
5. Compile and upload with only logic power present; open Serial Monitor at **115200 baud**, newline enabled. Type `HELP` to view commands.

The sketch uses Arduino's built-in `Arduino.h` and `Wire.h` plus a local header. No external library, API key or Wi-Fi connection is needed. There is no MyRobotLab or ESP-IDF command-line setup required.

## Hardware: logic connections only

| Device | Signal | Proposed ESP32-S3 connection |
| --- | --- | --- |
| PCA9685 | SDA | GPIO8 |
| PCA9685 | SCL | GPIO9 |
| PCA9685 | Logic VCC | 3.3 V (only a verified compatible breakout) |
| PCA9685 | GND | Logic ground |
| PCA9685 | V+ servo rail | **Disconnected** |
| MPU6050 (optional) | SDA | Same GPIO8 |
| MPU6050 (optional) | SCL | Same GPIO9 |
| MPU6050 (optional) | Logic power | Use a verified 3.3 V-compatible breakout and its rated supply |
| MPU6050 (optional) | GND | Logic ground |

Verify breakout schematics and actual I2C pull-up voltage; never expose ESP32-S3 pins to 5 V logic. PCA9685 address proposed `0x40`. MPU6050 is detected at `0x68` or `0x69` only after a matching WHO_AM_I register; other sensor identities are not configured. No other MPU variants are claimed. On many PCA9685 breakout boards OE is pulled low by default. Physical output disable, mechanical support and power isolation must be independent of software. The board has no identity register; acknowledgement from `0x40` does not prove it is a PCA9685. Only use `SAFE` after confirming the device and physically disconnecting servo power.

## Serial Monitor commands

| Command | Expected operation |
| --- | --- |
| `STATUS` | Bus health, PCA acknowledgement/full-off register status, sensor freshness and optional OE command |
| `PROBE` | Re-detect optional MPU6050, reset relative tilt reference |
| `SAFE` | Write the PCA9685 all-channel FULL OFF flag, check all 16 channel registers; does not verify electrical power safety |
| `IMU` | Read latest 6-axis data and sensor-axis gravity-derived angle estimates |
| `STREAM ON` / `STREAM OFF` | Toggle live 5 Hz telemetry |
| `ZERO` | Capture a temporary diagnostic pitch/roll reference after a continuous quiet sample window |
| `HELP` | List commands |

For testing MPU, place the sensor still on a level table, type `STREAM ON`, then gently change the sensor orientation. Check the pitch and roll axes against the physical movement. An MPU6050 has a 3-axis accelerometer and a 3-axis gyroscope; static pitch/roll estimates use gravity. They can be distorted by movement, vibration and mounting orientation. The sketch exposes raw angular rate, not absolute yaw; no magnetometer or position feedback is present. `ZERO` is not physical head calibration and is not saved. On read failure the module is marked absent, relative reference is cleared, and a fresh `PROBE` is required. No IMU is necessary for PCA diagnostics.

In the v0.1.2 development sketch, `SIM <GESTURE>`, `SIM STATUS` and `SIM RESET` produce software-only preview coordinates. They do not change PCA or MPU diagnostics. See [the preview guide](POSE-PREVIEW.md).

## Next development gate

Mount an identified IMU rigidly on the skull, record sensor axes, validate raw data and determine the sensor-to-head orientation. Later, after safe neck geometry and trajectories are established, use tilt readings as auxiliary feedback. The MPU cannot establish actuator position or protect against pinch/stall by itself; closed-loop correction and physical safety are not implemented. Do not flash original ASTRO firmware unchanged. No motion, network, OTA or AI runtime is present in this sketch.

References: [Arduino ESP32 I2C](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/i2c.html); [PCA9685 datasheet](https://www.nxp.com/docs/en/data-sheet/PCA9685.pdf); [MPU6050 register map](https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map.pdf).
