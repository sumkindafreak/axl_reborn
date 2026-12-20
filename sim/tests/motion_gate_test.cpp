#include "axl/motion_gate.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace axl::sim;
static int checks = 0;
static void expect(bool result, const char* message) {
    ++checks;
    if (!result) { std::cerr << "FAIL: " << message << '\n'; std::exit(EXIT_FAILURE); }
}
// Deliberately synthetic numbers for software tests ONLY. Not AXL calibration.
static Calibration fixture() {
    Calibration c{};
    for (std::size_t i = 0; i < actuatorCount; ++i)
        c.servos[i] = {static_cast<std::uint8_t>(i), 1100, 1500, 1900, false, true};
    c.servos[index(Actuator::Jaw)] = {2, 1350, 1600, 1600, true, true};
    c.neck = {{{{1500,1500,1500},true},{{1550,1475,1475},true},
               {{1450,1525,1525},true},{{1500,1460,1540},true},{{1500,1540,1460},true}}};
    return c;
}
int main() {
    MotionGate gate;
    const auto synthetic = fixture();
    expect(gate.state() == State::Disarmed, "boot disarmed");
    expect(!gate.arm(Authority::Operator, 0), "no calibration means no arm");
    expect(!gate.plan({}, Authority::Operator, 0), "no frame while disarmed");
    expect(!gate.configure({}, Authority::Operator), "zero calibration rejected");
    expect(!gate.configure(synthetic, Authority::IntentEngine), "AI cannot calibrate");
    auto c = synthetic;
    c.servos[1].channel = c.servos[0].channel;
    expect(!gate.configure(c, Authority::Operator), "duplicate channel rejected");
    c = synthetic; c.servos[0].channel = 16;
    expect(!gate.configure(c, Authority::Operator), "invalid channel rejected");
    c = synthetic; c.servos[0].verified = false;
    expect(!gate.configure(c, Authority::Operator), "unverified servo rejected");
    c = synthetic; c.servos[0].minUs = 400;
    expect(!gate.configure(c, Authority::Operator), "protocol minimum rejected");
    c = synthetic; c.servos[0].maxUs = 1500; c.servos[0].minUs = 1500;
    expect(!gate.configure(c, Authority::Operator), "collapsed range rejected");
    c = synthetic; c.servos[2].inverted = false;
    expect(!gate.configure(c, Authority::Operator), "jaw must have travel in open direction");
    c = synthetic; c.neck[1].verified = false;
    expect(!gate.configure(c, Authority::Operator), "unverified neck group rejected");
    c = synthetic; c.neck[2].pulseUs[1] = 1901;
    expect(!gate.configure(c, Authority::Operator), "neck endpoint outside per-actuator range rejected");
    c = synthetic; c.neck[0].pulseUs[0] = 1501;
    expect(!gate.configure(c, Authority::Operator), "neck neutral must match actuator neutrals");
    expect(gate.configure(synthetic, Authority::Operator), "valid synthetic calibration accepted");
    expect(!gate.arm(Authority::IntentEngine, 100), "AI cannot arm");
    expect(gate.arm(Authority::Operator, 100), "operator may arm simulated gate");
    expect(!gate.configure(synthetic, Authority::Operator), "no calibration updates while armed");
    expect(!gate.arm(Authority::Operator, 200), "no re-arm while already armed");
    Pose p{1, -1, 1, 0.5, NeckPose::LeanLeft};
    auto f = gate.plan(p, Authority::IntentEngine, 110);
    expect(f.has_value(), "semantic plan accepted");
    expect(f->pulseUs[0] == 1900 && f->pulseUs[1] == 1100, "signed eye axis mapping");
    expect(f->pulseUs[2] == 1350 && f->pulseUs[3] == 1700, "one-way inverted jaw and yaw mapping");
    expect(f->pulseUs[4] == 1500 && f->pulseUs[5] == 1460 && f->pulseUs[6] == 1540, "coherent neck triple");
    for (std::size_t i = 7; i < pwmChannelCount; ++i) expect(!f->pulseUs[i], "unused channel has no pulse");
    p.jaw = -0.1; expect(!gate.plan(p, Authority::Operator, 120), "negative jaw rejected");
    p.jaw = 0; p.eyeX = std::numeric_limits<double>::quiet_NaN();
    expect(!gate.plan(p, Authority::Operator, 125), "NaN rejected");
    p.eyeX = std::numeric_limits<double>::infinity();
    expect(!gate.plan(p, Authority::Operator, 130), "infinite input rejected");
    p.eyeX = 1.01; expect(!gate.plan(p, Authority::Operator, 135), "out-of-range input rejected");
    p.eyeX = 0; p.neck = static_cast<NeckPose>(999);
    expect(!gate.plan(p, Authority::Operator, 140), "invalid named endpoint rejected");
    expect(!gate.plan({}, static_cast<Authority>(999), 145), "unknown authority rejected");
    gate.tick(609); expect(gate.state() == State::Armed, "valid frame retains simulated arm until timeout");
    gate.tick(610); expect(gate.state() == State::Disarmed, "invalid frames do not refresh deadline");
    expect(!gate.plan({}, Authority::Operator, 611), "timeout requires explicit rearm");
    expect(gate.arm(Authority::Operator, 700), "operator rearm");
    expect(!gate.plan({}, Authority::Operator, 699), "clock rollback disarms");
    expect(gate.state() == State::Disarmed, "clock rollback state");
    expect(gate.arm(Authority::Operator, 800), "rearm before stop simulation");
    gate.setStopInput(true);
    expect(gate.state() == State::StopLatched, "stop latched");
    expect(!gate.plan({}, Authority::Operator, 801), "stop blocks every frame");
    expect(!gate.clearStop(Authority::Operator), "cannot clear asserted physical input");
    gate.setStopInput(false); gate.disarm();
    expect(gate.state() == State::StopLatched, "release and disarm cannot clear latch");
    expect(!gate.clearStop(Authority::IntentEngine), "AI cannot clear stop");
    expect(gate.clearStop(Authority::Operator), "local operator clears released stop");
    expect(gate.state() == State::Disarmed && !gate.plan({}, Authority::Operator, 805), "clear never rearms");
    c = synthetic; c.servos[0].channel = 15; c.servos[0].inverted = true;
    expect(gate.configure(c, Authority::Operator), "remapped channel configured");
    expect(gate.arm(Authority::Operator, 900), "arm verified remap");
    for (int x = -10; x <= 10; ++x) {
        for (int jaw = 0; jaw <= 10; ++jaw) {
            Pose grid{static_cast<double>(x)/10, -static_cast<double>(x)/10, static_cast<double>(jaw)/10, 0, NeckPose::Neutral};
            f = gate.plan(grid, Authority::Operator, 901);
            expect(f.has_value() && !f->pulseUs[0] && f->pulseUs[15].has_value(), "remap and frame accepted");
            for (const auto& servo : c.servos) {
                auto pulse = f->pulseUs[servo.channel];
                expect(pulse && *pulse >= servo.minUs && *pulse <= servo.maxUs, "all sweep outputs within synthetic endpoints");
            }
        }
    }
    MotionGate rebooted;
    expect(rebooted.state() == State::Disarmed && !rebooted.plan({}, Authority::Operator, 901), "new runtime never resumes motion");
    std::cout << "PASS: " << checks << " host-only checks (synthetic data, no physical servo I/O)\n";
}
