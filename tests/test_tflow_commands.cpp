// SPDX-License-Identifier: MIT
#include "tflow.h"
#include "fake_uart.h"
#include "fixtures/tflow_reports.h"
#include <cassert>
using namespace esphome::aldes_usb;
using Result=esphome::uart::UARTFlushResult;
struct Number:TFlowNumber {using TFlowNumber::control;};
struct Mode:TFlowModeSelect {
  using TFlowModeSelect::control;
  size_t index() const {assert(has_state());return active_index_;}
};
static void report(FakeUART &p,TFlowUSB &g,float temperature=56,uint8_t mode=1) {
  auto b=tflow_fixtures::PYTHON_EXAMPLE;b[8]=uint8_t((temperature+20)*2);b[6]=mode;
  uint8_t sum=0;for(size_t i=0;i<76;i++)sum+=b[i];b[76]=0U-sum;
  fake_time+=1000;p.receive(b.data(),b.size());g.loop();
}
static void confirmation_deadline_and_unknowns() {
  for(bool mode_command:{false,true}) for(uint32_t start:{100U,UINT32_MAX-1000U}) {
    FakeUART p;TFlowUSB g;Number target;Mode mode;esphome::text_sensor::TextSensor result;
    fake_time=int64_t(start)*1000;g.set_uart_parent(&p);target.set_parent(&g);mode.set_parent(&g);
    mode.options={"Auto","Boost","Comfort","Vacation"};
    g.set_setpoint(&target);g.set_mode(&mode);g.set_last_command(&result);g.setup();report(p,g);
    if(mode_command)mode.control("Boost");else target.control(60);
    assert(p.writes.size()==1);
    // FF temperature and unknown mode cannot confirm from held observations.
    report(p,g,107.5f,0);
    assert(result.state.find("Confirmed")==std::string::npos && target.state==(mode_command?56:60));
    assert(mode.index()==(mode_command?1U:0U));
    fake_time+=29999000;g.loop();assert(result.state.find("timeout")==std::string::npos);
    fake_time+=1000;g.loop();
    assert(result.state.find("Unconfirmed")!=std::string::npos && target.state==56 && mode.index()==0);
    const auto expired=result.state;
    for(int i=0;i<3;i++)report(p,g,60,2);
    assert(result.state==expired && p.writes.size()==1); // Late match cannot turn timeout into success or replay.
    g.on_shutdown();
  }
}
static void unknown_fields_cannot_confirm_held_values() {
  for(bool mode_command:{false,true}) {
    FakeUART p;TFlowUSB g;esphome::text_sensor::TextSensor result;
    fake_time=0;g.set_uart_parent(&p);g.set_last_command(&result);g.setup();report(p,g);
    p.result=Result::UART_FLUSH_RESULT_TIMEOUT;
    assert(mode_command?g.request_mode(2):g.request_temperature(60));
    report(p,g,60,2);assert(result.state.find("Confirmed")==std::string::npos);
    const auto waiting=result.state;
    // The last real observation matches, but the current report contains neither field.
    p.result=Result::UART_FLUSH_RESULT_SUCCESS;report(p,g,107.5f,0);
    assert(result.state==waiting);
    report(p,g,60,2);assert(result.state.find("Confirmed")==0);g.on_shutdown();
  }
}
static void vacation_mode_and_draft() {
  FakeUART p;TFlowUSB g;Number vacation;Mode mode;esphome::text_sensor::TextSensor result;
  fake_time=0;g.set_uart_parent(&p);vacation.set_parent(&g);vacation.set_kind(2);mode.set_parent(&g);
  mode.options={"Auto","Boost","Comfort","Vacation"};g.set_vacation_days(&vacation);g.set_mode(&mode);g.set_last_command(&result);
  g.setup();assert(vacation.state==2);report(p,g);
  vacation.control(31);assert(p.writes.empty());mode.control("Vacation");
  assert(mode.index()==3 && p.writes.size()==1 && p.writes.back()[5]==4 && p.writes.back()[7]==31);
  vacation.control(2);assert(p.writes.size()==1 && vacation.state==2);
  report(p,g,56,4);assert(result.state.find("Duration not confirmed")!=std::string::npos && vacation.state==2);
  report(p,g,56,5);assert(mode.index()==3); // Unknown raw mode must not invent a select option.
  report(p,g,56,2);assert(mode.index()==1);report(p,g,56,1);assert(mode.index()==0);
  mode.control("garbage");assert(p.writes.size()==1);g.on_shutdown();
}
static void mounted_after_tx_failure() {
  for(auto failure:{Result::UART_FLUSH_RESULT_TIMEOUT,Result::UART_FLUSH_RESULT_FAILED}) {
    FakeUART p;TFlowUSB g;esphome::binary_sensor::BinarySensor mounted,available;
    esphome::text_sensor::TextSensor status;
    fake_time=0;g.set_uart_parent(&p);g.set_mounted(&mounted);g.set_available(&available);g.set_status(&status);g.setup();
    report(p,g);assert(mounted.state && available.state);
    assert(g.request_temperature(60));p.result=failure;
    if(failure==Result::UART_FLUSH_RESULT_TIMEOUT) fake_time+=30000000;
    g.loop();assert(mounted.state && !available.state && status.state=="stopped");
    g.set_link_available(false);g.loop();assert(!mounted.state);
    g.set_link_available(true);g.loop();assert(mounted.state && !available.state && status.state=="stopped");
    assert(!g.request_temperature(60) && p.writes.size()==1);g.on_shutdown();
  }
}
int main() {
  mounted_after_tx_failure();
  confirmation_deadline_and_unknowns();unknown_fields_cannot_confirm_held_values();vacation_mode_and_draft();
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
