// SPDX-License-Identifier: MIT
#include "inspirair.h"
#include "fake_uart.h"
#include <cassert>
using namespace esphome::aldes_usb;
using Result=esphome::uart::UARTFlushResult;
int main() {
  for(bool timeout:{false,true}) {
    FakeUART p;InspirAIRUSB g;esphome::sensor::Sensor level;esphome::text_sensor::TextSensor status;
    fake_time=0;g.set_uart_parent(&p);g.set_sensor(0,&level);g.set_status(&status);g.setup();
    fake_time=5000000;g.loop();assert(p.writes.size()==1 && p.writes[0]==std::vector<uint8_t>({2,3,4,0x20,0,1,0x84,0xC3}));
    if(timeout) {p.result=Result::UART_FLUSH_RESULT_TIMEOUT;fake_time=8000000;g.loop();assert(status.state=="halted_restart_required");}
    else {
      fake_time=5001000;g.loop();const uint8_t response[]={2,3,2,0,1,0x3D,0x84};
      for(auto b:response){p.receive(&b,1);g.loop();}
      assert(level.has_state() && level.state==1);
      fake_time=10001000;g.loop();assert(p.writes.size()==2); // Next register only after validated response.
      g.set_link_available(false);g.loop();assert(status.state=="halted_restart_required" && level.has_state());
    }
    const auto count=p.writes.size();g.set_link_available(true);fake_time+=10000000;g.loop();assert(p.writes.size()==count);
  }
}
