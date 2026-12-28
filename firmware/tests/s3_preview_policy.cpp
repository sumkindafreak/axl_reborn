#include "../AXL_S3_Sensory_V02/src/PreviewPolicy.hpp"
#include <cassert>
#include <iostream>
int main(){
  axl::PreviewPolicy p;
  assert(!p.active(0));assert(!p.allowFrame(0));assert(!p.expired(0));
  p.start(10); assert(p.active(10));assert(p.allowFrame(10));assert(!p.allowFrame(1009));assert(p.allowFrame(1010));
  assert(p.active(300009));assert(p.allowFrame(300009));assert(p.expired(300010));assert(!p.allowFrame(300010));
  p.stop();assert(!p.expired(300011));assert(!p.allowFrame(300011));
  p.start(0xffffff00u);assert(p.allowFrame(0xffffff00u));assert(!p.allowFrame(743u));assert(p.allowFrame(744u));
  assert(p.active(uint32_t(0xffffff00u+299999u)));assert(p.expired(uint32_t(0xffffff00u+300000u)));
  p.stop();p.start(0);assert(p.allowFrame(0));assert(!p.allowFrame(999));assert(p.allowFrame(1000));
  std::cout<<"Preview consent, 1 Hz rate and five-minute expiry policy passed.\n";
}
