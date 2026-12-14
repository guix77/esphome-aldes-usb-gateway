// SPDX-License-Identifier: MIT
#include "tflow.h"
#include "fake_uart.h"
#include "fixtures/tflow_reports.h"
#include <cassert>
using namespace esphome::aldes_usb;
int main() {
  for(size_t chunk=1;chunk<=100;chunk++) {
    FakeUART p;TFlowUSB g;esphome::sensor::Sensor setpoint;esphome::binary_sensor::BinarySensor available;
    g.set_uart_parent(&p);g.set_sensor(uint8_t(tflow::Field::SETPOINT),&setpoint);g.set_available(&available);g.setup();
    const auto &b=tflow_fixtures::PYTHON_EXAMPLE;fake_time=1000000;
    for(size_t i=0;i<b.size();i+=chunk){p.receive(b.data()+i,std::min(chunk,b.size()-i));g.loop();}
    assert(setpoint.has_state() && available.state && p.writes.empty());
    const auto before=setpoint.state;fake_time+=61000000;g.loop();assert(!available.state && setpoint.state==before);
    g.set_link_available(false);g.loop();assert(setpoint.has_state());
  }
}
