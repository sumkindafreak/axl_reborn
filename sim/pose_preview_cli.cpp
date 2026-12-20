#include "PosePreview.hpp"
#include <charconv>
#include <cstring>
#include <iostream>

using namespace axl::preview;
static bool number(const char* s, int& n) {
  const auto end = s + std::strlen(s);
  const auto parsed = std::from_chars(s, end, n);
  return parsed.ec == std::errc{} && parsed.ptr == end;
}
int main(int argc, char** argv) {
  if (argc < 2 || argc == 5 || argc > 6) {
    std::cerr << "Usage: preview-axl.sh GESTURE [intensity 0..1000] [capabilities 0..63 [jaw-closed jaw-open]]\n";
    return 2;
  }
  Gesture g{};
  int level = 700, mask = allAxes, closed = 0, open = 1000;
  if (!parse(argv[1], g) || (argc >= 3 && !number(argv[2], level)) ||
      (argc >= 4 && !number(argv[3], mask)) ||
      (argc == 6 && (!number(argv[4], closed) || !number(argv[5], open))) ||
      closed < 0 || open > 1000 || closed >= open || level < 0 || level > 1000 || mask < 0 || mask > allAxes) {
    std::cerr << "ERR invalid gesture or range\n";
    return 2;
  }
  Simulator sim(static_cast<uint8_t>(mask));
  if (!sim.configureJaw({static_cast<int16_t>(closed), static_cast<int16_t>(open)})) {
    std::cerr << "ERR invalid simulated jaw calibration\n";
    return 2;
  }
  if (sim.request(g, static_cast<int16_t>(level), 0) != Result::Accepted) {
    std::cerr << "ERR gesture unavailable in this simulated profile\n";
    return 3;
  }
  std::cout << "mode,ms,active,eye_x,eye_y,jaw,yaw,pitch,roll,suppressed_mask\n";
  for (uint32_t t = 0; t <= 500; t += 50) {
    auto s = sim.read(t);
    auto p = s.pose;
    std::cout << "SIM_ONLY," << t << ',' << s.active << ',' << p.eyeX << ',' << p.eyeY << ',' << p.jaw
              << ',' << p.yaw << ',' << p.pitch << ',' << p.roll << ',' << unsigned(s.suppressed) << '\n';
  }
}
