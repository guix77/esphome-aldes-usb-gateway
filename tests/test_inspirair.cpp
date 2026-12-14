// SPDX-License-Identifier: MIT
#include "inspirair.h"
#include "fake_uart.h"
#include <cassert>
using namespace esphome::aldes_usb;
using Result=esphome::uart::UARTFlushResult;
static std::vector<uint8_t> response(size_t slot,bool exception=false) {
  std::vector<uint8_t> bytes{2,uint8_t(exception?0x83:3),uint8_t(exception?2:inspirair::REGISTERS[slot].words*2)};
  if(!exception) {
    const uint16_t value=slot==4?0xFF9C:slot==3?0xFFFF:2;
    bytes.push_back(value>>8);bytes.push_back(value&255);
    if(inspirair::REGISTERS[slot].words==2) {bytes.push_back(0x12);bytes.push_back(0x34);}
  }
  const auto crc=inspirair::crc16(bytes.data(),bytes.size());bytes.push_back(crc&255);bytes.push_back(crc>>8);return bytes;
}
static void late_response_halts() {
  for(uint32_t delay:{inspirair::RESPONSE_MS,inspirair::RESPONSE_MS+1}) {
    FakeUART p;InspirAIRUSB g;esphome::sensor::Sensor level;esphome::text_sensor::TextSensor status;
    fake_time=0;g.set_uart_parent(&p);g.set_sensor(0,&level);g.set_status(&status);g.setup();
    fake_time=5000000;g.loop();fake_time+=1000;g.loop(); // TX drained; separate response deadline.
    const auto good=response(0);fake_time+=int64_t(delay)*1000;p.receive(good.data(),good.size());g.loop();
    assert(status.state=="halted_restart_required" && !level.has_state());
    fake_time+=900000000;g.loop();assert(p.writes.size()==1 && !level.has_state());g.on_shutdown();
  }
}
static void register_cycle_and_exception() {
  FakeUART p;InspirAIRUSB g;esphome::sensor::Sensor level,temp,software;
  esphome::text_sensor::TextSensor identity;esphome::binary_sensor::BinarySensor available;
  fake_time=0;g.set_uart_parent(&p);g.set_sensor(0,&level);g.set_sensor(4,&temp);g.set_sensor(3,&software);
  g.set_identity(0,&identity);g.set_available(&available);g.setup();
  size_t count=0;
  for(size_t slot:{0,1,2,3,4,5,6,7,0,1,2,3,4,5,7}) {
    fake_time+=5000000;g.loop();const auto expected=inspirair::request(2,slot);
    assert(p.writes.size()==++count && p.writes.back()==std::vector<uint8_t>(expected.begin(),expected.end()));
    fake_time+=1000;g.loop();const auto bytes=response(slot,slot==6);
    p.receive(bytes.data(),bytes.size());g.loop();
    if(slot==4)assert(temp.has_state() && temp.state==-1.0f);
    g.loop();assert(p.writes.size()==count); // No next request before the poll interval.
  }
  assert(level.state==2 && software.state==65535 && identity.state=="0002 1234" && available.state);
  const auto publications=temp.publications;fake_time+=120001000;g.loop();
  assert(!available.state && temp.has_state() && temp.state==-1.0f && temp.publications==publications);
  g.on_shutdown();assert(identity.has_state());
}
int main() {
  late_response_halts();register_cycle_and_exception();
  for(bool timeout:{false,true}) {
    FakeUART p;InspirAIRUSB g;esphome::sensor::Sensor level;esphome::text_sensor::TextSensor status;
    esphome::binary_sensor::BinarySensor mounted,available;
    fake_time=0;g.set_uart_parent(&p);g.set_sensor(0,&level);g.set_status(&status);
    g.set_mounted(&mounted);g.set_available(&available);g.setup();
    fake_time=5000000;g.loop();assert(p.writes.size()==1 && p.writes[0]==std::vector<uint8_t>({2,3,4,0x20,0,1,0x84,0xC3}));
    if(timeout) {p.result=Result::UART_FLUSH_RESULT_TIMEOUT;fake_time=8000000;g.loop();assert(status.state=="halted_restart_required" && mounted.state && !available.state);}
    else {
      fake_time=5001000;g.loop();const uint8_t response[]={2,3,2,0,1,0x3D,0x84};
      for(auto b:response){p.receive(&b,1);g.loop();}
      assert(level.has_state() && level.state==1);
      fake_time=10001000;g.loop();assert(p.writes.size()==2); // Next register only after validated response.
      g.set_link_available(false);g.loop();assert(status.state=="halted_restart_required" && level.has_state());
    }
    g.set_link_available(false);g.loop();assert(!mounted.state);
    const auto count=p.writes.size();g.set_link_available(true);fake_time+=10000000;g.loop();
    assert(p.writes.size()==count && mounted.state && !available.state && status.state=="halted_restart_required");
  }
}
