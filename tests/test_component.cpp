// SPDX-License-Identifier: Apache-2.0
// Actual T.One adapter on the native UART contract, with captured report bytes.
#include "aldes_usb.h"
#include "fake_uart.h"
#include "../research/captures/usb/native-cdc-framer-timeout-air-2026-12-14.h"
#include "nvs.h"
#include "fixtures/write_readbacks.h"
#include "fixtures/secondary_captures.h"
#include "fixtures/aquaair_ecs_captures.h"
#include "fixtures/queue_captures.h"
#include <cassert>
#include <iostream>
using namespace esphome::aldes_usb;
using namespace esphome::aldes_usb::protocol;
using Result = esphome::uart::UARTFlushResult;
static void time_at(uint32_t ms) { fake_time = int64_t(ms)*1000; }
static Frame frame(uint8_t page=0x21,uint16_t target=2200) {
  Frame f{};f.size=page==0x21?90:41;f.bytes[0]=page==0x21?0xFF:0xFA;f.bytes[1]=0xFD;
  f.bytes[2]=f.size;f.bytes[3]=0xFF;f.bytes[4]=page;f.bytes[f.size-2]=0xFE;
  if(page==0x21) {for(size_t z=0;z<6;z++){f.bytes[13+2*z]=target&255;f.bytes[14+2*z]=target>>8;}f.bytes[81]=1;f.bytes[82]=1;f.bytes[73]=75;}
  seal(f.bytes.data(),f.size);return f;
}
struct Zone : ZoneClimate { using ZoneClimate::control; using ZoneClimate::traits; };
struct Gateway : AldesUSB {
  const Session &session() const { return session_; }
  size_t waiting() const {size_t n=0;for(auto &s:pending_settings_)n+=s.active;return n;}
  uint8_t journal() const {return return_journal_.phase;}
  bool halted() const {return tx_halted_;}
  bool ack_active() const {return ack_active_;}
  bool ack_drained() const {return ack_drained_;}
  bool tx_pending() const {return tx_pending_;}
  void check_rejected(const uint8_t *data,size_t size) {
    const auto count=frame_presentations_.size();
    rejected_callback_(this,data,size,"test rejection");
    assert(frame_presentations_.size()==count+1);
    const auto &event=frame_presentations_.back();
    assert(event.frame.size==std::min(size,event.frame.bytes.size()));
    assert(std::equal(event.frame.bytes.begin(),event.frame.bytes.begin()+event.frame.size,data));
    present_frames_(); // Exercise logging with the stored length as well.
  }
  uint8_t acquisition() const {return acquisition_phase_;}
  bool vary_k1(uint16_t target) {return submit_return_(target,false,uint32_t(fake_time/1000));}
  bool k1_stable() const {return return_stable_valid_;}
  uint32_t k1_stable_since() const {return return_stable_since_;}
  bool seen(uint8_t page) const {return report_seen_[page==0x26?4:page==0x20?0:1];}
  void limits(const std::array<float,4> &v) {observe_limits_(v);}
  void seed_return(uint16_t original,uint16_t temporary,uint8_t phase=1) {
    return_journal_.original=original;return_journal_.temporary=temporary;return_journal_.phase=phase;return_journal_.mode=1;assert(save_return_());
  }
};
struct Fixture {
  FakeUART port;Gateway g;Zone zone;
  esphome::text_sensor::TextSensor status,last,message;
  esphome::sensor::Sensor measured;esphome::binary_sensor::BinarySensor available;
  Fixture(bool recovery=false,bool developer=true,bool raw=false) {
    time_at(0);fake_logs.clear();fake_log_hook=nullptr;fake_nvs_commit_hook=nullptr;
    fake_nvs_open_ok=fake_nvs_commit_ok=true;
    g.set_uart_parent(&port);g.enable_zone(0);g.set_zone_climate(0,&zone);zone.set_parent(&g,0);zone.set_fake_id(101);
    g.set_zone_report_temperature(0,&measured);g.set_developer_mode(developer);g.set_raw_logging(raw);g.set_automatic_recovery(recovery);
    g.set_diagnostic_text(0,&status);g.set_diagnostic_text(2,&last);g.set_last_message(&message);g.set_diagnostic_binary(1,&available);
    g.setup();assert(!g.failed && port.writes.empty());
  }
  ~Fixture(){g.on_shutdown();}
  void rx(const Frame &f,uint32_t at) {time_at(at);port.receive(f.bytes.data(),f.size);g.loop();}
  void stable(uint16_t value=2200) {rx(frame(0x21,value),100);rx(frame(0x21,value),20100);rx(frame(0x21,value),40100);}
};
static FakeUART *commit_port;
static void commit_rx() { auto f=frame(); commit_port->receive(f.bytes.data(),f.size); }
static void reset_storage(){fake_nvs_durable.clear();fake_nvs_staged.clear();esphome::fake_preferences.clear();}
static void commands_and_queue() {
  reset_storage();Fixture f;f.stable();assert(f.status.state=="ready" && f.zone.target_temperature==22);
  for(float v:{22.5f,50.0f,NAN})f.g.request_setpoint(0,v);
  assert(f.port.writes.empty());
  f.g.request_setpoint(0,24);assert(f.port.writes.size()==1 && f.zone.target_temperature==24);
  assert(f.g.session().status==CommandStatus::TX_PENDING);
  f.g.request_setpoint(0,23);assert(f.g.waiting()==1 && f.zone.target_temperature==23);
  // Drain is not confirmation; a nonmatching newer report keeps the transaction.
  f.rx(frame(),40200);assert(f.g.session().status==CommandStatus::AWAITING_READBACK);
  f.rx(frame(0x21,2400),40300);
  assert(f.port.writes.size()==2 && f.g.waiting()==0 && f.g.session().command().value==2300);
  assert(f.zone.target_temperature==23);
  f.rx(frame(0x21,2300),40400);assert(f.g.session().status==CommandStatus::CONFIRMED && f.zone.remembered()==2300);
  // An individual OFF does not change the global mode or remembered target.
  esphome::climate::ClimateCall off;off.mode=esphome::climate::CLIMATE_MODE_OFF;f.zone.control(off);
  assert(f.port.writes.back()[13]==0 && f.port.writes.back()[81]==0xFF);
  f.rx(frame(0x21,0),40500);assert(f.zone.remembered()==2300);
  off.mode=esphome::climate::CLIMATE_MODE_HEAT;f.zone.control(off);
  assert(f.port.writes.back()[13]==(2300&255));f.rx(frame(0x21,2300),40600);
  assert(f.zone.mode==esphome::climate::CLIMATE_MODE_HEAT);
}
static void native_failures() {
  for(auto result:{Result::UART_FLUSH_RESULT_TIMEOUT,Result::UART_FLUSH_RESULT_FAILED,Result::UART_FLUSH_RESULT_ASSUMED_SUCCESS}) {
    reset_storage();Fixture f;f.stable();f.port.result=result;
    f.g.request_setpoint(0,24);f.g.request_setpoint(0,23);
    time_at(result==Result::UART_FLUSH_RESULT_TIMEOUT?130100:40200);f.g.loop();
    assert(f.g.halted() && f.g.waiting()==0 && f.port.writes.size()==1);
    f.port.result=Result::UART_FLUSH_RESULT_SUCCESS;f.rx(frame(0x21,2400),131000);
    f.g.request_setpoint(0,23);assert(f.port.writes.size()==1); // No late retry or implicit restart.
  }
  reset_storage();{Fixture f;f.stable();f.g.request_setpoint(0,24);
    time_at(130099);f.port.flush_hook=[] { fake_time+=1000; };f.g.loop();assert(f.g.halted());}
  reset_storage();{Fixture f;f.stable();f.g.request_setpoint(0,24);f.g.set_link_available(false);f.g.loop();assert(f.g.halted());}
  reset_storage();{Fixture f;f.stable();f.port.drop_write=true;f.g.request_setpoint(0,24);
    f.rx(frame(),40200);assert(f.g.session().status==CommandStatus::AWAITING_READBACK);
    time_at(100201);f.g.loop();assert(f.g.session().status==CommandStatus::UNCONFIRMED && f.zone.target_temperature==22);}
}
static void ack_connection_changes() {
  for(bool drained:{false,true}) for(bool reconnect_before_loop:{false,true}) {
    reset_storage();Fixture f;
    f.rx(frame(),100);assert(f.g.request_ack(0x21));
    if(drained) {time_at(101);f.g.loop();}
    assert(f.g.ack_active() && f.g.ack_drained()==drained && f.g.tx_pending()!=drained);
    assert(!f.g.session().pending()); // ACK state is owned by the adapter.
    f.g.set_link_available(false);
    if(reconnect_before_loop) f.g.set_link_available(true);
    time_at(102);f.g.loop();
    assert(!f.g.ack_active() && f.g.halted());
    f.g.set_link_available(true);
    fake_logs.clear();f.rx(frame(),103);
    for(const auto &line:fake_logs) assert(line.find("observed report")==std::string::npos);
    assert(!f.g.request_ack(0x21) && f.port.writes.size()==1); // No completion or replay on a new link.
  }
}
static void rejected_capture_bounds() {
  reset_storage();Fixture f(false,true,true);
  std::array<uint8_t,2*MAX_FRAME> bytes{};
  for(size_t i=0;i<bytes.size();i++) bytes[i]=uint8_t(i);
  for(size_t size:{size_t(0),size_t(17),MAX_FRAME,MAX_FRAME+1,bytes.size()})
    f.g.check_rejected(bytes.data(),size);

  // An invalid outer frame waits for an incomplete successor crossing its end.
  // Expiry then rejects more bytes than a presentation Frame can hold.
  bytes.fill(0);
  for(size_t offset:{size_t(0),size_t(250)}) {
    bytes[offset]=0xFA;bytes[offset+1]=0xFD;bytes[offset+2]=255;bytes[offset+3]=0xFF;
  }
  time_at(100);f.port.receive(bytes.data(),300);f.g.loop();
  fake_logs.clear();time_at(1601);f.g.loop();
  bool rejected=false;
  for(const auto &line:fake_logs) if(line.find("incomplete frame timeout; captured=255;")!=std::string::npos) rejected=true;
  assert(rejected);
}
static void stream_and_retention() {
  reset_storage();Fixture f;auto state=frame();state.bytes[53]=2;state.bytes[54]=8;seal(state.bytes.data(),state.size);
  for(size_t i=0;i<state.size;i++){time_at(100+i);f.port.receive(state.bytes.data()+i,1);f.g.loop();}
  assert(f.measured.state==20.5f && f.zone.current_temperature==20.5f);
  // A partial stream blocks dispatch, rather than inventing a short-packet boundary.
  time_at(1000);f.port.receive(state.bytes.data(),20);f.g.loop();f.g.request_setpoint(0,24);assert(f.port.writes.empty());
  f.port.receive(state.bytes.data()+20,state.size-20);f.g.loop();assert(f.port.writes.size()==1);
  f.rx(frame(0x21,2400),1100);
  f.rx(frame(0x26),2200);assert(f.measured.has_state() && f.zone.target_temperature==24 && !f.g.session().available(2200));
  f.g.set_link_available(false);time_at(2300);f.g.loop();assert(f.measured.state==20.5f && f.zone.target_temperature==24);
}
static void recovery_and_acquisition() {
  reset_storage();Fixture f(true);f.rx(frame(0x20),100);
  assert(f.port.writes.size()==1 && f.port.writes[0][4]==0x40 && f.g.session().recovery_retries==0);
  time_at(200);f.g.loop();f.rx(frame(0x25),20100);assert(f.port.writes.size()==2 && f.port.writes.back()[4]==0x45);
  // Recovery remains based on fresh observations; never a blind page sequence.
  time_at(20200);f.g.loop();const auto count=f.port.writes.size();time_at(30000);f.g.loop();assert(f.port.writes.size()==count);
  f.rx(frame(),40100);f.rx(frame(),60100);f.rx(frame(),80100);
  assert(f.g.session().ready(80100));f.g.set_energy_poll_interval(3600000);time_at(81100);f.g.loop();
  assert(f.port.writes.back()[4]==0x45);
}
static void journal_and_revalidation() {
  reset_storage();{Fixture f;f.g.seed_return(2200,2300);}
  {Fixture f;assert(f.g.journal()==1);f.stable(2300);assert(f.port.writes.empty());
    f.rx(frame(0x21,2300),60100);assert(f.port.writes.size()==1 && f.port.writes[0][13]==(2200&255));
    f.rx(frame(0x21,2200),60200);assert(f.g.journal()==0);}
  reset_storage();{Fixture f;f.g.seed_return(2200,2300,2);}
  {Fixture f;f.stable(2300);f.rx(frame(0x21,2300),60100);assert(f.port.writes.empty());} // Already submitted restore never replays.
  reset_storage();{Fixture f;f.stable();f.g.limits({16,24,22,31});f.g.request_setpoint(0,25);assert(f.port.writes.empty());}
  reset_storage();{Fixture f;f.g.seed_return(2200,2300);}
  {Fixture f;f.stable(2300);
    // A real restore commits its journal, then must defer when bytes arrived
    // during NVS work. No request may escape before that evidence is processed.
    commit_port=&f.port;fake_nvs_commit_hook=commit_rx;
    f.rx(frame(0x21,2300),60100);assert(f.port.writes.empty());
    fake_nvs_commit_hook=nullptr;time_at(60200);f.g.loop();
    assert(f.port.writes.empty()); // Injected observation was K1=22: preserve it.
  }
}
static void captured_queue_replay() {
  using namespace queue_hardware;
  for(const auto &sequence:sequences) {
    // Energy interruptions are exercised by stream-framing tests: their USB
    // boundary-based historical replay cannot retain the same timing contract.
    if(sequence.energy) continue;
    reset_storage();Fixture f;f.g.enable_zone(1);f.g.enable_zone(2);
    bool fractional=false;
    for(size_t i=0;i<sequence.size;i++) if(sequence.steps[i].op==Op::TARGET && sequence.steps[i].value%100)fractional=true;
    if(fractional) {
      f.stable();for(size_t i=0;i<sequence.size;i++) if(sequence.steps[i].op==Op::TARGET && sequence.steps[i].value%100)
        f.g.request_setpoint(sequence.steps[i].argument,sequence.steps[i].value/100.0f);
      assert(f.port.writes.empty());continue;
    }
    const auto &initial=frames[sequence.steps[0].argument];Frame first{};first.size=initial.size;
    std::copy_n(initial.data,initial.size,first.bytes.begin());f.rx(first,100);f.rx(first,20100);
    f.port.write_hook=[&]{f.port.result=Result::UART_FLUSH_RESULT_TIMEOUT;};
    size_t sent=0;
    for(size_t i=0;i<sequence.size;i++) {
      const auto &step=sequence.steps[i];time_at(40100+step.at);
      if(step.op==Op::TARGET)f.g.request_setpoint(step.argument,step.value/100.0f);
      else if(step.op==Op::AIR)f.g.request_mode(false,uint8_t(step.argument));
      else if(step.op==Op::DONE){f.port.result=Result::UART_FLUSH_RESULT_SUCCESS;f.g.loop();}
      else if(step.op==Op::TX) {
        f.g.loop();assert(sent<f.port.writes.size());const auto &expected=frames[step.argument];
        assert(f.port.writes[sent]==std::vector<uint8_t>(expected.data,expected.data+expected.size));sent++;
      } else {
        const auto &sample=frames[step.argument];f.port.receive(sample.data,sample.size);f.g.loop();
      }
    }
    assert(sent==f.port.writes.size() && !f.g.waiting() && f.g.session().status==CommandStatus::CONFIRMED);
  }
}
static void captured_timeout_recovery() {
  using namespace native_cdc_air_timeout;
  for (bool next_read : {false, true}) {
    reset_storage(); Fixture f; f.stable();
    Frame energy{}; energy.size=sizeof(energy_current_capture);
    std::copy_n(energy_current_capture,energy.size,energy.bytes.begin());
    f.rx(energy,41100);assert(f.g.request_ack(0x26));
    time_at(41200);f.g.loop(); // Local buffers drained, waiting for a report.
    const auto sequence=f.g.session().report_sequence;
    esphome::sensor::Sensor errors;f.g.set_diagnostic_sensor(3,&errors);
    time_at(50000);f.port.receive(stream,sizeof(stream));f.g.loop();
    assert(f.g.session().report_sequence==sequence && f.g.session().active_page==0x26);
    if (next_read) f.rx(frame(0x20),51501);
    else {time_at(51501);f.g.loop();}
    assert(f.g.session().report_sequence==sequence+1 && f.g.session().report_at==50000);
    assert(!f.g.halted() && f.port.writes.size()==1 && errors.state==0);
    if (!next_read) assert(f.g.session().active_page==0x21 && f.available.state);
    assert(f.message.state.find("Connection problem")==std::string::npos);
  }
  // A recovered old matching report must not confirm a later local drain or
  // falsely expire its readback deadline through unsigned time subtraction.
  reset_storage();Fixture f;f.stable();f.g.request_zone_mode(0,esphome::climate::CLIMATE_MODE_OFF);
  f.port.result=Result::UART_FLUSH_RESULT_TIMEOUT;
  time_at(50000);f.port.receive(stream,sizeof(stream));f.g.loop();
  f.port.result=Result::UART_FLUSH_RESULT_SUCCESS;time_at(51501);f.g.loop();
  assert(f.g.session().report_at==50000 && f.g.session().status==CommandStatus::AWAITING_READBACK);
  f.rx(frame(0x21,0),52000);assert(f.g.session().status==CommandStatus::CONFIRMED);
}
static Frame navigation_report(uint8_t page) {
  auto r=frame(page);r.size=page==0x20?41:page==0x27?151:page==0x28?127:175;
  r.bytes[2]=r.size;r.bytes[r.size-2]=0xFE;seal(r.bytes.data(),r.size);return r;
}
static void immediate_navigation_acks() {
  // Startup follows each fully decoded report within one loop, not a 5 s timer.
  reset_storage();{
    Fixture f(true);uint32_t at=100;
    for(uint8_t page:{0x20,0x25,0x26,0x27,0x28}) {
      f.rx(navigation_report(page),at++);
      assert(f.g.session().recovery_retries==0 && f.port.writes.back()[4]==page+0x20);
    }
    assert(f.port.writes.size()==5);
    f.rx(frame(),at);assert(f.port.writes.size()==5);
  }
  // Energy return ACK waits for the entire 175-byte report, with publication deferred until after ACK.
  reset_storage();{
    esphome::sensor::Sensor decoded;Fixture f;f.g.set_secondary_sensor(12,&decoded);
    f.stable();f.g.set_energy_poll_interval(3600000);time_at(41100);f.g.loop();
    assert(f.port.writes.size()==1 && f.port.writes.back()[4]==0x45);
    f.port.write_hook=[&]{assert(f.g.seen(0x26) && !decoded.has_state());};
    time_at(41200);f.port.receive(energy_current_capture,sizeof(energy_current_capture)-1);f.g.loop();
    assert(f.port.writes.size()==1 && !decoded.has_state());
    time_at(41300);f.port.receive(energy_current_capture+sizeof(energy_current_capture)-1,1);f.g.loop();
    assert(f.port.writes.size()==2 && f.port.writes.back()[4]==0x46 && decoded.has_state());
    time_at(41301);f.g.loop();assert(f.port.writes.size()==2); // No blind replay without a new report.
    f.rx(frame(),41400);assert(f.port.writes.size()==2 && f.g.acquisition()==0);
  }
  // A busy native TX and partial/unread RX still prevent fast navigation.
  reset_storage();{
    Fixture f(true);f.rx(navigation_report(0x20),100);f.port.result=Result::UART_FLUSH_RESULT_TIMEOUT;
    f.rx(navigation_report(0x25),200);assert(f.port.writes.size()==1);
    f.port.result=Result::UART_FLUSH_RESULT_SUCCESS;time_at(201);f.g.loop();
    assert(f.port.writes.size()==2 && f.port.writes.back()[4]==0x45);
  }
  // Developer navigation ACKs are exempt; Pong keeps its original five-second gate.
  reset_storage();{
    Fixture f;f.rx(navigation_report(0x20),100);assert(f.g.request_ack(0x20));
    f.rx(navigation_report(0x25),200);assert(f.g.request_ack(0x25));
    assert(f.port.writes.size()==2);
  }
  reset_storage();{
    Fixture f;const uint8_t bytes[]={0xFA,0xFD,7,0xFF,0x4A,0xFE,0xBB};
    Frame ping{};ping.size=sizeof(bytes);std::copy_n(bytes,sizeof(bytes),ping.bytes.begin());
    f.rx(ping,100);assert(f.g.request_ack(0x4A));
    f.rx(ping,200);assert(!f.g.request_ack(0x4A));
    time_at(5099);assert(!f.g.request_ack(0x4A));
    time_at(5100);assert(f.g.request_ack(0x4A));
  }
}
struct WatchedSensor : esphome::sensor::Sensor {
  void watch(std::function<void(float)> callback) {callback_.add(std::move(callback));}
};
static void ack_before_presentation() {
  for(bool raw:{false,true}) {
    reset_storage();{
      WatchedSensor energy;Fixture f(false,true,raw);f.g.set_secondary_sensor(12,&energy);
      f.stable();f.g.set_energy_poll_interval(3600000);time_at(41100);f.g.loop();
      assert(f.port.writes.size()==1);
      energy.watch([&](float){assert(f.port.writes.size()==2);fake_time+=50000;});
      std::function<void()> slow_log;
      slow_log=[&]{assert(f.port.writes.size()==2);fake_time+=50000;fake_log_hook=slow_log;};
      fake_log_hook=slow_log;
      f.port.write_hook=[&]{assert(f.g.seen(0x26) && !energy.has_state() && fake_time==41200000);};
      Frame report{};report.size=sizeof(energy_current_capture);std::copy_n(energy_current_capture,report.size,report.bytes.begin());
      f.rx(report,41200);assert(energy.has_state());fake_log_hook=nullptr;
    }
  }
  // Every received page is retained for presentation, although only the latest
  // fully processed page can authorize the next automatic ACK.
  reset_storage();{
    WatchedSensor top,energy;Fixture f(true,true,true);
    f.g.set_secondary_sensor(0,&top);f.g.set_secondary_sensor(12,&energy);
    f.port.write_hook=[&]{assert(f.g.seen(0x20) && f.g.seen(0x26) && !top.has_state() && !energy.has_state());};
    time_at(100);f.port.receive(capture_20,sizeof(capture_20));f.port.receive(energy_current_capture,sizeof(energy_current_capture));f.g.loop();
    assert(f.port.writes.size()==1 && f.port.writes.back()[4]==0x46 && top.has_state() && energy.has_state());
    assert(top.state==float(le16(capture_20+5)));
  }
  reset_storage();{
    Fixture f(true,true,true);fake_log_hook=[&]{assert(f.port.writes.size()==1);};
    f.rx(navigation_report(0x20),100);fake_log_hook=nullptr;
    assert(f.port.writes.size()==1);
  }
  reset_storage();{
    Fixture f;f.rx(navigation_report(0x20),100);
    fake_log_hook=[&]{assert(f.port.writes.size()==1);};
    assert(f.g.request_ack(0x20));fake_log_hook=nullptr;
  }
  // Later bytes in the same drain can invalidate or supersede an earlier report.
  for(bool corrupt:{false,true}) {
    reset_storage();{
      Fixture f(true,true,true);f.rx(navigation_report(0x20),100);
      auto next=navigation_report(0x25),tail=navigation_report(0x26);
      if(corrupt) tail.bytes[tail.size-1]^=1;
      time_at(200);f.port.receive(next.bytes.data(),next.size);
      f.port.receive(tail.bytes.data(),corrupt?tail.size:10);f.g.loop();
      assert(f.port.writes.size()==1); // Fault/partial guards precede ACK admission.
      if(corrupt) f.rx(navigation_report(0x26),201);
      else {time_at(201);f.port.receive(tail.bytes.data()+10,tail.size-10);f.g.loop();}
      assert(f.port.writes.size()==2 && f.port.writes.back()[4]==0x46);
    }
  }
  // Recovery taking Session ownership must not retain an old optimistic target.
  reset_storage();{
    Fixture f(true,true,true);f.stable();f.g.request_setpoint(0,24);
    time_at(40200);f.g.loop();assert(f.g.session().status==CommandStatus::AWAITING_READBACK);
    auto confirmed=frame(0x21,2400);auto boot=navigation_report(0x20);
    time_at(40300);f.port.receive(confirmed.bytes.data(),confirmed.size);f.port.receive(boot.bytes.data(),boot.size);
    fake_log_hook=[&]{assert(f.port.writes.size()==2);};
    f.g.loop();fake_log_hook=nullptr;
    assert(f.port.writes.size()==2 && f.port.writes.back()[4]==0x40 && f.zone.target_temperature==24);
  }
  // More than one presentation batch preserves raw observations without
  // relaxing the RX guard or issuing multiple navigation commands.
  reset_storage();{
    WatchedSensor top;unsigned publications=0;Fixture f(true,true,true);f.g.set_secondary_sensor(0,&top);
    top.watch([&](float){publications++;});time_at(100);
    for(unsigned i=0;i<70;i++) {
      auto r=navigation_report(0x20);r.bytes[5]=i;seal(r.bytes.data(),r.size);f.port.receive(r.bytes.data(),r.size);
    }
    f.g.loop();assert(publications==70 && top.state==69 && f.port.writes.size()==1);
  }
}
static void complete_poll_tx(Fixture &f,uint32_t at) {time_at(at);f.g.loop();}
#include "component_entities.h"
static void commit_after_navigation() {assert(commit_port->writes.size()==3 && commit_port->writes.back()[4]==0x42);}
static void immediate_technical_navigation() {
  reset_storage();{
    Fixture f;f.stable();assert(f.g.request_acquisition(0x23));
    assert(f.port.writes.size()==1 && f.port.writes.back()[4]==0x41);
    f.rx(frame(0x20),40200);assert(f.port.writes.size()==2 && f.port.writes.back()[4]==0x40);
    commit_port=&f.port;fake_nvs_commit_hook=commit_after_navigation;const auto commits=fake_nvs_commits;
    fake_log_hook=[&]{assert(f.port.writes.size()==3);};
    Frame limits{};limits.size=sizeof(capture_22);std::copy_n(capture_22,limits.size,limits.bytes.begin());
    f.rx(limits,40300);assert(f.port.writes.size()==3 && f.port.writes.back()[4]==0x42);
    assert(fake_nvs_commits>commits);fake_nvs_commit_hook=nullptr;fake_log_hook=nullptr;
    Frame schedules{};schedules.size=sizeof(capture_23);std::copy_n(capture_23,schedules.size,schedules.bytes.begin());
    ObservedTextSensor program;f.g.set_program_schedule(0,&program);
    f.port.write_hook=[&]{assert(!program.has_state());};
    fake_log_hook=[&]{assert(f.port.writes.size()==4);};
    f.rx(schedules,40400);assert(f.port.writes.size()==4 && f.port.writes.back()[4]==0x43 && program.has_state());
    f.port.write_hook=nullptr;fake_log_hook=nullptr;
    f.rx(frame(),40500);assert(f.g.acquisition()==0 && f.port.writes.size()==4);
    for(auto &write:f.port.writes)assert(write.size()==8); // No setting or K1 variation.
  }
  reset_storage();{
    Fixture f;f.stable();assert(f.g.request_acquisition(0x23));
    for(uint32_t i=0;i<5;i++)f.rx(frame(0x20),40200+i);
    assert(f.port.writes.size()==6); // Existing acquisition control budget still applies.
    f.rx(frame(0x20),40205);assert(f.port.writes.size()==6 && f.g.acquisition()==0);
  }
}
static void fragmented_k1_restoration() {
  for(size_t split:{1U,64U,89U}) {
    reset_storage();Fixture f;f.stable(1600);
    f.rx(report24(1600),40200);time_at(40300);assert(f.g.vary_k1(1700));
    assert(f.port.writes.size()==1 && f.g.journal()==1);
    time_at(40400);f.g.loop();
    f.rx(frame(0x21,1700),50000);assert(f.g.session().status==CommandStatus::CONFIRMED);
    assert(f.g.k1_stable() && f.g.k1_stable_since()==50000);
    for(uint32_t at:{70000U,90000U,110000U}) {
      auto report=frame(0x21,1700);
      time_at(at-1);f.port.receive(report.bytes.data(),split);f.g.loop();
      assert(f.g.k1_stable() && f.g.k1_stable_since()==50000 && f.port.writes.size()==1);
      time_at(at);f.port.receive(report.bytes.data()+split,report.size-split);
      if(at==110000) f.port.receive(report.bytes.data(),1); // Mature stability, but RX still partial.
      f.g.loop();
      assert(f.g.k1_stable() && f.g.k1_stable_since()==50000 && f.port.writes.size()==1);
      if(at==110000) {
        time_at(at+1);f.port.receive(report.bytes.data()+1,report.size-1);f.g.loop();
      }
    }
    assert(f.port.writes.size()==2 && f.g.journal()==2 && f.g.session().command().value==1600);
    f.rx(frame(0x21,1600),130000);assert(f.g.session().status==CommandStatus::CONFIRMED && f.g.journal()==0);
    f.rx(frame(0x21,1600),150000);assert(f.port.writes.size()==2);
  }
}
int main(){ack_connection_changes();rejected_capture_bounds();fragmented_k1_restoration();ack_before_presentation();immediate_technical_navigation();immediate_navigation_acks();captured_timeout_recovery();commands_and_queue();native_failures();stream_and_retention();recovery_and_acquisition();journal_and_revalidation();captured_queue_replay();test_report21_entities();test_ecs_level();test_zone_temperature_steps();test_no_fan_modes();test_raw_report_sensors();test_indoor_fan_speed();test_compressor_frequencies();test_shared_probe_sensors();test_aquaair_valves_and_pressure();test_unknown_83();test_unknown_86();test_unknown_words();test_heating_setback();test_installation_id();std::cout<<"PASS T.One UART commands, queue, readback, failure/no replay, retention, recovery and K1 journal\n";}
