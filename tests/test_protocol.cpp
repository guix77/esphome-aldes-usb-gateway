// SPDX-License-Identifier: Apache-2.0
#include "protocol.h"
#include "../research/captures/usb/native-cdc-framer-timeout-air-2026-12-14.h"
#include "secondary.h"
#include "schedule_format.h"
#include "fixtures/write_readbacks.h"
#include "fixtures/secondary_captures.h"
#include "fixtures/aquaair_ecs_captures.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>
using namespace esphome::aldes_usb::protocol;

static Frame make_frame(uint8_t opcode, size_t n, uint8_t signature = 0xFA) {
  Frame f{}; f.size = n; f.bytes[0] = signature; f.bytes[1] = 0xFD; f.bytes[2] = n;
  f.bytes[3] = 0xFF; f.bytes[4] = opcode; f.bytes[n - 2] = 0xFE;
  seal(f.bytes.data(), n); return f;
}
static Frame report(uint8_t air = 1, uint16_t k1 = 2200) {
  Frame f = make_frame(0x21, 90, 0xFF);
  for (size_t i = 0; i < 6; i++) {
    uint16_t value = i == 0 ? k1 : 2000 + i * 50;
    f.bytes[13 + 2 * i] = value & 255; f.bytes[14 + 2 * i] = value >> 8;
    value = 1981 + i * 21;
    f.bytes[53 + 2 * i] = value & 255; f.bytes[54 + 2 * i] = value >> 8;
  }
  f.bytes[81] = air; f.bytes[82] = 1; f.bytes[73] = 75; seal(f.bytes.data(), f.size); return f;
}
static void ready(Session &s, uint32_t start = 100) {
  s.set_options(true, true); s.set_connected(true);
  for (uint32_t i = 0; i < 3; i++) s.observe(report(), start + i * 20000);
  assert(s.ready(start + 40000));
}
static void collect(void *p, const Frame &f) { static_cast<std::vector<Frame> *>(p)->push_back(f); }
static void feed(Framer &parser, const Frame &f, uint32_t now = 100) {
  for (size_t i = 0; i < f.size; i += 64) parser.feed(f.bytes.data() + i, std::min(size_t(64), f.size - i), now++);
}

static void test_framing() {
  std::vector<Frame> frames; Framer p; p.set_callback(collect, &frames);
  auto f = report(); feed(p, f); assert(frames.size() == 1 && frames[0].size == 90);
  // A complete valid Hello at a packet boundary can replace an interrupted report.
  auto hello = make_frame(0x20, 41); frames.clear(); p.feed(f.bytes.data(),64,200);
  p.feed(hello.bytes.data(),41,201); assert(frames.size()==1 && frames.back().opcode()==0x20); frames.clear();
  // A damaged Hello must never be promoted.
  p.reset(); p.feed(f.bytes.data(),64,300); hello.bytes[40] ^= 1;
  p.feed(hello.bytes.data(),41,301); assert(frames.empty() && p.resynchronized_frames == 1);
  p.reset(); frames.clear(); feed(p,f); assert(frames.size()==1);
  // Interrupted 112-byte 22 followed by a 119-byte 23 spanning two packets.
  frames.clear(); p.reset(); auto prev=make_frame(0x22,112); auto next=make_frame(0x23,119);
  p.feed(prev.bytes.data(),64,400); p.feed(next.bytes.data(),64,401);
  assert(frames.empty()); p.feed(next.bytes.data()+64,55,402);
  assert(frames.size()==1 && frames[0].opcode()==0x23 && frames[0].size==119);
  // A complete valid original wins even if a valid nested frame begins at a packet boundary.
  frames.clear(); p.reset(); auto outer=make_frame(0x25,175); auto embedded=make_frame(0x20,41);
  std::copy(embedded.bytes.begin(),embedded.bytes.begin()+41,outer.bytes.begin()+64); seal(outer.bytes.data(),outer.size);
  feed(p,outer,500); assert(frames.size()==1 && frames[0].opcode()==0x25);
  frames.clear(); feed(p,f,700); assert(frames.size()==1);
  auto page = make_frame(0x25, 175);
  // Valid-looking nested header in a genuine energy payload must not become a report.
  const auto nested = make_frame(0x4A, 7);
  std::copy(nested.bytes.begin(), nested.bytes.begin() + 7, page.bytes.begin() + 25);
  seal(page.bytes.data(), page.size); feed(p, page);
  assert(frames.size() == 2 && frames.back().opcode() == 0x25);
  page.bytes[60] ^= 1; feed(p, page); assert(frames.size() == 2);
  assert(frames.back().opcode() == 0x25 && p.invalid > 0);
  frames.clear();
  p.feed(f.bytes.data(), 20, 1000); p.feed(f.bytes.data() + 20, 20, 1001);
  assert(frames.empty() && p.partial());
  feed(p, f, 1002); assert(frames.size() == 1);
  frames.clear(); p.feed(f.bytes.data(), 64, 2000); p.reset();
  p.feed(f.bytes.data() + 64, 26, 2001); assert(frames.empty());
  p.feed(f.bytes.data(), 64, 3000); p.feed(nullptr, 0, 3001);
  p.feed(f.bytes.data() + 64, 26, 3002); assert(frames.size() == 1); frames.clear();
  p.feed(f.bytes.data(), 64, 4000); p.expire(5501);
  p.feed(f.bytes.data() + 64, 26, 5502); assert(frames.empty());
  feed(p, make_frame(0x20, 41), 6000); assert(frames.size() == 1 && frames[0].opcode() == 0x20);
  frames.clear(); const uint8_t noise[] = {1, 0xFA, 0xFA, 0xFD, 1, 0xFF};
  p.feed(noise, sizeof(noise), 7000); feed(p, f, 7001); assert(frames.size() == 1);
  // Two complete frames in a single short packet.
  uint8_t pair[14]; std::copy(nested.bytes.begin(), nested.bytes.begin()+7, pair); std::memcpy(pair+7,pair,7);
  frames.clear(); p.feed(pair, 14, 8000); assert(frames.size() == 2);
  auto max = make_frame(0x29, 255); feed(p, max, 8100); assert(frames.back().size == 255);
  for (size_t cut = 0; cut <= f.size; cut++) {
    p.reset(); frames.clear(); p.feed(f.bytes.data(), cut, 9000);
    p.feed(f.bytes.data()+cut, f.size-cut, 9001);
    assert(frames.size()==1 && frames[0].size==90);
  }
  for (size_t chunk = 1; chunk <= 175; chunk++) {
    p.reset(); frames.clear();
    std::vector<uint8_t> stream(f.bytes.begin(),f.bytes.begin()+f.size);
    stream.insert(stream.end(),page.bytes.begin(),page.bytes.begin()+page.size);
    for (size_t i=0;i<stream.size();i+=chunk) p.feed(stream.data()+i,std::min(chunk,stream.size()-i),9002);
    assert(frames.size()==1); // the second frame has the intentionally corrupt checksum
  }
  std::mt19937 random(0xA1DE5);
  for (unsigned i = 0; i < 50000; i++) {
    uint8_t junk[64]; for (auto &b : junk) b = uint8_t(random());
    p.feed(junk, random() % 65, 10000 + i); if (i % 100 == 0) p.reset();
  }
  p.reset(); feed(p, f, 100000); assert(frames.back().opcode() == 0x21);
}
// The supplied 154-byte capture must be rescued at expiry, without a new report.
static void test_captured_native_timeout() {
  using namespace native_cdc_air_timeout;
  const size_t size = sizeof(stream), suffix_size = size - prefix_size;
  assert(size == 154 && suffix_size == 90 && stream[2] == 175);
  assert(valid_frame(stream + prefix_size, suffix_size));
  for (size_t cut = 0; cut <= size; cut++) {
    Framer p; std::vector<Frame> frames; p.set_callback(collect, &frames);
    p.feed(stream, cut, 100); p.feed(stream + cut, size - cut, 100);
    assert(frames.empty() && p.partial());
    p.expire(1600); assert(frames.empty()); // Exact timeout boundary, no premature rescue.
    p.expire(1601);
    assert(frames.size() == 1 && frames[0].size == suffix_size);
    assert(std::equal(stream + prefix_size, stream + size, frames[0].bytes.begin()));
    assert(p.valid == 1 && p.truncated == 1 && p.resynchronized_frames == 1 && p.invalid == 0 && !p.partial());
    p.expire(1602); assert(frames.size() == 1); // No duplicate callback.
  }
  for (size_t chunk = 1; chunk <= size; chunk++) {
    Framer p; std::vector<Frame> frames; p.set_callback(collect, &frames);
    for (size_t i = 0; i < size; i += chunk) p.feed(stream + i, std::min(chunk, size - i), 100);
    p.expire(1601); assert(frames.size() == 1 && p.resynchronized_frames == 1);
  }
  // The candidate offset is not a USB packet size: shorten the observed
  // interrupted prefix while retaining the complete captured P21 unchanged.
  for (size_t prefix = 5; prefix < prefix_size; prefix++) {
    Framer p; std::vector<Frame> frames; p.set_callback(collect, &frames);
    p.feed(stream, prefix, 100); p.feed(stream + prefix_size, suffix_size, 100);
    assert(frames.empty()); p.expire(1601);
    assert(frames.size() == 1 && p.resynchronized_frames == 1);
  }
  // A complete valid outer report is never scanned as an expired fragment.
  auto outer = make_frame(0x26, 175);
  std::copy(stream + prefix_size, stream + size, outer.bytes.begin() + 30);
  seal(outer.bytes.data(), outer.size);
  Framer intact; std::vector<Frame> intact_frames; intact.set_callback(collect, &intact_frames);
  intact.feed(outer.bytes.data(), outer.size, 100); intact.expire(1601);
  assert(intact_frames.size() == 1 && intact_frames[0].opcode() == 0x26 && intact.resynchronized_frames == 0);
  for (bool corrupt : {false, true}) {
    std::vector<uint8_t> damaged(stream, stream + size);
    if (corrupt) damaged.back() ^= 1; else damaged.pop_back();
    Framer p; std::vector<Frame> frames; p.set_callback(collect, &frames);
    p.feed(damaged.data(), damaged.size(), 100); p.expire(1601);
    assert(frames.empty() && p.truncated == 1 && p.resynchronized_frames == 0 && !p.partial());
  }
  // Expiry can be triggered by the next feed, including across clock rollover.
  Framer p; std::vector<Frame> frames; p.set_callback(collect, &frames);
  const uint32_t at = UINT32_MAX - 1000;
  p.feed(stream, size, at); const auto next = report();
  p.feed(next.bytes.data(), next.size, at + 1501);
  assert(frames.size() == 2 && frames[0].bytes[13] == 0 && frames[1].bytes[13] == next.bytes[13]);
  assert(p.resynchronized_frames == 1 && p.truncated == 1);

}
static void test_decoding() {
  Report21 r; auto f = report(); assert(decode21(f, r));
  for(uint16_t raw:{uint16_t(0),uint16_t(200),uint16_t(0x1234),uint16_t(0xFFFF)}) {
    f.bytes[75]=raw&255;f.bytes[76]=raw>>8;seal(f.bytes.data(),f.size);
    assert(decode21(f,r) && r.heating_setback==raw);
  }
  for(uint8_t raw:{uint8_t(0),uint8_t(9),uint8_t(10),uint8_t(11),uint8_t(128),uint8_t(255)}) {
    f.bytes[85]=0xA5;f.bytes[86]=raw;f.bytes[87]=0x5A;seal(f.bytes.data(),f.size);
    assert(decode21(f,r) && r.unknown_86==raw);
  }
  assert(r.setpoints[0] == 2200 && r.setpoints[5] == 2250 && r.candidates[0] == 1981 && r.ecs_level == 75);
  const unsigned offsets[] = {25,27,29,31,65,67,69,71};
  const uint16_t words[] = {0, 0xffff, 0x8000, 0x1234, 1, 0xff00, 0x00ff, 0xabcd};
  for (size_t i = 0; i < 8; ++i) { f.bytes[offsets[i]] = words[i] & 255; f.bytes[offsets[i]+1] = words[i] >> 8; }
  seal(f.bytes.data(), f.size); assert(decode21(f,r));
  for (size_t i = 0; i < 8; ++i) assert(r.unknown_words[i] == words[i]);
  f.bytes[13] = f.bytes[14] = 0; f.bytes[53] = f.bytes[54] = 0xFF;
  f.bytes[55] = f.bytes[56] = 0; f.bytes[57] = 0x9C; f.bytes[58] = 0xFF;
  seal(f.bytes.data(), f.size); assert(decode21(f,r));
  assert(r.setpoints[0] == 0 && !r.candidate_valid[0] && !r.candidate_valid[1]);
  assert(r.candidates[2] == -100 && r.candidate_valid[2]);
  f.bytes[0] = 0xFA; seal(f.bytes.data(),f.size); assert(!decode21(f,r));
  f = report(); f.bytes[89] ^= 1; assert(!decode21(f,r));
  for (size_t n = 0; n < 90; n++) { f.size = n; assert(!decode21(f,r)); }
  FatDateTime date{};
  auto fat=[](unsigned y,unsigned m,unsigned d){return ((y-1980)<<25)|(m<<21)|(d<<16);};
  assert(!decode_fat_datetime(0,date));assert(decode_fat_datetime(fat(2024,2,29),date));
  assert(date.year==2024 && date.month==2 && date.day==29);
  assert(!decode_fat_datetime(fat(2026,2,29),date));assert(!decode_fat_datetime(fat(2100,2,29),date));
  assert(!decode_fat_datetime(fat(2026,4,31),date));assert(!decode_fat_datetime(fat(2026,1,1)|31,date));
}
static void check_mask(const Command &c) {
  assert(c.frame.size == 88 && c.frame.bytes[0] == 0xFD && c.frame.bytes[1] == 0xFA && c.frame.bytes[4] == 0x10);
  uint8_t sum=0; for (size_t i=0;i<88;i++) sum += c.frame.bytes[i]; assert(sum == 0);
  for (size_t i = 53; i < 73; i++) assert(c.frame.bytes[i] == 0);
  for (size_t i = 5; i < 86; i++) {
    if (i >= 53 && i < 73) continue;
    if (c.kind == CommandKind::SETPOINT && i >= 13 + 2U*c.zone && i < 15 + 2U*c.zone) continue;
    if (c.kind == CommandKind::AIR && i == 81) continue;
    if (c.kind == CommandKind::ECS && i == 82) continue;
    if (c.kind == CommandKind::VACATION_CLEAR && i < 13) { assert(c.frame.bytes[i]==0); continue; }
    assert(c.frame.bytes[i] == 0xFF);
  }
}
static void test_commands() {
  Command c;
  for (uint8_t z=0;z<6;z++) for (float t=16;t<=30;t+=1.0f) {
    assert(setpoint_command(z,t,c)); check_mask(c); assert(le16(c.frame.bytes.data()+13+z*2)==uint16_t(t*100));
  }
  for (float t : {NAN, INFINITY, -INFINITY, 0.0f, 15.5f, 30.5f, 21.5f, 22.5f, 22.25f}) assert(!setpoint_command(0,t,c));
  assert(!setpoint_command(6,22,c));
  for (uint8_t z=0;z<6;z++) { assert(zone_off_command(z,c)); check_mask(c); assert(le16(c.frame.bytes.data()+13+z*2)==0); }
  assert(!zone_off_command(6,c));
  for (uint8_t m=0;m<=8;m++) { assert(air_command(m,c)); check_mask(c); assert(c.frame.bytes[81]==m); }
  assert(!air_command(9,c));
  for (uint8_t m=0;m<=2;m++) { assert(ecs_command(m,c)); check_mask(c); assert(c.frame.bytes[82]==m); }
  assert(!ecs_command(3,c)); check_mask(vacation_clear_command());
  for (uint8_t page : {0x20,0x25,0x26,0x27,0x28}) {
    assert(recovery_command(page,c)); assert(c.frame.size==8 && c.frame.bytes[4] == page+0x20);
    uint8_t sum=0; for(size_t i=0;i<8;i++) sum+=c.frame.bytes[i]; assert(sum==0);
  }
  for (uint8_t page : {0x21,0x22,0x23,0x24,0x4A}) assert(!recovery_command(page,c));
}
static void test_readback() {
  Session s; ready(s); Command c; assert(setpoint_command(0,24,c));
  assert(s.begin(c,40200)); assert(!s.begin(c,40201));
  s.observe(report(1,2400),40300); assert(s.status==CommandStatus::TX_PENDING);
  s.tx_drained(true,40400); assert(s.status==CommandStatus::AWAITING_READBACK);
  s.observe(report(1,2200),40500); assert(s.status==CommandStatus::AWAITING_READBACK);
  s.observe(report(1,2400),40600); assert(s.status==CommandStatus::CONFIRMED && !s.pending());
  // Next explicit command may start immediately after actual readback; no arbitrary 45s sleep.
  assert(s.begin(c,40601)); s.tx_drained(true,40700); s.tick(100700);
  assert(s.status==CommandStatus::UNCONFIRMED && !s.pending());
  s.observe(report(1,2400),100701); assert(s.status==CommandStatus::UNCONFIRMED); // no late false success
  s.tick(100702); assert(!s.begin(c,100702));  // only one fresh report after stale interval
  s.observe(report(),120701);s.observe(report(),140701);assert(s.begin(c,140702));
  s.set_connected(false); assert(s.status==CommandStatus::DELIVERY_UNKNOWN && !s.available(140703));
  s.set_connected(true); assert(!s.begin(c,140704));
  Session read_only; ready(read_only); read_only.set_options(false,true);assert(!read_only.begin(c,40200));
  Session expired;ready(expired);assert(expired.begin(c,40200));expired.tx_drained(true,40300);
  expired.observe(report(1,2400),100301);assert(expired.status==CommandStatus::UNCONFIRMED);
}
static void test_fast_write_readiness() {
  Command c; assert(setpoint_command(0,24,c));
  // The aptitude survives successful successor writes, including another isolated rejection.
  Session s; ready(s);
  for (uint32_t at : {40200U, 41000U, 42000U}) {
    assert(s.write_ready(at) && s.begin(c,at));
    assert(!s.begin(c,at+1)); s.tx_drained(true,at+2);
    s.application_rx_fault(true);
    assert(!s.write_ready(at+3) && s.pending());
    s.observe(report(1,2400),at+4);
    assert(s.status==CommandStatus::CONFIRMED && s.write_ready(at+4));
    assert(!s.ready(at+4)); // recovery still requires three reports
  }
  assert(s.begin(c,42500));s.tx_drained(true,42600);s.observe(report(1,2400),42601);
  assert(s.write_ready(42601) && !s.ready(42601)); // successor without rejection
  s.observe(make_frame(0x24,87),43000);s.observe(report(1,2400),43001);
  assert(s.write_ready(43001)); // stable transport survives normal navigation
  for (int fault : {0,1,2,3,4,5,6}) {
    Session t;ready(t);assert(t.begin(c,40200));
    if(fault==0) {t.application_rx_fault(true);assert(t.status==CommandStatus::DELIVERY_UNKNOWN);continue;}
    t.tx_drained(true,40201);t.application_rx_fault(true);
    if(fault==1)t.application_rx_fault(true); // second checksum
    if(fault==2)t.application_rx_fault(false); // framing/timeout, not checksum
    if(fault==3)t.transport_fault();
    if(fault==4){t.set_connected(false);t.set_connected(true);}
    if(fault==5)t.observe(make_frame(0x26,175),40202);
    if(fault==6)t.tick(100202); // original readback deadline
    t.observe(report(1,2400),fault==6?100203:40203);
    assert(!t.write_ready(fault==6?100203:40203));
  }
  Session mismatch;ready(mismatch);assert(mismatch.begin(c,40200));mismatch.tx_drained(true,40201);
  mismatch.application_rx_fault(true);mismatch.observe(report(),40202);
  assert(mismatch.pending() && !mismatch.write_ready(40202));
  // Readback cannot revive readiness from an expired origin report.
  Session stale;ready(stale);assert(stale.begin(c,100099));stale.tx_drained(true,100100);
  stale.application_rx_fault(true);stale.observe(report(1,2400),100102);assert(!stale.write_ready(100102));
  Session wrap;ready(wrap,UINT32_MAX-40100);assert(wrap.begin(c,UINT32_MAX-50));
  wrap.tx_drained(true,UINT32_MAX-20);wrap.application_rx_fault(true);wrap.observe(report(1,2400),10);
  assert(wrap.write_ready(10));wrap.tick(60011);assert(!wrap.write_ready(60011));
}
static void test_navigation_write_readiness() {
  Command c; assert(setpoint_command(0,24,c));
  Session s; s.set_options(true,true); s.set_connected(true);
  s.observe(report(),100); assert(s.write_ready(100) && !s.ready(100));
  s.observe(report(),20100); assert(s.write_ready(20100) && !s.ready(20100));
  s.observe(report(),40100); assert(s.write_ready(40100));
  uint32_t at=40200;
  for (uint8_t page : {0x20,0x22,0x23,0x24,0x25,0x26,0x4A}) {
    s.observe(make_frame(page,87),at); assert(!s.write_ready(at));
    s.observe(report(),at+1); assert(s.write_ready(at+1) && !s.ready(at+1)); at+=10;
  }
  s.observe(make_frame(0x24,87),40300); s.tick(1000000);
  s.observe(report(),1000001); assert(s.write_ready(1000001));
  s.tick(1060002); assert(!s.write_ready(1060002));
  s.observe(report(),1060003); assert(!s.write_ready(1060003));
  s.observe(report(),1061003); s.observe(report(),1062003); assert(s.write_ready(1062003));
  for (int fault=0;fault<4;fault++) {
    Session t; ready(t); t.observe(make_frame(0x24,87),40200);
    if (fault==0) t.transport_fault();
    if (fault==1) t.application_rx_fault(true);
    if (fault==2) {t.set_connected(false);t.set_connected(true);}
    if (fault==3) {auto invalid=make_frame(0x21,87);t.observe(invalid,40201);}
    t.observe(report(),40300); assert(!t.write_ready(40300));
    t.observe(report(),40400); assert(!t.write_ready(40400));
    t.observe(report(),40500); assert(t.write_ready(40500));
  }
  Session unfinished; unfinished.set_options(true,true); unfinished.set_connected(true);
  unfinished.observe(report(),100); unfinished.observe(make_frame(0x24,87),200);
  unfinished.observe(report(),300); assert(unfinished.write_ready(300));
}
static void test_initial_enumeration_and_recovery() {
  Session s;s.set_options(true,true);s.set_connected(true);s.observe(report(),100);
  assert(s.write_ready(100) && !s.ready(100));
  s.set_connected(false);s.set_connected(true);s.observe(report(),200);assert(!s.write_ready(200));
  s.observe(report(),300);assert(!s.write_ready(300));s.observe(report(),400);assert(s.write_ready(400));
  Session fault;fault.set_options(true,true);fault.set_connected(true);fault.transport_fault();
  fault.observe(report(),100);assert(!fault.write_ready(100));fault.observe(report(),200);assert(!fault.write_ready(200));
  fault.observe(report(),300);assert(fault.write_ready(300));
  Session early;early.set_options(true,true);early.set_connected(true);early.observe(report(),100);assert(early.write_ready(100));
  early.transport_fault();early.observe(report(),200);assert(!early.write_ready(200));

}
static void test_timeouts_wrap() {
  // Full and split reports straddle millis rollover without a false timeout.
  const auto packet=report();Framer parser;
  parser.feed(packet.bytes.data(),64,UINT32_MAX-1);parser.expire(0);
  assert(parser.truncated==0);parser.feed(packet.bytes.data()+64,26,1);assert(parser.valid==1);
  parser.feed(packet.bytes.data(),64,UINT32_MAX-1);parser.expire(1498);assert(parser.truncated==0);
  parser.expire(1499);assert(parser.truncated==1);

  Session s; ready(s, UINT32_MAX-50000); Command c; air_command(0,c);
  uint32_t at=UINT32_MAX-9000; assert(s.begin(c,at));
  assert(!s.tx_timed_out(at+89999)); assert(s.tx_timed_out(at+90000));
  s.transport_fault(); assert(s.status==CommandStatus::DELIVERY_UNKNOWN); assert(!s.pending());
  Session other;ready(other); assert(other.available(100100));assert(!other.available(100101));
  other.observe(make_frame(0x4A,7),100102);assert(!other.available(100102));
}
static Frame recovery_report(uint8_t page) {
  return make_frame(page, page == 0x20 ? 41 : page == 0x27 ? 151 : page == 0x28 ? 127 : 175);
}
static void test_immediate_recovery_navigation() {
  for (uint32_t origin : {100U, UINT32_MAX-2U}) {
    Session s;s.set_options(false,true);s.set_connected(true);Command c;
    uint32_t at=origin;
    for (uint8_t page : {0x20,0x25,0x26,0x27,0x28}) {
      s.observe(recovery_report(page),at);
      assert(s.next_recovery(c,at) && c.value==page);
      s.recovery_submitted(c,at);
      assert(!s.next_recovery(c,at)); // Pending TX still excludes another ACK.
      s.tx_drained(true,at);
      assert(!s.next_recovery(c,at)); // Neither preparation nor drainage is a new report.
      at++;
    }
    assert(s.recovery_retries==0);
    s.observe(recovery_report(0x20),at);assert(!s.next_recovery(c,at)); // Same-page 30 s bound retained.
    s.observe(report(),at+1);assert(!s.next_recovery(c,at+1));
  }
}
static void test_recovery() {
  Command c;
  // Every entry point follows observed pages; preparation alone never owns TX.
  for (uint8_t first : {0x20,0x25,0x26,0x27,0x28}) {
    Session s;s.set_options(false,true);s.set_connected(true);bool started=false;
    uint32_t at=100;
    for (uint8_t page : {0x20,0x25,0x26,0x27,0x28}) {
      if(page==first) started=true;
      if(!started) continue;
      s.observe(recovery_report(page),at);
      assert(s.next_recovery(c,at) && c.value==page && !s.pending());
      const auto count=s.recovery_retries;
      assert(s.next_recovery(c,at+1) && s.recovery_retries==count);
      s.recovery_submitted(c,at+1);assert(s.pending() && s.recovery_retries==count);
      assert(!s.next_recovery(c,at+2));s.tx_drained(true,at+3);
      s.observe(recovery_report(page),at+1000);assert(!s.next_recovery(c,at+1001));
      at+=20000;
    }
    s.observe(report(),at);assert(!s.next_recovery(c,at));
    s.observe(report(),at+20000);s.observe(report(),at+40000);assert(s.ready(at+40000));
  }
  Session s;s.set_options(false,true);s.set_connected(true);
  s.observe(recovery_report(0x20),100);assert(s.next_recovery(c,100));s.recovery_submitted(c,100);s.tx_drained(true,101);
  s.observe(recovery_report(0x25),99);assert(s.recovery_retries==0); // queued before submission
  s.observe(recovery_report(0x25),4999);assert(s.next_recovery(c,4999));
  // No need to traverse a new page to retry; a new observation is required.
  s.observe(recovery_report(0x20),30099);assert(!s.next_recovery(c,30099));
  assert(s.next_recovery(c,30100));s.recovery_submitted(c,30100);s.tx_drained(false,30101);
  s.transport_fault();s.set_connected(false);s.set_connected(true);
  assert(!s.next_recovery(c,40000));s.observe(recovery_report(0x26),40000);assert(s.next_recovery(c,40000));
  s.recovery_submitted(c,40000);s.tx_drained(true,40001);
  // Unsupported pages do not poison a later allowed observation.
  for(uint8_t page:{0x22,0x23,0x24,0x4A}) {s.observe(make_frame(page,41),50000);assert(!s.next_recovery(c,50000));}
  s.observe(recovery_report(0x20),70000);assert(s.next_recovery(c,70000));
  s.application_rx_fault();s.observe(recovery_report(0x27),71000);assert(s.next_recovery(c,71000));
  // No ten-minute episode lock, including after a PAC restart to 20.
  s.observe(recovery_report(0x20),700000);assert(s.next_recovery(c,700000));
  assert(s.recovery_evidence_current(0x20,701500));assert(!s.recovery_evidence_current(0x20,701501));
  assert(!s.next_recovery(c,701501));
  // First visits are free; ten revisits exhaust the ten-minute window.
  for(uint32_t origin : {100U,UINT32_MAX-400000U}) {
    Session cap;cap.set_options(false,true);cap.set_connected(true);
    for(unsigned i=0;i<=10;i++) {
      const uint32_t at=origin+i*30000;
      cap.observe(recovery_report(0x20),at);assert(cap.next_recovery(c,at));
      cap.recovery_submitted(c,at);cap.tx_drained(true,at+1);
      assert(cap.recovery_retries==i);
    }
    cap.tick(origin+29999);assert(cap.recovery_retries==10); // Older queued timestamps cannot renew debt.
    cap.transport_fault();cap.set_connected(false);cap.set_connected(true);
    cap.observe(recovery_report(0x20),origin+330000);assert(!cap.next_recovery(c,origin+330000));
    // A genuinely new page can still escape the exhausted budget.
    cap.observe(recovery_report(0x25),origin+330001);assert(cap.next_recovery(c,origin+330001));
    cap.recovery_submitted(c,origin+330001);cap.tx_drained(true,origin+330002);
    assert(cap.recovery_retries==10);
    cap.application_rx_fault();
    cap.observe(recovery_report(0x25),origin+360001);assert(!cap.next_recovery(c,origin+360001));
    // A transient normal report does not end an episode or clear its debt.
    cap.observe(report(),origin+380000);
    cap.observe(recovery_report(0x20),origin+400000);assert(!cap.next_recovery(c,origin+400000));
    cap.observe(report(),origin+420000);cap.observe(report(),origin+440000);cap.observe(report(),origin+460000);
    assert(cap.ready(origin+460000) && cap.recovery_retries==10);
    // Stable normal operation resets visited pages, but not the window debt.
    cap.observe(recovery_report(0x20),origin+480000);assert(cap.next_recovery(c,origin+480000));
    cap.recovery_submitted(c,origin+480000);cap.tx_drained(true,origin+480001);
    cap.observe(recovery_report(0x20),origin+629999);assert(!cap.next_recovery(c,origin+629999));
    cap.tick(origin+631500);assert(cap.recovery_retries==0);
    assert(!cap.next_recovery(c,origin+631500)); // Renewal never replays stale evidence.
    cap.observe(recovery_report(0x20),origin+631501);assert(cap.next_recovery(c,origin+631501));
    cap.recovery_submitted(c,origin+631501);assert(cap.recovery_retries==1); // Episode survives renewal.
  }
  // Alternating pages cannot masquerade as unlimited progress.
  Session loop;loop.set_options(false,true);loop.set_connected(true);
  for(unsigned i=0;i<6;i++) {
    const uint32_t at=100+(i/2)*30000+i%2;
    loop.observe(recovery_report(i%2?0x25:0x20),at);assert(loop.next_recovery(c,at));
    loop.recovery_submitted(c,at);loop.tx_drained(true,at);
    assert(loop.recovery_retries==(i<2?0:i-1));
  }
  Session passive;passive.set_connected(true);passive.observe(recovery_report(0x20),10);assert(!passive.next_recovery(c,11));
  // Ending an episode does not waive the per-page spacing guard.
  Session spaced;spaced.set_options(false,true);spaced.set_connected(true);
  spaced.observe(recovery_report(0x20),100);assert(spaced.next_recovery(c,100));
  spaced.recovery_submitted(c,100);spaced.tx_drained(true,100);
  spaced.observe(report(),101);spaced.observe(report(),102);spaced.observe(report(),103);
  spaced.observe(recovery_report(0x20),104);assert(!spaced.next_recovery(c,104));
  spaced.observe(recovery_report(0x20),30099);assert(!spaced.next_recovery(c,30099));
  assert(spaced.next_recovery(c,30100));spaced.recovery_submitted(c,30100);
  assert(spaced.recovery_retries==0);
}
static void test_schedule_format() {
  using esphome::aldes_usb::format_schedule;
  std::array<uint32_t, 7> days{};
  assert(format_schedule(days, false) == "Mon-Sun Eco");
  assert(format_schedule(days, true) == "Mon-Sun Off");
  days.fill(0xFFFFFF); assert(format_schedule(days, false) == "Mon-Sun Comfort");
  days.fill(0x3E0180); days[5] = days[6] = 0x7FFF00;
  assert(format_schedule(days, false) == "Mon-Fri 07:00-09:00, 17:00-22:00; Sat-Sun 08:00-23:00");
  days.fill(0); days[0] = (1UL << 0) | (1UL << 23); days[1] = 1; days[2] = 1;
  assert(format_schedule(days, false) == "Mon 00:00-01:00, 23:00-24:00; Tue-Wed 00:00-01:00; Thu-Sun Eco");
  days.fill(0xAA000000); assert(format_schedule(days, false) == "Mon-Sun Eco");
  for (size_t day=0;day<7;day++) days[day] = 0x555555 ^ (1UL << (2*day));
  for (bool cooling : {false,true}) {
    auto state = format_schedule(days,cooling); assert(state.size()<=255);
    assert(state.rfind(cooling ? "C=Comfort .=Off; " : "C=Comfort .=Eco; ",0)==0);
    size_t cursor=state.find("; ")+2;
    for(size_t day=0;day<7;day++) {
      assert(state[cursor+3]==' ');cursor+=4;
      for(unsigned hour=0;hour<24;hour++) assert(state[cursor+hour]==((days[day] & (1UL<<hour))?'C':'.'));
      cursor+=24;if(day<6){assert(state.substr(cursor,2)=="; ");cursor+=2;}
    }
    assert(cursor==state.size());
  }
  Frame f{};std::copy(capture_23,capture_23+sizeof(capture_23),f.bytes.begin());f.size=sizeof(capture_23);
  Schedule23 schedule;assert(decode23(f,schedule));
  assert(format_schedule(schedule.days[0],false)=="Mon-Fri 07:00-09:00, 17:00-22:00; Sat-Sun 08:00-23:00");
  f.bytes[118]^=1;assert(!decode23(f,schedule));
}
static void test_experimental() {
  Schedule23 schedule;auto f=make_frame(0x23,119);f.bytes[5]=0x80;f.bytes[6]=1;f.bytes[8]=0xA5;seal(f.bytes.data(),f.size);
  assert(decode23(f,schedule) && schedule.days[0][0]==0xA5000180); // preserve unknown upper bits
  Sensors24 probes;f=make_frame(0x24,87);f.bytes[45]=0x60;f.bytes[46]=0xF0;f.bytes[29]=45;seal(f.bytes.data(),f.size);
  assert(decode24(f,probes) && probes.temperatures[0]==-4000 && probes.valve_angle_raw==45);
  for (uint8_t page : {0x25,0x26,0x27,0x28}) {
    f=make_frame(page,page<0x27?175:page==0x27?151:127);
    f.bytes[5]=0x81;f.bytes[6]=0xAB;f.bytes[7]=0xCD;f.bytes[8]=0xFE;
    if(page==0x26) f.bytes[149]=81;
    seal(f.bytes.data(),f.size); EnergyPage energy;
    assert(decode_energy(f,energy) && energy.blocks[0].values[0]==0xFECDAB81);
    assert(energy.count==(f.size-7)/24);if(page==0x26)assert(energy.blocks[6].values[0]==81);
    f.bytes[f.size-1]^=1;assert(!decode_energy(f,energy));
  }
}
static void test_aquaair_ecs() {
 const double pressures[]={-0.76,-0.22,0.28,1.58,9.66,10.02};
 const unsigned angles[][4]={{90,45,90,45},{90,45,90,45},{90,45,90,45},{90,90,90,53},{0,0,69,69},{0,0,0,0}};
 for(unsigned n=0;n<6;n++) {
  Frame f{};f.size=87;std::copy_n(aquaair_ecs_captures[n],87,f.bytes.begin());
  Secondary value;assert(decode_secondary(f,true,value) && value.count==17);
  assert(std::fabs(value.values[11]-pressures[n])<0.000001);
  for(unsigned i=0;i<4;i++)assert(value.values[13+i]==angles[n][i]);
  assert(decode_secondary(f,false,value) && value.count==8); // AIR layout stays unchanged.
  f.bytes[86]^=1;assert(!decode_secondary(f,true,value));
 }
}
static void test_real_secondary() {
 Secondary value;
 Frame f{};
 std::copy(capture_26,capture_26+sizeof(capture_26),f.bytes.begin());f.size=sizeof(capture_26);
 assert(decode_secondary(f,false,value));assert(value.values[1]==119 && value.values[2]==3145 && value.values[3]==3264);
 assert(std::abs(value.values[5]-32.13)<0.001 && std::abs(value.values[6]-849.15)<0.001);
 f.bytes[174]^=1;assert(!decode_secondary(f,false,value));
 std::copy(capture_24,capture_24+sizeof(capture_24),f.bytes.begin());f.size=sizeof(capture_24);assert(decode_secondary(f,false,value) && value.count==8);
 f.bytes[39]=0xF8;f.bytes[40]=0x0C;seal(f.bytes.data(),f.size);assert(decode_secondary(f,false,value) && std::fabs(value.values[7]-332.0)<0.000001);
 assert(decode_secondary(f,true,value) && value.count==17 && std::fabs(value.values[12]-332.0)<0.000001);
 f.bytes[86]^=1;assert(!decode_secondary(f,false,value));
 std::copy(capture_22,capture_22+sizeof(capture_22),f.bytes.begin());f.size=sizeof(capture_22);assert(decode_secondary(f,false,value) && value.count==56);
 assert(std::fabs(value.values[4]-0.270)<0.000001 && std::fabs(value.values[5]-0.207)<0.000001);
 f.bytes[87]=0x0f;seal(f.bytes.data(),f.size);assert(decode_secondary(f,false,value) && std::fabs(value.values[4]-0.271)<0.000001);
 f.bytes[111]^=1;assert(!decode_secondary(f,false,value));
 std::copy(capture_20,capture_20+sizeof(capture_20),f.bytes.begin());f.size=sizeof(capture_20);assert(decode_secondary(f,false,value) && value.count==2);
 std::copy(capture_23,capture_23+sizeof(capture_23),f.bytes.begin());f.size=sizeof(capture_23);Schedule23 schedule;assert(decode23(f,schedule));
}
static void test_captured_energy_acquisition() {
 Frame f{};f.size=sizeof(energy_current_capture);std::copy(energy_current_capture,energy_current_capture+f.size,f.bytes.begin());
 Secondary value;assert(decode_secondary(f,false,value));assert(value.values[2]==3147 && value.values[3]==3266);
 assert(std::abs(value.values[6]-849.69)<0.001 && std::abs(value.values[7]-881.82)<0.001);
 std::vector<Frame> frames;Framer parser;parser.set_callback(collect,&frames);
 parser.feed(energy_interrupted_0,64,100);feed(parser,f,101);
 assert(frames.size()==1 && frames.back().opcode()==0x26 && parser.resynchronized_frames==1);
 parser.feed(energy_interrupted_1,64,200);auto live=report();feed(parser,live,201);
 // The outer frame is incomplete: only expiry permits scanning its payload
 // for a complete validated successor, independent of read boundaries.
 parser.expire(1704);
 assert(frames.size()==2 && frames.back().opcode()==0x21 && parser.resynchronized_frames==2 && parser.invalid==0);
}
static void test_vacation_programming() {
 uint32_t d,r;Command c;FatDateTime date{2028,2,29,11,9,0};
 assert(encode_fat_datetime(date,d));date.day=30;assert(!encode_fat_datetime(date,r));
 date={2029,1,1,12,10,0};assert(encode_fat_datetime(date,r));
 assert(vacation_command(d,r,c));auto neutral=vacation_clear_command();
 for(unsigned i=0;i<87;i++)if(i<5 || i>12)assert(c.frame.bytes[i]==neutral.frame.bytes[i]);
 uint8_t sum=0;for(unsigned i=0;i<88;i++)sum+=c.frame.bytes[i];assert(sum==0);
 Report21 report{};report.departure=d;report.return_date=r;assert(matches(c,report));
 report.return_date++;assert(!matches(c,report));
 assert(!vacation_command(r,d,c) && !vacation_command(0,r,c));
 date.second=1;assert(!encode_fat_datetime(date,d));date.second=0;date.year=2108;assert(!encode_fat_datetime(date,d));
}
int main(int argc,char **argv) {
  test_immediate_recovery_navigation();
  test_captured_native_timeout();
  test_vacation_programming();
 test_initial_enumeration_and_recovery();
 test_navigation_write_readiness();
 test_schedule_format();
 test_captured_energy_acquisition();
 test_real_secondary();
 test_aquaair_ecs();
  if(argc==3 && std::string(argv[1])=="capture") {
    const std::string hex=argv[2];Frame f{};f.size=hex.size()/2;assert(f.size==112);
    for(size_t i=0;i<f.size;i++) f.bytes[i]=uint8_t(std::stoul(hex.substr(i*2,2),nullptr,16));
    assert(valid_frame(f.bytes.data(),f.size) && f.opcode()==0x22);
    Framer p;std::vector<Frame> frames;p.set_callback(collect,&frames);feed(p,f);
    assert(frames.size()==1 && frames[0].size==112 && frames[0].opcode()==0x22);
    assert(p.invalid==0 && p.truncated==0);Report21 r;assert(!decode21(frames[0],r));
    return 0;
  }
  if(argc>1 && std::string(argv[1])=="vectors") {
    Command c;
    auto emit=[](const Command &cmd){for(size_t i=0;i<cmd.frame.size;i++) std::printf("%02x",cmd.frame.bytes[i]);std::puts("");};
    for(uint8_t z=0;z<6;z++)for(float t=16;t<=30;t+=1.0f){assert(setpoint_command(z,t,c));emit(c);}
    for(uint8_t m=0;m<9;m++){air_command(m,c);emit(c);}for(uint8_t m=0;m<3;m++){ecs_command(m,c);emit(c);}
    emit(vacation_clear_command());for(uint8_t p:{0x20,0x25,0x26,0x27,0x28}){recovery_command(p,c);emit(c);}return 0;
  }
  test_fast_write_readiness();test_framing();test_decoding();test_commands();test_readback();test_timeouts_wrap();test_recovery();test_experimental();
  std::cout<<"PASS: framing, 50k noisy packets, report21, all 6-zone masks, readback, wraparound, recovery, passive pages\n";
}
