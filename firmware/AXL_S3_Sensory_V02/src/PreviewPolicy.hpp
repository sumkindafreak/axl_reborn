#pragma once
#include <cstdint>
namespace axl {
class PreviewPolicy {
public:
  static constexpr uint32_t SessionMs=300000, FrameIntervalMs=1000;
  void start(uint32_t now) { enabled_=true; started_=now; seen_=false; }
  void stop() { enabled_=false; seen_=false; }
  bool active(uint32_t now) const { return enabled_ && uint32_t(now-started_)<SessionMs; }
  bool expired(uint32_t now) const { return enabled_ && !active(now); }
  bool allowFrame(uint32_t now) {
    if(!active(now) || (seen_ && uint32_t(now-last_)<FrameIntervalMs)) return false;
    seen_=true; last_=now; return true;
  }
private:
  bool enabled_=false, seen_=false;
  uint32_t started_=0,last_=0;
};
}
