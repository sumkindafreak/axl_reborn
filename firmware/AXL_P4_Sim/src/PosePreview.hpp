#pragma once

#include <stdint.h>
#include <string.h>

// Simulation boundary. Values are model coordinates, not angles, pulses or
// electrical limits. There is intentionally no output, bus or arming API.
namespace axl { namespace preview {
enum Axis : uint8_t { EyeX = 1, EyeY = 2, Jaw = 4, Yaw = 8, Pitch = 16, Roll = 32 };
constexpr uint8_t allAxes = 63;
constexpr uint32_t intentTtlMs = 500;
enum class Gesture : uint8_t { Idle, Nod, Shake, Curious, Thinking, Listening, Speaking };
enum class Result : uint8_t { Accepted, Unsupported, Invalid };
struct Pose {
  int16_t eyeX = 0, eyeY = 0, jaw = 0, yaw = 0, pitch = 0, roll = 0;
};
struct Sample {
  Pose pose{};
  uint8_t suppressed = 0;
  bool active = false;
};
struct JawRange {
  // A logical preview interval, closed to open, not physical calibration.
  int16_t closed = 0, open = 1000;
  bool valid() const { return closed >= 0 && open <= 1000 && closed < open; }
  int16_t map(int16_t level) const {
    return static_cast<int16_t>(closed + (int32_t(open - closed) * level + 500) / 1000);
  }
};
inline bool parse(const char* text, Gesture& gesture) {
  if (!text) return false;
  const char* const names[] = {"IDLE", "NOD", "SHAKE", "CURIOUS", "THINKING", "LISTENING", "SPEAKING"};
  for (uint8_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
    if (strcmp(text, names[i]) == 0) { gesture = static_cast<Gesture>(i); return true; }
  }
  return false;
}

class Simulator {
public:
  explicit Simulator(uint8_t capabilities = allAxes)
      : capabilities_(capabilities & allAxes) {}

  bool configureJaw(JawRange range) {
    if (running_ || !range.valid()) return false;
    jawRange_ = range;
    return true;
  }

  Result request(Gesture gesture, int16_t level, uint32_t now) {
    const uint8_t needed = axes(gesture);
    if (level < 0 || level > 1000 || static_cast<uint8_t>(gesture) > static_cast<uint8_t>(Gesture::Speaking))
      return Result::Invalid;
    if (gesture == Gesture::Idle) { reset(); return Result::Accepted; }
    if (!(needed & capabilities_)) return Result::Unsupported;
    // Fresh speech levels renew the preview. Other gestures are one-shot.
    gesture_ = gesture;
    started_ = now;
    level_ = level;
    running_ = true;
    return Result::Accepted;
  }

  void reset() { running_ = false; }
  Sample read(uint32_t now) {
    if (!running_) return neutral();
    const uint32_t elapsed = now - started_; // millis() rollover-safe
    auto duration = gesture_ == Gesture::Speaking ? intentTtlMs : 400U;
    if (elapsed >= duration) { reset(); return neutral(); }
    Pose p{};
    const auto e = static_cast<int32_t>(elapsed);
    const int32_t triangle = e <= 200 ? e * 5 : (400 - e) * 5;
    switch (gesture_) {
      case Gesture::Idle: break;
      case Gesture::Nod: p.pitch = scale(-480, triangle); break;
      case Gesture::Shake: p.yaw = scale(e < 200 ? 420 : -420, (e % 200 < 100 ? e % 200 : 200 - e % 200) * 10); break;
      case Gesture::Curious: p.roll = scale(260, triangle); p.eyeY = scale(140, triangle); break;
      case Gesture::Thinking: p.eyeY = scale(300, triangle); p.eyeX = scale(-180, triangle); break;
      case Gesture::Listening: p.roll = scale(-120, triangle); break;
      case Gesture::Speaking: p.jaw = level_; break;
    }
    const uint8_t missing = axes(gesture_) & static_cast<uint8_t>(~capabilities_);
    if ((capabilities_ & EyeX) == 0) p.eyeX = 0;
    if ((capabilities_ & EyeY) == 0) p.eyeY = 0;
    if ((capabilities_ & Yaw) == 0) p.yaw = 0;
    if ((capabilities_ & Pitch) == 0) p.pitch = 0;
    if ((capabilities_ & Roll) == 0) p.roll = 0;
    p.jaw = (capabilities_ & Jaw) ? jawRange_.map(p.jaw) : 0;
    return {p, missing, true};
  }

private:
  static uint8_t axes(Gesture g) {
    switch (g) {
      case Gesture::Idle: return 0;
      case Gesture::Nod: return Pitch;
      case Gesture::Shake: return Yaw;
      case Gesture::Curious: return Roll | EyeY;
      case Gesture::Thinking: return EyeX | EyeY;
      case Gesture::Listening: return Roll;
      case Gesture::Speaking: return Jaw;
    }
    return 0;
  }
  Sample neutral() const {
    Sample s{};
    s.pose.jaw = (capabilities_ & Jaw) ? jawRange_.closed : 0;
    return s;
  }
  int16_t scale(int32_t max, int32_t envelope) const {
    return static_cast<int16_t>((max * envelope * level_) / 1000000);
  }
  uint8_t capabilities_;
  JawRange jawRange_{};
  uint32_t started_ = 0;
  int16_t level_ = 0;
  Gesture gesture_ = Gesture::Idle;
  bool running_ = false;
};
}} // namespace axl::preview
