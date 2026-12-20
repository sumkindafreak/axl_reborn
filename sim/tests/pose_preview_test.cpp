#include "PosePreview.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace axl::preview;
static unsigned checks = 0;
#define CHECK(...) do { ++checks; if (!(__VA_ARGS__)) { \
  std::cerr << "FAIL line " << __LINE__ << ": " << #__VA_ARGS__ << '\n'; \
  std::exit(1); } } while (false)

int main() {
  Simulator sim;
  CHECK(!sim.read(0).active);
  Gesture name{};
  CHECK(parse("NOD", name) && name == Gesture::Nod);
  CHECK(parse("SPEAKING", name) && name == Gesture::Speaking);
  for (const auto* unsupported : {"BLINK", "WINK", "BROW_FLASH", "ARM", "PWM", "", "NOD extra"})
    CHECK(!parse(unsupported, name));
  CHECK(!parse(nullptr, name));
  CHECK(!sim.configureJaw({800, 100}));
  CHECK(!sim.configureJaw({-1, 900}));
  CHECK(!sim.configureJaw({0, 1001}));
  CHECK(!sim.configureJaw({900, 900}));
  CHECK(sim.configureJaw({100, 900}));
  CHECK(sim.read(0).pose.jaw == 100);
  CHECK(sim.request(Gesture::Speaking, 0, 1000) == Result::Accepted);
  CHECK(sim.read(1000).pose.jaw == 100);
  CHECK(!sim.configureJaw({0, 1000}));
  CHECK(sim.request(Gesture::Speaking, 1000, 1100) == Result::Accepted);
  CHECK(sim.read(1100).pose.jaw == 900);
  CHECK(sim.request(Gesture::Speaking, 500, 1200) == Result::Accepted);
  CHECK(sim.read(1699).pose.jaw == 500);
  CHECK(sim.request(Gesture::Speaking, 1001, 1699) == Result::Invalid);
  CHECK(!sim.read(1700).active && sim.read(1700).pose.jaw == 100);
  CHECK(sim.request(Gesture::Speaking, -1, 1800) == Result::Invalid);
  CHECK(sim.request(static_cast<Gesture>(255), 0, 1800) == Result::Invalid);
  CHECK(sim.request(Gesture::Speaking, 500, 2000) == Result::Accepted);
  sim.reset();
  CHECK(!sim.read(2000).active && sim.read(2000).pose.jaw == 100);
  CHECK(sim.request(Gesture::Nod, 1000, 3000) == Result::Accepted);
  CHECK(sim.read(3200).pose.pitch == -480);
  CHECK(!sim.read(3400).active);
  CHECK(sim.request(Gesture::Shake, 1000, 4000) == Result::Accepted);
  CHECK(sim.read(4100).pose.yaw == 420);
  CHECK(sim.read(4200).pose.yaw == 0);
  CHECK(sim.read(4300).pose.yaw == -420);
  CHECK(sim.request(Gesture::Idle, 1000, 4310) == Result::Accepted);
  CHECK(!sim.read(4310).active);
  Simulator eyesOnly(EyeY);
  CHECK(eyesOnly.request(Gesture::Nod, 1000, 10) == Result::Unsupported);
  CHECK(!eyesOnly.read(10).active);
  CHECK(eyesOnly.request(Gesture::Curious, 1000, 20) == Result::Accepted);
  CHECK(eyesOnly.read(220).suppressed == Roll && eyesOnly.read(220).pose.eyeY == 140 &&
        eyesOnly.read(220).pose.roll == 0 && eyesOnly.read(220).pose.jaw == 0);
  Simulator none(0);
  CHECK(none.request(Gesture::Speaking, 900, 10) == Result::Unsupported);
  constexpr auto wrap = std::numeric_limits<uint32_t>::max() - 100;
  CHECK(sim.request(Gesture::Speaking, 500, wrap) == Result::Accepted);
  CHECK(sim.read(wrap + 499).active);
  CHECK(!sim.read(wrap + 500).active);
  CHECK(sim.request(Gesture::Nod, 700, 90) == Result::Accepted);
  CHECK(!sim.read(89).active);
  for (uint8_t g = 1; g <= 6; ++g) {
    for (int16_t level : {0, 1, 500, 1000}) {
      Simulator a, b;
      CHECK(a.request(static_cast<Gesture>(g), level, 0) == Result::Accepted);
      CHECK(b.request(static_cast<Gesture>(g), level, 0) == Result::Accepted);
      for (uint32_t t = 0; t <= 520; t += 13) {
        const auto x = a.read(t), y = b.read(t);
        const auto p = x.pose, q = y.pose;
        CHECK(x.active == y.active && x.suppressed == y.suppressed && p.eyeX == q.eyeX &&
              p.eyeY == q.eyeY && p.jaw == q.jaw && p.yaw == q.yaw && p.pitch == q.pitch && p.roll == q.roll);
        CHECK(p.eyeX >= -1000 && p.eyeX <= 1000 && p.eyeY >= -1000 && p.eyeY <= 1000 &&
              p.jaw >= 0 && p.jaw <= 1000 && p.yaw >= -1000 && p.yaw <= 1000 &&
              p.pitch >= -1000 && p.pitch <= 1000 && p.roll >= -1000 && p.roll <= 1000);
      }
    }
  }
  std::cout << "PASS: " << checks << " AXL pose preview checks (no physical outputs)\n";
}
