// SPDX-License-Identifier: MIT
#include "tflow_protocol.h"
#include "fixtures/tflow_reports.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace esphome::aldes_usb::tflow;
using namespace tflow_fixtures;
static unsigned received;
static void capture(void *, const Report &r, uint32_t) {
  assert(r.bytes == PYTHON_EXAMPLE || r.bytes == HACF_252); received++;
}
static void near(double a, double b) { assert(std::abs(a-b) < 1e-8); }
static void seal(std::array<uint8_t,77> &b) {
  unsigned sum=0; for(size_t i=0;i<76;i++)sum+=b[i];b[76]=uint8_t(0U-sum);
}
int main() {
  Command command;
  const Command vectors[] = {
    {0xFD,0xA0,9,0xA0,0xFF,1,0xFF,0xFF,0x9F,0x1D},
    {0xFD,0xA0,9,0xA0,0xFF,2,0xFF,0xFF,0x9F,0x1C},
    {0xFD,0xA0,9,0xA0,0xFF,3,0,2,0x9F,0x17},
    {0xFD,0xA0,9,0xA0,0xFF,4,0,10,0x9F,0x0E},
    {0xFD,0xA0,9,0xA0,0x5A,0xFF,0xFF,0xFF,0x9F,0xC4},
    {0xFD,0xA0,9,0xA0,0x64,0xFF,0xFF,0xFF,0x9F,0xBA},
    {0xFD,0xA0,9,0xA0,0x69,0xFF,0xFF,0xFF,0x9F,0xB5},
    {0xFD,0xA0,9,0xA0,0x82,0xFF,0xFF,0xFF,0x9F,0x9C},
  };
  for(unsigned i=0;i<4;i++) {
    assert(encode_mode(Mode(i+1),i==2?2:10,command));assert(command==vectors[i]);
  }
  unsigned i=4;
  for(float temperature:{45.0f,50.0f,52.5f,65.0f}) {
    assert(encode_temperature(Model::HYGRO_PLUS,temperature,command));assert(command==vectors[i++]);
  }
  for(auto model:{Model::HYGRO_PLUS,Model::NANO}) {
    const float minimum=model==Model::NANO?50:45;
    for(float temperature:{minimum,minimum+0.5f,65.0f})assert(encode_temperature(model,temperature,command));
    for(float temperature:{minimum-0.5f,65.5f,52.25f,NAN,INFINITY,-INFINITY})
      assert(!encode_temperature(model,temperature,command));
  }
  assert(!encode_temperature(Model(255),50,command));
  for(auto mode:{Mode::COMFORT,Mode::VACATION}) {
    for(unsigned days:{1U,30U,31U,254U}) {assert(encode_mode(mode,days,command));assert(command[7]==days);}
    for(unsigned days:{0U,255U,256U,1000U})assert(!encode_mode(mode,days,command));
  }
  for(unsigned mode:{0U,5U,255U})assert(!encode_mode(Mode(mode),1,command));
  Report r;bool flag;
  assert(!decode(nullptr,77,r));
  for(size_t n=0;n<77;n++)assert(!decode(PYTHON_EXAMPLE.data(),n,r));
  assert(!decode(PYTHON_EXAMPLE.data(),78,r));
  assert(decode(PYTHON_EXAMPLE.data(),77,r));
  near(r.value(Field::SETPOINT),56);near(r.value(Field::DHW_TOP_TEMPERATURE),53.5);
  near(r.value(Field::DHW_BOTTOM_TEMPERATURE),49.5);near(r.value(Field::HP_TEMPERATURE),23);
  near(r.value(Field::HP_ENERGY),19711873.0/60000);near(r.value(Field::RESISTANCE_ENERGY),62.1);
  near(r.value(Field::TOTAL_ENERGY),23437873.0/60000);near(r.value(Field::DHW_ENERGY),23437873.0/60000);
  near(r.value(Field::FILTER_WEAR),64);near(r.value(Field::HEATING_MODE),1);
  near(r.value(Field::DHW_LEVEL),3);near(r.value(Field::VENTILATION_FLOW),5);
  assert(r.flag(Flag::HP_ACTIVE,flag) && !flag);
  assert(decode(HACF_252.data(),77,r));
  near(r.value(Field::SETPOINT),55);near(r.value(Field::DHW_TOP_TEMPERATURE),55);
  near(r.value(Field::DHW_BOTTOM_TEMPERATURE),53.5);near(r.value(Field::HP_TEMPERATURE),19.5);
  near(r.value(Field::VMC_TEMPERATURE),19);near(r.value(Field::EVAPORATOR_TEMPERATURE),19);
  near(r.value(Field::HP_ENERGY),25055722.0/60000);near(r.value(Field::RESISTANCE_ENERGY),51.475);
  near(r.value(Field::TOTAL_ENERGY),28144222.0/60000);near(r.value(Field::FILTER_WEAR),44);
  near(r.value(Field::HEATING_MODE),3);
  // Every single-byte corruption fails; header/length/stop also fail with a repaired checksum.
  for(size_t i=0;i<77;i++){auto b=PYTHON_EXAMPLE;b[i]^=1;assert(!decode(b.data(),77,r));}
  for(size_t i:{0,1,2,3,75}){auto b=PYTHON_EXAMPLE;b[i]^=1;seal(b);assert(!decode(b.data(),77,r));}
  auto b=PYTHON_EXAMPLE;b[6]=0xF5;b[9]=0x0A;b[18]=0x34;b[19]=0x12;b[23]=0xCD;b[24]=0xAB;
  b[25]=0xFE;b[27]=0;b[28]=7;b[29]=9;b[30]=201;seal(b);assert(decode(b.data(),77,r));
  near(r.value(Field::STATE_RAW),245);near(r.value(Field::HEATING_MODE),5);near(r.value(Field::DHW_LEVEL),2);
  near(r.value(Field::COUNTER_1_RAW),4660);near(r.value(Field::COUNTER_2_RAW),43981);
  near(r.value(Field::OFF_PEAK_INPUT_RAW),254);near(r.value(Field::COMP_C),3.5);
  near(r.value(Field::COMP_R),4.5);near(r.value(Field::HP_POWER),402);
  for(auto f:{Flag::RESISTANCE_REQUEST,Flag::HP_REQUEST,Flag::RESISTANCE_ACTIVE,Flag::HP_ACTIVE})
    assert(r.flag(f,flag) && flag);
  b[27]=1;b[8]=b[32]=b[33]=b[34]=b[36]=b[37]=b[39]=b[40]=b[65]=0xFF;
  for(size_t i:{41,49,57})for(size_t j=0;j<4;j++)b[i+j]=0xFF;
  seal(b);assert(decode(b.data(),77,r));assert(!r.flag(Flag::HP_ACTIVE,flag));
  for(auto f:{Field::SETPOINT,Field::HP_TEMPERATURE,Field::VMC_TEMPERATURE,Field::EVAPORATOR_TEMPERATURE,
              Field::DHW_TOP_TEMPERATURE,Field::DHW_BOTTOM_TEMPERATURE,Field::VENTILATION_FLOW,
              Field::VENTILATION_SPEED,Field::FILTER_WEAR})assert(std::isnan(r.value(f)));
  near(r.value(Field::TOTAL_ENERGY),12884901885.0/60000);
  near(r.value(Field::DHW_ENERGY),8589934590.0/60000);
  b[39]=b[40]=0;seal(b);assert(decode(b.data(),77,r));
  assert(std::isnan(r.value(Field::VENTILATION_FLOW)));near(r.value(Field::VENTILATION_SPEED),0);
  for(size_t split=1;split<77;split++){
    Framer f;f.set_callback(capture,nullptr);received=0;
    f.feed(PYTHON_EXAMPLE.data(),split,10);assert(received==0);
    f.feed(PYTHON_EXAMPLE.data()+split,77-split,11);assert(received==1 && f.valid==1);
  }
  std::vector<uint8_t> stream={0,0x33,1,0xFF,0x33};
  stream.insert(stream.end(),PYTHON_EXAMPLE.begin(),PYTHON_EXAMPLE.end());
  stream.insert(stream.end(),HACF_252.begin(),HACF_252.end());
  for(size_t chunk=1;chunk<=64;chunk++){
    Framer f;f.set_callback(capture,nullptr);received=0;
    for(size_t i=0;i<stream.size();i+=chunk)f.feed(stream.data()+i,std::min(chunk,stream.size()-i),100);
    assert(received==2);
  }
  Framer f;f.set_callback(capture,nullptr);received=0;
  f.feed(PYTHON_EXAMPLE.data(),20,0);f.feed(HACF_252.data(),77,1);assert(received==1 && f.invalid>0);
  f.feed(PYTHON_EXAMPLE.data(),64,UINT32_MAX-100);f.expire(1400);assert(f.truncated==1);
  f.feed(PYTHON_EXAMPLE.data()+64,13,1401);assert(received==1);
  f.feed(PYTHON_EXAMPLE.data(),64,2000);f.reset();f.feed(PYTHON_EXAMPLE.data()+64,13,2001);assert(received==1);
  f.feed(PYTHON_EXAMPLE.data(),77,2002);assert(received==2);
  // Deterministic noisy stream exercises bounded buffers under sanitizers.
  uint32_t seed=1;for(unsigned i=0;i<100000;i++){
    seed=1664525U*seed+1013904223U;uint8_t noise=seed>>24;f.feed(&noise,1,3000);
  }
  f.reset();f.feed(HACF_252.data(),77,3001);assert(received==3);
  std::cout<<"PASS T.Flow decoder/framer: fixtures, all splits/chunks, corruption, resync, timeout/rollover, sentinels, LE and 64-bit sums\n";
}
