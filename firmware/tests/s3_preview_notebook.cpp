#include "../AXL_S3_Sensory_V02/src/Notebook.hpp"
#include <cassert>
#include <iostream>
int main() {
  using namespace axl;
  std::string key,value;
  assert(validKey("head-neck_2"));
  assert(validKey(std::string(MaxKey,'a')));
  for (auto s : {"", "../test", "a/b", "UPPER", "a b", "a.txt"}) assert(!validKey(s));
  assert(!validKey(std::string(MaxKey+1,'a')));
  assert(validValue("Toby"));
  assert(validValue(std::string(MaxValue,'x')));
  assert(!validValue(""));
  assert(!validValue("a\nb"));
  assert(!validValue(std::string(MaxValue+1,'x')));
  assert(path("owner")=="/AXL_S3_TEST/m_owner.txt");
  assert(path("../escape").empty());
  assert(parseRemember("owner=Toby",key,value) && key=="owner" && value=="Toby");
  assert(parseRemember("equals=a=b",key,value) && value=="a=b");
  assert(!parseRemember("owner=",key,value) && key.empty() && value.empty());
  assert(!parseRemember("owner",key,value));
  for(const std::string& s: {std::string("Toby"), std::string("AXL=robot"),std::string(MaxValue,'x')}) {
    auto record=encode(s); assert(!record.empty()); assert(decode(record,value) && value==s);
    for (size_t i=0;i<record.size();++i) {
      auto corrupted=record; corrupted[i]^=1; assert(!decode(corrupted,value));
      assert(value.empty());
    }
    for (size_t i=0;i<record.size();++i) assert(!decode(record.substr(0,i),value));
  }
  assert(encode("").empty()); assert(!decode("AXL1:00000000:x",value));
  std::cout<<"Notebook validation, round-trip, corruption and truncation tests passed.\n";
}
