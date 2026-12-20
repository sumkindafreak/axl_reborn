#pragma once

// Host-only motion planning model. It intentionally contains no servo driver,
// GPIO, network handler, or physical output. Real AXL trajectories and safety
// commissioning are separate release gates.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace axl::sim {

constexpr std::size_t actuatorCount = 7;
constexpr std::size_t pwmChannelCount = 16;
constexpr std::uint16_t protocolMinUs = 500;
constexpr std::uint16_t protocolMaxUs = 2500;
constexpr std::uint64_t commandTimeoutMs = 500;

enum class Actuator : std::size_t { EyeX, EyeY, Jaw, Yaw, NeckFront, NeckLeft, NeckRight };
enum class NeckPose : std::size_t { Neutral, Up, Down, LeanLeft, LeanRight, Count };
enum class Authority { Operator, IntentEngine };
enum class State { Disarmed, Armed, StopLatched };
constexpr std::size_t index(Actuator a) { return static_cast<std::size_t>(a); }
constexpr std::size_t neckPoseCount = static_cast<std::size_t>(NeckPose::Count);

// Zero-initialised limits are INVALID by design. Never assume a servo's range.
struct ServoCalibration {
    std::uint8_t channel = 0;
    std::uint16_t minUs = 0;
    std::uint16_t neutralUs = 0;
    std::uint16_t maxUs = 0;
    bool inverted = false;
    bool verified = false;
};

// A named endpoint is one simultaneous triple, not three independent axes.
// These are endpoint validation fixtures only; they do not assert that any
// physical path between endpoints is valid.
struct NeckEndpoint {
    std::array<std::uint16_t, 3> pulseUs{};
    bool verified = false;
};
struct Calibration {
    std::array<ServoCalibration, actuatorCount> servos{};
    std::array<NeckEndpoint, neckPoseCount> neck{};
};
struct Pose {
    double eyeX = 0;     // -1..1
    double eyeY = 0;     // -1..1
    double jaw = 0;      // 0..1, closed to open
    double yaw = 0;      // -1..1
    NeckPose neck = NeckPose::Neutral;
};
// A complete immutable plan; unused channels carry no planned pulse.
// Never connect this simulation frame directly to a hardware driver.
struct Frame {
    std::array<std::optional<std::uint16_t>, pwmChannelCount> pulseUs{};
};

inline bool validServo(const ServoCalibration& c) {
    return c.verified && c.channel < pwmChannelCount &&
           c.minUs >= protocolMinUs && c.maxUs <= protocolMaxUs &&
           c.minUs < c.maxUs && c.minUs <= c.neutralUs && c.neutralUs <= c.maxUs;
}
inline bool validCalibration(const Calibration& c) {
    std::array<bool, pwmChannelCount> used{};
    for (const auto& servo : c.servos) {
        if (!validServo(servo) || used[servo.channel]) return false;
        used[servo.channel] = true;
    }
    // Make sure open has usable travel in the calibrated direction.
    const auto& jaw = c.servos[index(Actuator::Jaw)];
    if (jaw.inverted ? jaw.neutralUs <= jaw.minUs : jaw.neutralUs >= jaw.maxUs) return false;
    for (std::size_t p = 0; p < neckPoseCount; ++p) {
        if (!c.neck[p].verified) return false;
        for (std::size_t n = 0; n < 3; ++n) {
            const auto& servo = c.servos[index(Actuator::NeckFront) + n];
            const auto value = c.neck[p].pulseUs[n];
            if (value < servo.minUs || value > servo.maxUs) return false;
            if (p == static_cast<std::size_t>(NeckPose::Neutral) && value != servo.neutralUs) return false;
        }
    }
    return true;
}
inline bool inRange(double value, double lo, double hi) {
    return std::isfinite(value) && value >= lo && value <= hi;
}
inline bool validPose(const Pose& pose) {
    return inRange(pose.eyeX, -1, 1) && inRange(pose.eyeY, -1, 1) &&
           inRange(pose.jaw, 0, 1) && inRange(pose.yaw, -1, 1) &&
           static_cast<std::size_t>(pose.neck) < neckPoseCount;
}
inline std::uint16_t mapAxis(const ServoCalibration& c, double value) {
    const double v = c.inverted ? -value : value;
    const double span = v >= 0 ? c.maxUs - c.neutralUs : c.neutralUs - c.minUs;
    return static_cast<std::uint16_t>(std::lround(c.neutralUs + v * span));
}

class MotionGate {
public:
    // Copying the profile prevents external calibration edits while armed.
    bool configure(const Calibration& calibration, Authority authority) {
        if (authority != Authority::Operator || state_ != State::Disarmed) return false;
        calibration_ = calibration;
        calibrated_ = validCalibration(calibration_);
        return calibrated_;
    }
    bool arm(Authority authority, std::uint64_t nowMs) {
        if (authority != Authority::Operator || state_ != State::Disarmed || !calibrated_ || stopInput_) return false;
        state_ = State::Armed;
        lastCommandMs_ = nowMs;
        return true;
    }
    void disarm() {
        if (state_ != State::StopLatched) state_ = State::Disarmed;
    }
    void setStopInput(bool asserted) {
        stopInput_ = asserted;
        if (asserted) state_ = State::StopLatched;
    }
    bool clearStop(Authority authority) {
        if (authority != Authority::Operator || stopInput_ || state_ != State::StopLatched) return false;
        state_ = State::Disarmed; // Never re-arm on clear.
        return true;
    }
    void tick(std::uint64_t nowMs) {
        if (state_ == State::Armed &&
            (nowMs < lastCommandMs_ || nowMs - lastCommandMs_ >= commandTimeoutMs)) disarm();
    }
    State state() const { return state_; }
    bool hasValidCalibration() const { return calibrated_; }

    // Receives a validated semantic pose from the local operator or intent
    // translator, NOT raw external PWM or unrestricted AI output. A pending
    // firmware transport must enforce source authentication and ownership.
    std::optional<Frame> plan(const Pose& pose, Authority authority, std::uint64_t nowMs) {
        tick(nowMs);
        if (state_ != State::Armed || !calibrated_ || !validPose(pose) ||
            (authority != Authority::Operator && authority != Authority::IntentEngine)) return std::nullopt;
        Frame frame{};
        const std::array<double, 4> axes{pose.eyeX, pose.eyeY, pose.jaw, pose.yaw};
        for (std::size_t n = 0; n < axes.size(); ++n) {
            const auto& c = calibration_.servos[n];
            frame.pulseUs[c.channel] = mapAxis(c, axes[n]);
        }
        const auto& endpoint = calibration_.neck[static_cast<std::size_t>(pose.neck)];
        for (std::size_t n = 0; n < endpoint.pulseUs.size(); ++n) {
            frame.pulseUs[calibration_.servos[index(Actuator::NeckFront) + n].channel] = endpoint.pulseUs[n];
        }
        lastCommandMs_ = nowMs; // Invalid commands cannot extend ownership.
        return frame;
    }
private:
    Calibration calibration_{};
    State state_ = State::Disarmed;
    bool calibrated_ = false;
    bool stopInput_ = false;
    std::uint64_t lastCommandMs_ = 0;
};
} // namespace axl::sim
