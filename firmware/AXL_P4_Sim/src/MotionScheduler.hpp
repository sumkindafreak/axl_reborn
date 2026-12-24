#pragma once
#include "PosePreview.hpp"

// A model-only scheduler: no GPIO, I2C, PWM, network, calibration or hardware
// arming interface. All coordinates and times are simulation units/targets.
namespace axl { namespace motion_sim {
using preview::Gesture;
using preview::Result;

enum class State : uint8_t { Stopped, Running, Faulted };
enum class Fault : uint8_t { None, Deadline, Overflow, Journal };
enum class Input : uint8_t { StartPreview, StopPreview, ClearFault, Gesture, Speech, Silence };
enum class Accepted : uint8_t { Yes, Invalid, Stale, Unavailable, Unsupported };

constexpr uint32_t tickMs = 20;
constexpr uint32_t maxGapMs = 100;
constexpr uint32_t maxInputAgeMs = 100;

struct Event {
  Input input = Input::StopPreview;
  Gesture gesture = Gesture::Idle;
  int16_t level = 0;
  uint32_t posted = 0;
};

struct Frame {
  uint32_t sequence = 0;
  uint32_t time = 0;
  State state = State::Stopped;
  Fault fault = Fault::None;
  preview::Pose pose{};
  bool bodyActive = false;
  bool speechActive = false;
  uint8_t suppressed = 0;
};

// The only destination is an in-memory journal. A failed write never
// overwrites the last complete frame. Not an electrical driver or bus model.
class Journal {
public:
  bool record(const Frame& frame) {
    if (failNext_) { failNext_ = false; return false; }
    last_ = frame;
    ++count_;
    return true;
  }
  void failNext() { failNext_ = true; }
  Frame last() const { return last_; }
  uint32_t count() const { return count_; }
private:
  Frame last_{};
  uint32_t count_ = 0;
  bool failNext_ = false;
};

class Scheduler {
public:
  explicit Scheduler(uint8_t capabilities = preview::allAxes)
      : body_(capabilities & ~preview::Jaw), speech_(capabilities & preview::Jaw),
        capabilities_(capabilities & preview::allAxes) {}

  void trip(Fault cause) {
    if (cause == Fault::None) return;
    body_.reset(); speech_.reset();
    if (state_ != State::Faulted) fault_ = cause;
    state_ = State::Faulted;
  }

  Accepted accept(const Event& e, uint32_t now) {
    // Stop is local priority, even when old; it never clears a latched fault.
    if (e.input == Input::StopPreview) {
      body_.reset(); speech_.reset();
      if (state_ != State::Faulted) state_ = State::Stopped;
      return Accepted::Yes;
    }
    // A late scheduling gap faults before evaluating a new input.
    checkDeadline(now);
    if (now - e.posted > maxInputAgeMs) return Accepted::Stale;
    switch (e.input) {
      case Input::ClearFault:
        if (state_ != State::Faulted) return Accepted::Unavailable;
        state_ = State::Stopped; fault_ = Fault::None;
        body_.reset(); speech_.reset();
        return Accepted::Yes;
      case Input::StartPreview:
        if (state_ != State::Stopped) return Accepted::Unavailable;
        body_.reset(); speech_.reset();
        state_ = State::Running;
        lastTick_ = now;
        return Accepted::Yes;
      case Input::Gesture:
        if (state_ != State::Running) return Accepted::Unavailable;
        if (e.gesture == Gesture::Speaking) return Accepted::Invalid;
        return mapped(body_.request(e.gesture, e.level, e.posted));
      case Input::Speech:
        if (state_ != State::Running) return Accepted::Unavailable;
        return mapped(speech_.request(Gesture::Speaking, e.level, e.posted));
      case Input::Silence:
        if (state_ != State::Running) return Accepted::Unavailable;
        speech_.reset(); return Accepted::Yes;
      case Input::StopPreview: break;
    }
    return Accepted::Invalid;
  }

  Frame step(uint32_t now, Journal& journal) {
    checkDeadline(now);
    lastTick_ = now;
    Frame f = snapshot(now);
    if (!journal.record(f)) {
      trip(Fault::Journal);
      // The failed frame is not published; report the fault separately as an
      // inactive model snapshot, never claim the journal accepted it.
      return snapshot(now);
    }
    return f;
  }

  State state() const { return state_; }
  Fault fault() const { return fault_; }
  uint8_t capabilities() const { return capabilities_; }

private:
  void checkDeadline(uint32_t now) {
    if (state_ == State::Running && now - lastTick_ > maxGapMs) trip(Fault::Deadline);
  }
  static Accepted mapped(Result r) {
    switch (r) {
      case Result::Accepted: return Accepted::Yes;
      case Result::Unsupported: return Accepted::Unsupported;
      case Result::Invalid: return Accepted::Invalid;
    }
    return Accepted::Invalid;
  }
  Frame snapshot(uint32_t now) {
    Frame f{};
    f.time = now; f.sequence = ++sequence_; f.state = state_; f.fault = fault_;
    if (state_ == State::Running) {
      const auto b = body_.read(now);
      const auto s = speech_.read(now);
      f.pose = b.pose; f.pose.jaw = s.pose.jaw;
      f.bodyActive = b.active; f.speechActive = s.active;
      f.suppressed = b.suppressed | s.suppressed;
    }
    return f;
  }

  preview::Simulator body_, speech_;
  uint8_t capabilities_;
  State state_ = State::Stopped;
  Fault fault_ = Fault::None;
  uint32_t lastTick_ = 0, sequence_ = 0;
};
}} // namespace axl::motion_sim
