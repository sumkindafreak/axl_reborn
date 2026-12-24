#include "MotionScheduler.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace axl::motion_sim;
static unsigned checks = 0;
#define CHECK(...) do { ++checks; if (!(__VA_ARGS__)) { \
  std::cerr << "FAIL line " << __LINE__ << ": " << #__VA_ARGS__ << '\n'; \
  std::exit(1); } } while (false)

static Event cmd(Input type, uint32_t time, Gesture g = Gesture::Idle, int16_t level = 0) {
  return {type, g, level, time};
}
int main() {
  Scheduler s;
  Journal j;
  CHECK(s.step(0,j).state == State::Stopped);
  CHECK(s.accept(cmd(Input::Speech,0,Gesture::Idle,800),0) == Accepted::Unavailable);
  CHECK(s.accept(cmd(Input::StartPreview,0),0) == Accepted::Yes);
  CHECK(s.accept(cmd(Input::StartPreview,0),0) == Accepted::Unavailable);
  CHECK(s.accept(cmd(Input::Gesture,0,Gesture::Nod,1000),0) == Accepted::Yes);
  CHECK(s.accept(cmd(Input::Speech,0,Gesture::Idle,700),0) == Accepted::Yes);
  for (uint32_t t = 20; t <= 200; t += 20) {
    const auto f = s.step(t,j);
    CHECK(f.bodyActive && f.speechActive && f.pose.pitch < 0 && f.pose.jaw == 700);
    CHECK(j.last().sequence == f.sequence && j.last().pose.jaw == 700);
  }
  CHECK(s.accept(cmd(Input::Silence,200),200) == Accepted::Yes);
  auto f = s.step(220,j);
  CHECK(f.bodyActive && !f.speechActive && f.pose.jaw == 0 && f.pose.pitch < 0);
  CHECK(s.accept(cmd(Input::Speech,220,Gesture::Idle,600),220) == Accepted::Yes);
  CHECK(s.accept(cmd(Input::Gesture,220,Gesture::Speaking,750),220) == Accepted::Invalid);
  CHECK(s.accept(cmd(Input::Speech,220,Gesture::Idle,1001),220) == Accepted::Invalid);
  CHECK(s.accept(cmd(Input::Speech,119,Gesture::Idle,900),220) == Accepted::Stale);
  CHECK(s.accept(cmd(Input::Speech,221,Gesture::Idle,900),220) == Accepted::Stale);
  CHECK(s.step(240,j).pose.jaw == 600);
  for (uint32_t t=260; t <= 720; t += 20) f = s.step(t,j);
  CHECK(!f.bodyActive && !f.speechActive && f.pose.jaw == 0);
  CHECK(s.accept(cmd(Input::Gesture,621,Gesture::Curious,1000),720) == Accepted::Yes);
  f = s.step(720,j);
  CHECK(f.pose.roll > 0 && f.pose.eyeY > 0); // age starts at ingress, not drain
  CHECK(s.accept(cmd(Input::StopPreview,0),740) == Accepted::Yes); // stale stop valid
  CHECK(s.step(740,j).state == State::Stopped);
  CHECK(s.accept(cmd(Input::Gesture,740,Gesture::Nod,1000),740) == Accepted::Unavailable);
  CHECK(s.accept(cmd(Input::StartPreview,750),750) == Accepted::Yes);
  CHECK(s.step(850,j).state == State::Running); // exact deadline boundary
  CHECK(s.accept(cmd(Input::Speech,951,Gesture::Idle,700),951) == Accepted::Unavailable);
  CHECK(s.step(951,j).fault == Fault::Deadline);
  CHECK(s.accept(cmd(Input::StopPreview,951),951) == Accepted::Yes);
  CHECK(s.state() == State::Faulted);
  CHECK(s.accept(cmd(Input::StartPreview,960),960) == Accepted::Unavailable);
  CHECK(s.accept(cmd(Input::ClearFault,960),960) == Accepted::Yes);
  CHECK(s.step(960,j).state == State::Stopped);
  CHECK(s.accept(cmd(Input::StartPreview,960),960) == Accepted::Yes);
  CHECK(s.accept(cmd(Input::Gesture,960,Gesture::Shake,1000),960) == Accepted::Yes);
  f=s.step(980,j);
  const auto previous=j.last(); const auto count=j.count();
  j.failNext();
  f=s.step(1000,j);
  CHECK(f.state == State::Faulted && f.fault == Fault::Journal && !f.bodyActive && !f.speechActive);
  CHECK(j.count() == count && j.last().sequence == previous.sequence);
  CHECK(s.accept(cmd(Input::StartPreview,1000),1000) == Accepted::Unavailable);
  CHECK(s.step(1020,j).fault == Fault::Journal);
  CHECK(j.last().state == State::Faulted);
  s.trip(Fault::Overflow);
  CHECK(s.fault() == Fault::Journal); // first fault retained
  CHECK(s.accept(cmd(Input::ClearFault,1020),1020) == Accepted::Yes);
  CHECK(s.accept(cmd(Input::StartPreview,1020),1020) == Accepted::Yes);
  s.trip(Fault::Overflow);
  CHECK(s.step(1040,j).fault == Fault::Overflow);
  CHECK(s.accept(cmd(Input::ClearFault,1040),1040) == Accepted::Yes);
  CHECK(s.step(1040,j).state == State::Stopped);

  Scheduler eyes(axl::preview::EyeY); Journal eyeJournal;
  CHECK(eyes.capabilities() == axl::preview::EyeY);
  CHECK(eyes.accept(cmd(Input::StartPreview,0),0) == Accepted::Yes);
  CHECK(eyes.accept(cmd(Input::Gesture,0,Gesture::Nod,500),0) == Accepted::Unsupported);
  CHECK(eyes.accept(cmd(Input::Speech,0,Gesture::Idle,500),0) == Accepted::Unsupported);
  CHECK(eyes.accept(cmd(Input::Gesture,0,Gesture::Curious,1000),0) == Accepted::Yes);
  f=eyes.step(100,eyeJournal);
  CHECK(f.pose.eyeY > 0 && f.pose.roll == 0 && f.suppressed == axl::preview::Roll);
  CHECK(eyes.accept(cmd(Input::Gesture,100,static_cast<Gesture>(255),500),100) == Accepted::Invalid);
  CHECK(eyes.accept(cmd(static_cast<Input>(255),100),100) == Accepted::Invalid);

  Scheduler wrap; Journal w;
  constexpr uint32_t start = std::numeric_limits<uint32_t>::max() - 30;
  CHECK(wrap.accept(cmd(Input::StartPreview,start),start) == Accepted::Yes);
  CHECK(wrap.accept(cmd(Input::Speech,start,Gesture::Idle,444),start) == Accepted::Yes);
  for (uint32_t i=20;i<=500;i+=20) {
    f=wrap.step(start+i,w);
    CHECK(f.state == State::Running && f.pose.jaw == (i<500?444:0));
  }
  CHECK(wrap.step(start+601,w).fault == Fault::Deadline);
  // Independent interleavings: speech never overwrites body, and vice versa.
  for (uint8_t variant=1; variant<=5; ++variant) {
    Scheduler m; Journal recorder;
    CHECK(m.accept(cmd(Input::StartPreview,0),0) == Accepted::Yes);
    CHECK(m.accept(cmd(Input::Gesture,0,static_cast<Gesture>(variant),900),0) == Accepted::Yes);
    for(uint32_t t=0;t<400;t+=20) {
      CHECK(m.accept(cmd(Input::Speech,t,Gesture::Idle,static_cast<int16_t>(t*2)),t)==Accepted::Yes);
      f=m.step(t,recorder);
      CHECK(f.bodyActive && f.speechActive && f.pose.jaw == static_cast<int16_t>(t*2));
      CHECK(f.pose.eyeX>=-1000 && f.pose.eyeX<=1000 && f.pose.eyeY>=-1000 && f.pose.eyeY<=1000 &&
            f.pose.yaw>=-1000 && f.pose.yaw<=1000 && f.pose.pitch>=-1000 && f.pose.pitch<=1000 &&
            f.pose.roll>=-1000 && f.pose.roll<=1000);
    }
  }
  std::cout << "PASS: " << checks << " P4 scheduler model checks\n";
}
