/*
  AXL Reborn | Arduino IDE bench commissioning v0.1.2-dev
  Board target: ESP32-S3 Dev Module, Arduino-ESP32 3.3.11.
  Purpose: logic-only PCA9685 diagnostics and optional MPU6050 tilt telemetry.
  NEVER CONNECT SERVO POWER for this commissioning sketch. No code path enables
  PWM or moves a servo. The loaded neck must be mechanically supported.
*/
#include <Arduino.h>
#include <Wire.h>
#include <cstring>
#include "src/BenchCore.hpp"
#include "src/PosePreview.hpp"

using namespace axl::bench;

// Proposed pins from the upstream ESP32-S3 design; verify your exact board.
// Set OE to a confirmed wired pin only. -1 means it is NOT connected/controlled.
constexpr int PIN_I2C_SDA = 8;
constexpr int PIN_I2C_SCL = 9;
constexpr int PIN_PCA_OE = -1;
constexpr uint32_t I2C_HZ = 100000;
constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t SAMPLE_MS = 50;
constexpr uint32_t TELEMETRY_MS = 200;
constexpr uint32_t FRESH_MS = 150;
constexpr size_t COMMAND_CAPACITY = 48;
constexpr size_t MAX_SERIAL_BYTES_PER_LOOP = 64;
static_assert(PIN_I2C_SDA != PIN_I2C_SCL, "I2C pins must differ");
static_assert(PIN_PCA_OE < 0 || (PIN_PCA_OE != PIN_I2C_SDA && PIN_PCA_OE != PIN_I2C_SCL), "OE must not share I2C pins");

// Translate the portable core's checked register operations to Arduino Wire.
class ArduinoBus final : public RegisterBus {
public:
  bool probe(uint8_t address) override {
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
  }
  bool write(uint8_t address, uint8_t reg, uint8_t value) override {
    Wire.beginTransmission(address);
    const bool buffered = Wire.write(reg) == 1 && Wire.write(value) == 1;
    const uint8_t result = Wire.endTransmission();
    return buffered && result == 0;
  }
  bool read(uint8_t address, uint8_t reg, uint8_t* data, size_t length) override {
    Wire.beginTransmission(address);
    if (Wire.write(reg) != 1) { Wire.endTransmission(); return false; }
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(address, length, true) != length) {
      while (Wire.available()) Wire.read();
      return false;
    }
    for (size_t i = 0; i < length; ++i) {
      const int value = Wire.read();
      if (value < 0) return false;
      data[i] = static_cast<uint8_t>(value);
    }
    return true;
  }
};

axl::preview::Simulator preview; // No reference to Wire, GPIO or a servo driver.
ArduinoBus bus;
PcaDiagnostics pca(bus);
Mpu6050 imu(bus);
TiltReference reference;
ImuSample latestSample{};
Tilt latestTilt{};
bool busReady = false;
bool imuFresh = false;
bool streamEnabled = false;
uint32_t lastSampleAttempt = 0;
uint32_t lastSampleTime = 0;
uint32_t lastTelemetry = 0;
char command[COMMAND_CAPACITY]{};
size_t commandLength = 0;
bool discardLine = false;

// OE is active-low. We never pull it low. A physical fail-safe OE pull-up /
// power isolation must be independent of software, especially during reset.
void assertOutputDisable() {
  if (PIN_PCA_OE >= 0) {
    digitalWrite(PIN_PCA_OE, HIGH);
  }
}

void printHelp() {
  Serial.println(F("\nCommands (newline terminated):"));
  Serial.println(F("  HELP       command list"));
  Serial.println(F("  STATUS     I2C, PCA register status, IMU and output-disable state"));
  Serial.println(F("  PROBE      re-detect optional MPU6050; clear its relative reference"));
  Serial.println(F("  SAFE       set PCA9685 channels FULL OFF and check register readback"));
  Serial.println(F("  IMU        latest acceleration, gyro and gravity tilt"));
  Serial.println(F("  ZERO       set relative pitch/roll reference after one second still"));
  Serial.println(F("  STREAM ON  IMU telemetry at 5 Hz"));
  Serial.println(F("  STREAM OFF stop periodic telemetry"));
  Serial.println(F("  SIM <name> preview NOD, SHAKE, CURIOUS, THINKING, LISTENING, SPEAKING or IDLE"));
  Serial.println(F("  SIM STATUS read preview coordinates; SIM RESET discard the preview"));
  Serial.println(F("No ARM, PWM, MOVE, Wi-Fi, OTA or AI commands are exposed in this sketch."));
}

void probeDevices() {
  assertOutputDisable();
  reference.reset();
  imuFresh = false;
  if (!busReady) { Serial.println(F("ERR I2C unavailable; check pins and restart.")); return; }
  Serial.println(pca.probe() ? F("I2C 0x40 ACK (not chip identity verification)") : F("I2C 0x40 no ACK"));
  if (imu.begin()) Serial.printf("MPU6050 detected at 0x%02X; relative zero cleared.\n", static_cast<unsigned>(imu.address()));
  else Serial.println(F("MPU6050 not detected/configured; optional sensor, bench remains usable."));
}

bool sampleIsFresh(uint32_t now) {
  return imuFresh && imu.detected() && (now - lastSampleTime <= FRESH_MS);
}

void printStatus() {
  Serial.println(F("AXL Bench v0.1.2-dev | Arduino ESP32-S3 | LOGIC ONLY"));
  Serial.printf("I2C: %s SDA=%d SCL=%d Hz=%lu\n", busReady ? "initialised" : "unavailable", PIN_I2C_SDA, PIN_I2C_SCL, static_cast<unsigned long>(I2C_HZ));
  if (busReady) {
    if (pca.probe()) Serial.println(pca.verifyAllOff() ? F("PCA: ACK, all 16 FULL OFF bits read back") : F("PCA: ACK, full-off unverified; servo supply must remain disconnected"));
    else Serial.println(F("PCA: no ACK at 0x40"));
  }
  if (PIN_PCA_OE >= 0) Serial.printf("OE: commanded HIGH at GPIO%d (physical state not verified)\n", PIN_PCA_OE);
  else Serial.println(F("OE: not software wired; hardware output isolation NOT verified"));
  Serial.printf("MPU: %s | sample: %s | reference: %s | quiet=%u/20\n", imu.detected() ? "detected" : "absent/failed", sampleIsFresh(millis()) ? "fresh" : "not fresh", reference.zeroed() ? "relative zero set" : "not set", static_cast<unsigned>(reference.quietSamples()));
  Serial.println(F("Motion: not implemented/enabled. Do not connect servo power."));
}

void printImu() {
  if (!sampleIsFresh(millis())) { Serial.println(F("IMU unavailable/stale; PROBE to reconnect.")); return; }
  Serial.printf("ACC[g] %.3f,%.3f,%.3f | GYRO[deg/s] %.2f,%.2f,%.2f | TEMP[C] %.1f\n",
    latestSample.ax, latestSample.ay, latestSample.az, latestSample.gx, latestSample.gy, latestSample.gz, latestSample.temperatureC);
  if (!latestTilt.usable) { Serial.println(F("TILT invalid: gravity estimate not suitable")); return; }
  Serial.printf("TILT sensor axes[deg] pitch=%.2f roll=%.2f | quiet=%s", latestTilt.pitch, latestTilt.roll, latestTilt.stationary ? "yes" : "no");
  if (reference.zeroed()) Serial.printf(" | relative pitch=%.2f roll=%.2f", reference.pitch(latestTilt), reference.roll(latestTilt));
  Serial.println();
}

void printPreview(uint32_t now) {
  const auto sample = preview.read(now);
  const auto& p = sample.pose;
  Serial.printf("SIM ONLY active=%u eye_x=%d eye_y=%d jaw=%d yaw=%d pitch=%d roll=%d suppressed=%u\n",
    static_cast<unsigned>(sample.active), p.eyeX, p.eyeY, p.jaw, p.yaw, p.pitch, p.roll,
    static_cast<unsigned>(sample.suppressed));
}

void dispatchPreview(const char* line) {
  const uint32_t now = millis();
  if (strcmp(line, "STATUS") == 0) { printPreview(now); return; }
  if (strcmp(line, "RESET") == 0) { preview.reset(); printPreview(now); return; }
  axl::preview::Gesture gesture{};
  if (!axl::preview::parse(line, gesture)) { Serial.println(F("ERR unsupported simulation gesture")); return; }
  if (preview.request(gesture, 700, now) != axl::preview::Result::Accepted) {
    Serial.println(F("ERR unsupported simulation capability")); return;
  }
  printPreview(now);
}

void dispatchCommand(const char* line) {
  if (strcmp(line, "HELP") == 0) printHelp();
  else if (strcmp(line, "STATUS") == 0) printStatus();
  else if (strcmp(line, "PROBE") == 0) probeDevices();
  else if (strcmp(line, "SAFE") == 0) {
    assertOutputDisable();
    if (busReady && pca.forceAllOff()) Serial.println(F("OK 16 FULL OFF bits read back. Physical power isolation still required."));
    else Serial.println(F("ERR full-off not verified; keep servo power disconnected."));
  } else if (strcmp(line, "IMU") == 0) printImu();
  else if (strcmp(line, "ZERO") == 0) {
    if (sampleIsFresh(millis()) && reference.zero(latestTilt)) Serial.println(F("OK relative zero set (sensor axes, not a motion calibration)."));
    else Serial.println(F("ERR hold the IMU still for at least one second; fresh valid sample required."));
  } else if (strcmp(line, "STREAM ON") == 0) { streamEnabled = true; Serial.println(F("OK telemetry on")); }
  else if (strcmp(line, "STREAM OFF") == 0) { streamEnabled = false; Serial.println(F("OK telemetry off")); }
  else if (strncmp(line, "SIM ", 4) == 0) dispatchPreview(line + 4);
  else Serial.println(F("ERR unknown command; type HELP."));
}

// Read serial incrementally, bound each loop's work and discard overlong lines
// instead of accidentally interpreting a command prefix.
void serviceSerial() {
  for (size_t n = 0; n < MAX_SERIAL_BYTES_PER_LOOP && Serial.available(); ++n) {
    const int byte = Serial.read();
    if (byte < 0) break;
    const char c = static_cast<char>(byte);
    if (c == '\r' || c == '\n') {
      if (discardLine) Serial.println(F("ERR line too long or invalid byte"));
      else if (commandLength) { command[commandLength] = '\0'; dispatchCommand(command); }
      commandLength = 0; discardLine = false;
    } else if (!discardLine) {
      if (c < ' ' || c > '~' || commandLength + 1 >= COMMAND_CAPACITY) discardLine = true;
      else command[commandLength++] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    }
  }
}

void sampleImu(uint32_t now) {
  if (!busReady || !imu.detected() || now - lastSampleAttempt < SAMPLE_MS) return;
  // A delayed loop must not count interrupted samples as one continuous quiet window.
  if (imuFresh && now - lastSampleTime > FRESH_MS) { reference.reset(); imuFresh = false; }
  lastSampleAttempt = now;
  if (!imu.read(latestSample)) {
    imuFresh = false; reference.reset();
    Serial.println(F("ERR MPU6050 read failed; zero cleared; use PROBE.")); return;
  }
  latestTilt = estimateTilt(latestSample);
  reference.observe(latestTilt);
  imuFresh = true; lastSampleTime = millis();
}

void setup() {
  if (PIN_PCA_OE >= 0) {
    digitalWrite(PIN_PCA_OE, HIGH);
    pinMode(PIN_PCA_OE, OUTPUT);
  }
  assertOutputDisable(); // first; never enable PWM
  Serial.begin(SERIAL_BAUD);
  Serial.println(F("\nAXL Reborn Arduino Bench v0.1.2-dev - SERVO POWER MUST BE DISCONNECTED"));
  busReady = Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_HZ);
  if (busReady) Wire.setTimeOut(20);
  probeDevices();
  printHelp();
}

void loop() {
  assertOutputDisable();
  serviceSerial();
  const uint32_t now = millis();
  sampleImu(now);
  if (streamEnabled && now - lastTelemetry >= TELEMETRY_MS) { lastTelemetry = now; printImu(); }
  delay(1); // yield to the ESP32 scheduler; no motion path exists
}
