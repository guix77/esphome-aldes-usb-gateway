// SPDX-License-Identifier: MIT
#include "inspirair_protocol.h"
#include <cassert>
#include <vector>
using namespace esphome::aldes_usb::inspirair;
static std::vector<Response> responses;
static void decoded(void *, const Response &r, uint32_t) { responses.push_back(r); }
int main() {
  const Request first{{2,3,4,0x20,0,1,0x84,0xC3}}, board{{2,3,0,8,0,2,0x45,0xFA}};
  assert(request(2,0) == first && request(2,2) == board);
  for (size_t i=0;i<REGISTERS.size();i++) {
    auto r=request(17,i); assert(allowed_request(r.data(),r.size(),17));
    assert(!allowed_request(r.data(),r.size(),2));
    for (size_t j=0;j<r.size();j++) { auto bad=r; bad[j]^=1; assert(!allowed_request(bad.data(),bad.size(),17)); }
  }
  assert(!allowed_request(nullptr,8,2)); assert(!allowed_request(first.data(),7,2));
  assert(request(0,0)==Request{} && request(248,0)==Request{} && request(2,8)==Request{});
  const uint8_t response[]={2,3,2,0,1,0x3D,0x84}, exception[]={2,0x83,2,0x30,0xF1};
  for(size_t split=0;split<=sizeof(response);split++) {
    Parser p;p.configure(2,decoded,nullptr);responses.clear();
    p.feed(response,split,10);p.feed(response+split,sizeof(response)-split,11);
    assert(responses.size()==1 && responses[0].words==1 && responses[0].data[0]==1);
  }
  Parser p;p.configure(2,decoded,nullptr);responses.clear();
  std::vector<uint8_t> both(response,response+7);both.insert(both.end(),exception,exception+5);
  p.feed(both.data(),both.size(),20);assert(responses.size()==2 && responses.back().exception==2);
  for(size_t i=0;i<7;i++) {
    auto bad=std::vector<uint8_t>(response,response+7);bad[i]^=1; p.reset();responses.clear();
    p.feed(bad.data(),bad.size(),30);assert(responses.empty());
  }
  // Oversized/odd byte counts and arbitrary noise cannot overrun or publish.
  const uint8_t junk[]={2,3,255,2,3,1,2,4,2,0,1};
  p.reset();responses.clear();for(int i=0;i<100;i++)p.feed(junk,sizeof(junk),40);
  assert(responses.empty());p.reset();
  p.feed(response,3,50);p.feed(response+3,4,3050);assert(responses.empty() && p.truncated);
  p.reset();p.feed(response,7,3051);assert(responses.size()==1);
  // Raw FFFF is valid data; identity words stay in wire order.
  uint8_t words[]={2,3,4,0xFF,0xFF,0x12,0x34,0,0};
  auto crc=crc16(words,7);words[7]=crc;words[8]=crc>>8;
  p.feed(words,9,3060);assert(responses.back().data[0]==0xFFFF && responses.back().data[1]==0x1234);
}
