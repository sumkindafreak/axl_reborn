#pragma once

// AXL Arduino commissioning core. This file is independent of Arduino and can
// be verified using a fake I2C bus. There is deliberately no PWM-enable method.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace axl::bench {

// Every transaction reports success; no missing read can become a valid sample.
class RegisterBus {
public:
    virtual ~RegisterBus() = default;
    virtual bool probe(std::uint8_t address) = 0;
    virtual bool write(std::uint8_t address, std::uint8_t reg, std::uint8_t value) = 0;
    virtual bool read(std::uint8_t address, std::uint8_t reg, std::uint8_t* data, std::size_t length) = 0;
};

constexpr std::uint8_t pcaAddress = 0x40;
constexpr std::uint8_t pcaAllOffHigh = 0xFD;
constexpr std::uint8_t pcaFirstOffHigh = 0x09;
constexpr std::uint8_t pcaFullOff = 0x10;
constexpr std::size_t pcaChannels = 16;

// Report only I2C acknowledgement and register state: PCA9685 has no silicon
// identity register. Neither an ACK nor full-off readback proves physical safety.
class PcaDiagnostics {
public:
    explicit PcaDiagnostics(RegisterBus& bus) : bus_(bus) {}
    bool probe() { return bus_.probe(pcaAddress); }
    bool verifyAllOff() {
        for (std::size_t ch = 0; ch < pcaChannels; ++ch) {
            std::uint8_t value = 0;
            const auto reg = static_cast<std::uint8_t>(pcaFirstOffHigh + 4 * ch);
            if (!bus_.read(pcaAddress, reg, &value, 1) || (value & pcaFullOff) == 0) return false;
        }
        return true;
    }
    // Operator-requested SAFE operation, with servo power disconnected. The
    // all-channel full-off bit takes priority over full-on and normal PWM.
    bool forceAllOff() {
        return probe() && bus_.write(pcaAddress, pcaAllOffHigh, pcaFullOff) && verifyAllOff();
    }
private:
    RegisterBus& bus_;
};

constexpr std::uint8_t mpuWhoAmI = 0x75;
constexpr std::uint8_t mpuExpectedId = 0x68;
constexpr std::uint8_t mpuDataStart = 0x3B;
constexpr std::array<std::uint8_t, 2> mpuAddresses{0x68, 0x69};
constexpr double accelCountsPerG = 16384.0; // +/-2g
constexpr double gyroCountsPerDps = 131.0;  // +/-250 deg/s
constexpr double radToDeg = 57.29577951308232;

struct ImuSample {
    double ax = 0, ay = 0, az = 0; // sensor-axis acceleration, g
    double gx = 0, gy = 0, gz = 0; // sensor-axis angular velocity, deg/s
    double temperatureC = 0;
};
struct Tilt {
    double pitch = 0, roll = 0, magnitudeG = 0, angularRateDps = 0;
    bool usable = false;  // roughly gravity-dominated; not a safety guarantee
    bool stationary = false;
};

inline std::int32_t signedWord(std::uint8_t high, std::uint8_t low) {
    const std::uint32_t value = (static_cast<std::uint32_t>(high) << 8) | low;
    return value >= 32768u ? static_cast<std::int32_t>(value) - 65536 : static_cast<std::int32_t>(value);
}
inline ImuSample decodeSample(const std::array<std::uint8_t, 14>& bytes) {
    return {signedWord(bytes[0], bytes[1]) / accelCountsPerG,
            signedWord(bytes[2], bytes[3]) / accelCountsPerG,
            signedWord(bytes[4], bytes[5]) / accelCountsPerG,
            signedWord(bytes[8], bytes[9]) / gyroCountsPerDps,
            signedWord(bytes[10], bytes[11]) / gyroCountsPerDps,
            signedWord(bytes[12], bytes[13]) / gyroCountsPerDps,
            signedWord(bytes[6], bytes[7]) / 340.0 + 36.53};
}
inline Tilt estimateTilt(const ImuSample& s) {
    Tilt t{};
    if (!std::isfinite(s.ax) || !std::isfinite(s.ay) || !std::isfinite(s.az) ||
        !std::isfinite(s.gx) || !std::isfinite(s.gy) || !std::isfinite(s.gz)) return t;
    const double yz = std::hypot(s.ay, s.az);
    t.magnitudeG = std::hypot(s.ax, yz);
    t.angularRateDps = std::hypot(s.gx, std::hypot(s.gy, s.gz));
    // Reject near-freefall, high acceleration, and roll-singular positions.
    t.usable = t.magnitudeG >= 0.85 && t.magnitudeG <= 1.15 && yz >= 0.05;
    if (!t.usable) return t;
    t.pitch = std::atan2(-s.ax, yz) * radToDeg;
    t.roll = std::atan2(s.ay, s.az) * radToDeg;
    t.stationary = t.angularRateDps <= 3.0 && t.magnitudeG >= 0.95 && t.magnitudeG <= 1.05;
    return t;
}
inline double relativeAngle(double angle, double reference) {
    return std::remainder(angle - reference, 360.0);
}

class Mpu6050 {
public:
    explicit Mpu6050(RegisterBus& bus) : bus_(bus) {}
    bool begin() {
        address_ = 0;
        for (const auto address : mpuAddresses) {
            std::uint8_t id = 0;
            if (!bus_.probe(address) || !bus_.read(address, mpuWhoAmI, &id, 1) || id != mpuExpectedId) continue;
            // Wake device, use gyro clock, enable all axes, DLPF, 100 Hz rate,
            // +/-250 dps gyro and +/-2g accelerometer. Read back each setting.
            const std::array<std::array<std::uint8_t, 2>, 6> registers{{
                {{0x6B, 0x01}}, {{0x6C, 0x00}}, {{0x1A, 0x03}},
                {{0x19, 0x09}}, {{0x1B, 0x00}}, {{0x1C, 0x00}}
            }};
            bool configured = true;
            for (const auto& item : registers) {
                std::uint8_t value = 0;
                if (!bus_.write(address, item[0], item[1]) ||
                    !bus_.read(address, item[0], &value, 1) || value != item[1]) {
                    configured = false; break;
                }
            }
            if (configured) { address_ = address; return true; }
        }
        return false;
    }
    bool detected() const { return address_ != 0; }
    std::uint8_t address() const { return address_; }
    bool read(ImuSample& out) {
        if (!detected()) return false;
        std::array<std::uint8_t, 14> bytes{};
        if (!bus_.read(address_, mpuDataStart, bytes.data(), bytes.size())) {
            address_ = 0; // explicit reprobe required after loss
            return false;
        }
        out = decodeSample(bytes);
        return true;
    }
private:
    RegisterBus& bus_;
    std::uint8_t address_ = 0;
};

// Relative orientation is diagnostic only. A one-second run of quiet samples
// is required, and a disconnect/reprobe invalidates the previously set zero.
class TiltReference {
public:
    static constexpr std::size_t requiredQuietSamples = 20;
    void reset() { quiet_ = 0; zeroed_ = false; pitch0_ = 0; roll0_ = 0; }
    void observe(const Tilt& tilt) {
        if (tilt.usable && tilt.stationary) {
            if (quiet_ < requiredQuietSamples) ++quiet_;
        } else quiet_ = 0;
    }
    bool zero(const Tilt& tilt) {
        if (quiet_ < requiredQuietSamples || !tilt.usable || !tilt.stationary) return false;
        pitch0_ = tilt.pitch; roll0_ = tilt.roll; zeroed_ = true; return true;
    }
    bool zeroed() const { return zeroed_; }
    std::size_t quietSamples() const { return quiet_; }
    double pitch(const Tilt& t) const { return relativeAngle(t.pitch, pitch0_); }
    double roll(const Tilt& t) const { return relativeAngle(t.roll, roll0_); }
private:
    std::size_t quiet_ = 0;
    bool zeroed_ = false;
    double pitch0_ = 0, roll0_ = 0;
};
} // namespace axl::bench
