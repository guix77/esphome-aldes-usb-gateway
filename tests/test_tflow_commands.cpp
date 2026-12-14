// SPDX-License-Identifier: MIT
#include "tflow.h"
#include "fake_uart.h"
#include "fixtures/tflow_reports.h"
#include <cassert>
using namespace esphome::aldes_usb;
using Result=esphome::uart::UARTFlushResult;
struct Number:TFlowNumber {using TFlowNumber::control;};
static void report(FakeUART &p,TFlowUSB &g,float temperature=56,uint8_t mode=1) {
  auto b=tflow_fixtures::PYTHON_EXAMPLE;b[8]=uint8_t((temperature+20)*2);b[6]=mode;
  uint8_t sum=0;for(size_t i=0;i<76;i++)sum+=b[i];b[76]=0U-sum;
  fake_time+=1000;p.receive(b.data(),b.size());g.loop();
}
int main() {
  FakeUART p;TFlowUSB g;Number target,comfort;esphome::sensor::Sensor observed;esphome::text_sensor::TextSensor result;
  g.set_uart_parent(&p);target.set_parent(&g);comfort.set_parent(&g);comfort.set_kind(1);
  g.set_setpoint(&target);g.set_comfort_days(&comfort);g.set_sensor(uint8_t(tflow::Field::SETPOINT),&observed);g.set_last_command(&result);
  g.setup();assert(p.writes.empty());assert(!g.request_temperature(52.5));report(p,g);
  for(float value:{49.5f,65.5f,52.25f,NAN})assert(!g.request_temperature(value));
  p.result=Result::UART_FLUSH_RESULT_TIMEOUT;target.control(52.5);assert(target.state==52.5 && observed.state==56 && p.writes.size()==1);
  report(p,g,52.5);assert(result.state.find("Confirmed")==std::string::npos && !g.request_mode(2));
  p.result=Result::UART_FLUSH_RESULT_SUCCESS;report(p,g,52.5);assert(result.state=="Confirmed by telemetry.");
  comfort.control(254);assert(g.request_mode(3));assert(p.writes.back()[7]==254);report(p,g,52.5,3);
  assert(result.state.find("Duration not confirmed")!=std::string::npos);
  const auto count=p.writes.size();assert(!g.request_days(1,1.5));comfort.control(2);assert(p.writes.size()==count);
  p.result=Result::UART_FLUSH_RESULT_TIMEOUT;assert(g.request_temperature(55));g.set_link_available(false);g.loop();
  g.set_link_available(true);report(p,g);assert(!g.request_temperature(55) && p.writes.size()==count+1);
  // Functional observations survive expiry, even though commands are refused.
  assert(observed.has_state());g.on_shutdown();assert(observed.has_state());
}
