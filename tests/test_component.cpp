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
#include <algorithm>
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
struct Zone : ZoneClimate {
  using ZoneClimate::control; using ZoneClimate::traits;
  void watch(std::function<void(esphome::climate::Climate &)> callback) {state_callback_.add(std::move(callback));}
};
struct Mode : ModeSelect {
  using ModeSelect::control;
  size_t index() const {assert(has_state());return active_index_;}
  void watch(std::function<void(size_t)> callback) {state_callback_.add(std::move(callback));}
};
struct Gateway : AldesUSB {
  const Session &session() const { return session_; }
  size_t waiting() const {size_t n=0;for(auto &s:pending_settings_)n+=s.active;return n;}
  bool waiting(size_t slot) const {return pending_settings_[slot].active;}
  bool reload_limits() {return load_limits_();}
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
  void clock_sample(uint32_t raw, uint32_t at) { observe_clock_(raw, at); }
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
struct Continuous : ContinuousMonitoringSwitch { using ContinuousMonitoringSwitch::write_state; };
struct Fixture {
  FakeUART port;Gateway g;Zone zone;Continuous continuous;
  esphome::text_sensor::TextSensor status,last,message;
  esphome::sensor::Sensor measured;esphome::binary_sensor::BinarySensor mounted,available,writable;
  Fixture(bool recovery=false,bool developer=true,bool raw=false) {
    time_at(0);fake_logs.clear();fake_log_hook=nullptr;fake_nvs_commit_hook=nullptr;
    fake_nvs_open_ok=fake_nvs_commit_ok=true;
    g.set_uart_parent(&port);g.enable_zone(0);g.set_zone_climate(0,&zone);zone.set_parent(&g,0);zone.set_fake_id(101);
    g.set_zone_report_temperature(0,&measured);g.set_developer_mode(developer);g.set_raw_logging(raw);g.set_automatic_recovery(recovery);
    g.set_diagnostic_text(0,&status);g.set_diagnostic_text(2,&last);g.set_last_message(&message);g.set_diagnostic_binary(1,&available);
    g.set_diagnostic_binary(0,&mounted);g.set_diagnostic_binary(2,&writable);
    continuous.set_parent(&g);g.set_continuous_monitoring_switch(&continuous);
    g.setup();assert(!g.failed && port.writes.empty() && !continuous.state);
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
    fake_time+=1000000;f.g.loop(); // Allow the diagnostic publication interval.
    assert(f.mounted.state && !f.available.state && !f.writable.state && f.status.state=="tx_halted_restart_required");
    f.port.result=Result::UART_FLUSH_RESULT_SUCCESS;f.rx(frame(0x21,2400),132000);
    f.g.request_setpoint(0,23);assert(f.port.writes.size()==1); // No late retry or implicit restart.
    f.g.set_link_available(false);time_at(133000);f.g.loop();assert(!f.mounted.state);
    f.g.set_link_available(true);time_at(134000);f.g.loop();assert(f.mounted.state && !f.available.state && !f.writable.state);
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
static void journal_protocol_recovery() {
  for(bool automatic:{false,true}) for(uint8_t phase:{1,2}) {
    reset_storage();{Fixture f;f.g.seed_return(2200,2300,phase);}
    Fixture f(automatic);assert(f.g.journal()==phase);
    uint32_t at=100;
    for(uint8_t page:{0x20,0x25,0x26,0x27,0x28}) {
      const auto count=f.port.writes.size();f.rx(frame(page),at);
      if(!automatic) {
        assert(!f.g.request_ack(0x21)); // No arbitrary navigation during reconciliation.
        assert(f.g.request_ack(page));
      }
      assert(f.port.writes.size()==count+1 && f.port.writes.back()[4]==page+0x20);
      assert(!f.g.request_ack(page)); // The outstanding ACK still owns TX.
      f.g.request_setpoint(0,24);f.g.request_mode(false,2);
      assert(f.g.waiting()==0 && f.port.writes.size()==count+1 && f.g.journal()==phase);
      at+=1000;
    }
    const auto count=f.port.writes.size();
    f.rx(frame(0x21,2300),at);
    assert(!f.g.request_ack(0x21) && f.g.journal()==phase);
    f.g.request_setpoint(0,24);assert(f.g.waiting()==0);
    f.rx(frame(0x21,2300),at+20000);f.rx(frame(0x21,2300),at+40000);
    assert(f.port.writes.size()==count); // Still waiting for 60 s of matching P21.
    f.rx(frame(0x21,2300),at+60000);
    if(phase==1) {
      assert(f.port.writes.size()==count+1 && f.port.writes.back()[13]==(2200&255));
      assert(f.g.journal()==2);
    } else assert(f.port.writes.size()==count && f.g.journal()==2); // Never replay a submitted restore.
    f.rx(frame(0x21,2200),at+61000);assert(f.g.journal()==0);
  }
  // Unsupported pages and transport failures retain their exclusions with a journal.
  reset_storage();{Fixture f;f.g.seed_return(2200,2300);}
  Fixture f(true);f.rx(frame(0x24),100);assert(f.port.writes.empty() && !f.g.request_ack(0x24));
  f.rx(frame(0x25),200);assert(f.port.writes.size()==1);
  f.port.result=Result::UART_FLUSH_RESULT_FAILED;time_at(201);f.g.loop();
  f.rx(frame(0x26),300);assert(f.g.halted() && f.g.journal()==1 && f.port.writes.size()==1 && !f.g.request_ack(0x26));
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
static void old_report_after_tx_drain() {
  using namespace native_cdc_air_timeout;
  for(bool automatic:{false,true}) for(uint32_t start:{41100U,UINT32_MAX-1000U}) {
    reset_storage();Fixture f(automatic);f.stable();
    esphome::text_sensor::TextSensor recovery;f.g.set_diagnostic_text(3,&recovery);
    Frame energy{};energy.size=sizeof(energy_current_capture);
    std::copy_n(energy_current_capture,energy.size,energy.bytes.begin());
    f.rx(energy,start);
    if(!automatic) assert(f.g.request_ack(0x26));
    assert(f.port.writes.size()==1 && f.g.tx_pending());
    f.port.result=Result::UART_FLUSH_RESULT_TIMEOUT;
    time_at(start+100U);f.port.receive(stream,sizeof(stream));f.g.loop();
    assert(f.g.session().active_page==0x26);
    f.port.result=Result::UART_FLUSH_RESULT_SUCCESS;time_at(start+1601U);f.g.loop();
    // Expiry rescues a valid P21, but its bytes were consumed before TX drained.
    assert(f.g.session().active_page==0x21 && f.g.session().report_at==start+100U && f.available.state);
    if(automatic) assert(recovery.state.find("next report: none")!=std::string::npos);
    else assert(f.g.ack_active() && f.g.ack_drained());
    // A genuinely subsequent report can complete the observation in the same ms.
    f.rx(frame(),start+1601U);
    if(automatic) assert(recovery.state.find("next report: 0x21")!=std::string::npos);
    else assert(!f.g.ack_active());
    assert(f.port.writes.size()==1 && !f.g.halted());
  }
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

static Frame energy_report() {
  Frame f{};f.size=sizeof(energy_current_capture);
  std::copy_n(energy_current_capture,f.size,f.bytes.begin());return f;
}
static void target(Frame &f,uint8_t zone,uint16_t value) {
  f.bytes[13+2*zone]=value&255;f.bytes[14+2*zone]=value>>8;seal(f.bytes.data(),f.size);
}
static void byte(Frame &f,size_t offset,uint8_t value) {f.bytes[offset]=value;seal(f.bytes.data(),f.size);}
static void date(Frame &f,size_t offset,uint32_t value) {
  for(size_t i=0;i<4;i++)f.bytes[offset+i]=uint8_t(value>>(8*i));seal(f.bytes.data(),f.size);
}
static void finish_setting(Fixture &f,const Frame &readback,uint32_t at) {
  assert(f.g.session().status==CommandStatus::TX_PENDING);
  time_at(at);f.g.loop();assert(f.g.session().status==CommandStatus::AWAITING_READBACK);
  f.rx(readback,at+1);
}
static void start_energy(Fixture &f) {
  f.g.set_energy_poll_interval(3600000);time_at(41100);f.g.loop();
  assert(f.port.writes.size()==1 && f.port.writes.back()[4]==0x45);
}
static void energy_waiting_settings() {
  reset_storage();Mode air,water;Fixture f;f.g.set_model_aqua(true);
  air.set_parent(&f.g,false);water.set_parent(&f.g,true);
  f.g.set_air_mode(&air);f.g.set_ecs_mode(&water);f.g.enable_zone(1);f.stable();start_energy(f);
  f.g.request_mode(false,5);f.g.request_setpoint(0,25);f.g.request_setpoint(1,23);f.g.request_mode(true,2);
  assert(f.g.waiting()==4 && air.index()==5 && water.index()==2);
  f.rx(energy_report(),41200);assert(f.port.writes.size()==2 && f.g.waiting()==4);
  assert(f.zone.target_temperature==25 && f.zone.remembered()==2200);
  time_at(41300);f.g.loop();assert(f.port.writes.size()==2); // No setting before normal report.
  auto state=frame();f.rx(state,41400);
  assert(f.g.session().command().kind==CommandKind::AIR && f.port.writes.size()==3);
  byte(state,81,5);finish_setting(f,state,41500);
  assert(f.g.session().command().zone==0 && f.g.session().command().value==2500);
  target(state,0,2500);finish_setting(f,state,41600);
  assert(f.g.session().command().zone==1 && f.g.session().command().value==2300);
  target(state,1,2300);finish_setting(f,state,41700);
  assert(f.g.session().command().kind==CommandKind::ECS);
  byte(state,82,2);finish_setting(f,state,41800);
  assert(f.g.waiting()==0 && f.g.session().status==CommandStatus::CONFIRMED && f.port.writes.size()==6);

  reset_storage();Fixture stale;stale.stable();start_energy(stale);stale.g.request_setpoint(0,23);
  stale.rx(energy_report(),41200);time_at(41300);stale.g.loop();
  for(uint32_t at:{60000U,80000U,100101U})stale.rx(energy_report(),at);
  assert(stale.g.waiting()==0 && stale.zone.target_temperature==22);
  stale.rx(frame(),100200);assert(stale.port.writes.size()==2); // Expired source cannot revive an intention.
}
static void waiting_deadlines_and_conflicts() {
  for(uint32_t start:{40100U,UINT32_MAX-30000U}) {
    reset_storage();Fixture f;
    for(uint32_t dt:{40000U,20000U,0U})f.rx(frame(),start-dt);
    f.g.request_setpoint(0,24);time_at(start+1);f.g.request_setpoint(0,23);
    f.port.result=Result::UART_FLUSH_RESULT_TIMEOUT;
    f.rx(frame(),start+20000);f.rx(frame(),start+40000);
    f.port.result=Result::UART_FLUSH_RESULT_SUCCESS;time_at(start+50000);f.g.loop();
    f.rx(frame(),start+60000);f.rx(frame(),start+80000);
    time_at(start+90000);f.g.loop();assert(f.g.waiting()==1);
    time_at(start+90001);f.g.loop();assert(f.g.waiting()==0);
    assert(f.message.state.find("Expired")!=std::string::npos && f.port.writes.size()==1);
    f.rx(frame(0x21,2400),start+90002);assert(f.port.writes.size()==1);
  }
  // Changes are observed individually, even when a later frame restores the baseline.
  for(unsigned change=0;change<4;change++) {
    reset_storage();Fixture f;f.g.enable_zone(1);f.stable();
    f.g.request_setpoint(0,24);f.g.request_setpoint(1,23);
    auto changed=frame();
    if(change<2)target(changed,1,2250);
    else if(change==2)byte(changed,81,5);
    else target(changed,0,2250); // Unrelated zone must not cancel K2.
    time_at(40200);f.port.receive(changed.bytes.data(),changed.size);
    if(change==1) {auto baseline=frame();f.port.receive(baseline.bytes.data(),baseline.size);}
    f.g.loop();assert(f.g.waiting(1)==(change==3));
  }
  reset_storage();Fixture limits;limits.g.enable_zone(1);limits.stable();
  limits.g.request_setpoint(0,24);limits.g.request_setpoint(1,24);limits.g.limits({16,23,22,31});
  finish_setting(limits,frame(0x21,2400),40200);
  assert(limits.g.waiting()==0 && limits.port.writes.size()==1);
  assert(!limits.g.session().pending());
}
struct Date : VacationDateTime {using VacationDateTime::control;};
static void vacation_transactions() {
  setenv("TZ","UTC0",1);tzset();
  // Program/clear replace each other while waiting; only the last atomic intent is sent.
  for(unsigned ending=0;ending<4;ending++) {
    reset_storage();Date departure,ret;esphome::time::RealTimeClock clock;
    ObservedTextSensor actual_departure,actual_return;Fixture f;
    departure.set_parent(&f.g);ret.set_parent(&f.g);
    f.g.set_vacation_departure_draft(&departure);f.g.set_vacation_return_draft(&ret);f.g.set_time_source(&clock);
    f.g.set_vacation_departure(&actual_departure);f.g.set_vacation_return(&actual_return);
    auto state=frame();date(state,77,fat(2026,12,2,12,0,0));
    if(ending>=2) {date(state,5,fat(2026,12,10,10,0,0));date(state,9,fat(2026,12,11,10,0,0));}
    f.rx(state,100);f.rx(state,20100);f.rx(state,40100);
    if(ending) {start_energy(f);f.rx(energy_report(),41200);}
    const auto writes=f.port.writes.size();
    departure.control({2026,12,26,10,0,37});f.g.request_vacation_program();
    assert(f.port.writes.size()==writes); // One date is insufficient.
    ret.control({2026,12,29,10,0,59});
    assert(departure.second==0 && ret.second==0 && f.port.writes.size()==writes);
    assert(actual_departure.has_state()==(ending>=2) && actual_return.has_state()==(ending>=2));
    f.g.request_vacation_program();
    if(ending) {
      assert(f.g.waiting(8));
      if(ending>=2)f.g.request_vacation_clear();
      if(ending==3)f.g.request_vacation_program();
      assert(f.g.waiting()==1);
      if(ending==1)date(state,77,fat(2026,12,27,12,0,0));
      f.rx(state,41300);
      if(ending==1) {
        assert(f.g.waiting()==0 && f.port.writes.size()==writes);
        assert(f.message.state.find("future departure")!=std::string::npos);continue;
      }
    }
    assert(f.g.session().command().kind==(ending==2?CommandKind::VACATION_CLEAR:CommandKind::VACATION_SET));
    const auto &tx=f.port.writes.back();assert(tx.size()==88 && tx[13]==0xFF && tx[81]==0xFF);
    if(ending==2)for(size_t i=5;i<13;i++)assert(tx[i]==0);
    std::copy(tx.begin()+5,tx.begin()+13,state.bytes.begin()+5);seal(state.bytes.data(),state.size);
    f.port.result=Result::UART_FLUSH_RESULT_TIMEOUT;f.rx(state,41400);
    assert(f.g.session().status==CommandStatus::TX_PENDING); // Early matching dates cannot confirm.
    f.port.result=Result::UART_FLUSH_RESULT_SUCCESS;time_at(41500);f.g.loop();
    auto wrong=state;wrong.bytes[5]^=2;seal(wrong.bytes.data(),wrong.size);f.rx(wrong,41600);
    assert(f.g.session().status==CommandStatus::AWAITING_READBACK);
    f.rx(state,41700);assert(f.g.session().status==CommandStatus::CONFIRMED);
    time_at(43000);f.g.loop();
    assert(actual_departure.has_state()==(ending!=2) && actual_return.has_state()==(ending!=2) && f.g.waiting()==0);
  }
}
static void k1_return_safety() {
  // Use fresh P24 K1 rather than the departure P21 value, and persist before writing.
  for(unsigned ending=0;ending<3;ending++) {
    reset_storage();Fixture f;f.stable();assert(f.g.request_acquisition(0x20));
    f.rx(report24(2300),40200);
    if(ending==0)fake_nvs_commit_ok=false;
    time_at(60200);f.g.loop();
    if(ending==0) {
      assert(f.port.writes.size()==1);fake_nvs_commit_ok=true;
      f.rx(frame(0x21,2300),60300);assert(f.port.writes.size()==1);continue;
    }
    assert(f.port.writes.size()==2 && f.g.journal()==1 && fake_nvs_durable.count("return"));
    assert(f.g.session().command().value==2200); // Temporary; original was the fresh 23 C.
    finish_setting(f,frame(0x21,2200),60300);
    if(ending==1) {
      f.rx(frame(0x21,2400),80000);f.rx(frame(0x21,2400),140000);
      assert(f.port.writes.size()==2 && f.g.journal()==0); // Preserve manual intervention.
    } else {
      f.rx(frame(0x21,2200),80301);
      auto bad=frame();bad.bytes[89]^=1;f.rx(bad,90000);
      for(uint32_t at:{100000U,120000U,140000U,159999U})f.rx(frame(0x21,2200),at);
      assert(f.port.writes.size()==2);f.rx(frame(0x21,2200),160000);
      assert(f.port.writes.size()==3 && f.g.session().command().value==2300);
      finish_setting(f,frame(0x21,2300),160100);assert(f.g.journal()==0);
    }
  }
  reset_storage();{Fixture f;f.g.seed_return(2200,2150);}
  {Fixture f;f.stable(2150);f.rx(frame(0x21,2150),60100);
    assert(f.port.writes.size()==1 && f.g.session().command().value==2200);
    finish_setting(f,frame(),60200);assert(f.g.journal()==0);}
  reset_storage();fake_nvs_durable["return"]={255,255,255};
  {Fixture f(true);f.rx(navigation_report(0x20),100);f.rx(frame(),200);f.g.request_setpoint(0,23);
    assert(f.port.writes.empty() && f.status.state=="persistence_error_tx_disabled");}
}


static void optimistic_modes_and_publication() {
  for(bool ecs:{false,true}) for(bool fail:{false,true}) {
    reset_storage();Mode select;Fixture f;f.g.set_model_aqua(true);select.set_parent(&f.g,ecs);
    if(ecs)f.g.set_ecs_mode(&select);else f.g.set_air_mode(&select);
    f.stable();const uint8_t requested=ecs?2:5;f.g.request_mode(ecs,requested);
    assert(select.index()==requested && f.g.session().report.air==1 && f.g.session().report.ecs==1);
    auto state=frame();byte(state,ecs?82:81,0);f.rx(state,40200);
    assert(select.index()==requested); // New actual data does not erase the active intention.
    if(fail) {
      f.g.set_link_available(false);time_at(40300);f.g.loop();
      assert(select.index()==0 && !f.g.session().pending());
      if(!ecs)assert(f.zone.mode==esphome::climate::CLIMATE_MODE_OFF);
    } else {
      byte(state,ecs?82:81,requested);f.rx(state,40300);
      assert(f.g.session().status==CommandStatus::CONFIRMED && select.index()==requested);
      f.rx(frame(),42000);assert(select.index()==1);
    }
  }
  reset_storage();{
    std::vector<float> displayed;
    Fixture f;f.stable();f.g.request_setpoint(0,24);f.g.request_setpoint(0,23);
    f.zone.watch([&](esphome::climate::Climate &zone){displayed.push_back(zone.target_temperature);});
    finish_setting(f,frame(0x21,2400),40200);
    assert(displayed.empty() && f.zone.target_temperature==23 && f.zone.remembered()==2400);
    auto real=frame(0x21,2250);f.rx(real,41000);assert(f.zone.target_temperature==23);
    time_at(101000);f.g.loop();
    assert(f.g.session().status==CommandStatus::UNCONFIRMED && f.zone.target_temperature==22.5f);
    assert(f.zone.remembered()==2250 && f.port.writes.size()==2);
  }
  reset_storage();{
    bool replaced=false;std::vector<size_t> displayed;
    Mode air;Fixture f;air.set_parent(&f.g,false);f.g.set_air_mode(&air);f.stable();
    air.watch([&](size_t value){displayed.push_back(value);});
    f.zone.watch([&](esphome::climate::Climate &){if(!replaced){replaced=true;f.g.request_mode(false,6);}});
    f.g.request_mode(false,5);
    assert(replaced && air.index()==6 && displayed==std::vector<size_t>{6});
    auto state=frame();byte(state,81,5);finish_setting(f,state,40200);
    assert(air.index()==6 && f.g.session().command().value==6);
    byte(state,81,6);finish_setting(f,state,40300);
    assert(air.index()==6 && f.port.writes.size()==2);
  }
}
static void explicit_activation_and_memory() {
  using namespace esphome::climate;
  for(uint8_t air:{1,5}) {
    reset_storage();Fixture f;auto state=frame(0x21,0);byte(state,81,air);
    f.rx(state,100);f.rx(state,20100);f.rx(state,40100);
    ClimateCall call;call.mode=air==1?CLIMATE_MODE_COOL:CLIMATE_MODE_HEAT;call.target=23;
    f.zone.control(call);assert(f.port.writes.empty()); // Global Air determines compatible zone modes.
    call.mode=air==1?CLIMATE_MODE_HEAT:CLIMATE_MODE_COOL;
    call.target=23;f.zone.control(call);
    assert(f.zone.target_temperature==23 && f.zone.remembered()==0 && esphome::fake_preferences.empty());
    target(state,0,2300);finish_setting(f,state,40200);assert(f.zone.remembered()==2300);
    Zone reload,other;reload.set_fake_id(101);other.set_fake_id(102);reload.init_memory();other.init_memory();
    assert(reload.remembered()==2300 && other.remembered()==0);
    other.remember(1900);esphome::fake_preference_save_ok=false;reload.remember(2400);
    esphome::fake_preference_save_ok=true;
    Zone retry;retry.set_fake_id(101);retry.init_memory();assert(retry.remembered()==2300);
    reload.remember(2400);Zone saved,other_saved;saved.set_fake_id(101);other_saved.set_fake_id(102);
    saved.init_memory();other_saved.init_memory();assert(saved.remembered()==2400 && other_saved.remembered()==1900);
  }
}
static void default_activation() {
  using namespace esphome::climate;
  for (uint8_t air : {1, 4, 5, 8}) {
    for (bool restricted : {false, true}) {
      reset_storage();Fixture f;
      if (restricted) f.g.limits({20,24,22,24});
      auto state=frame(0x21,0);byte(state,81,air);
      f.rx(state,100);f.rx(state,20100);f.rx(state,40100);
      assert(f.port.writes.empty() && f.zone.remembered()==0); // No automatic activation.
      ClimateCall call;call.mode=air<5?CLIMATE_MODE_HEAT:CLIMATE_MODE_COOL;
      f.zone.control(call);
      const uint16_t expected=air<5?(restricted?2000:1900):(restricted?2400:2600);
      assert(f.port.writes.size()==1 && f.g.session().command().value==expected);
      assert(f.zone.remembered()==0 && esphome::fake_preferences.empty());
      target(state,0,expected);finish_setting(f,state,40200);
      assert(f.zone.remembered()==expected);
    }
  }
  reset_storage();{
    Fixture f;auto state=frame(0x21,0);byte(state,81,0);
    f.rx(state,100);f.rx(state,20100);f.rx(state,40100);
    ClimateCall call;call.mode=CLIMATE_MODE_HEAT;f.zone.control(call);
    assert(f.port.writes.empty()); // Global Off still blocks individual activation.
  }
  reset_storage();{
    Fixture f;f.stable(0);f.zone.remember(2300);
    ClimateCall call;call.mode=CLIMATE_MODE_HEAT;f.zone.control(call);
    assert(f.g.session().command().value==2300); // Saved target wins over the default.
  }
}
static void persistent_limits() {
  reset_storage();Frame limits{};limits.size=sizeof(capture_22);std::copy_n(capture_22,limits.size,limits.bytes.begin());
  {Fixture f;f.g.set_fallback_limits(17,23,23,30);assert(f.g.reload_limits());
    assert(f.g.temperature_limits()[0]==17);f.rx(limits,100);
    assert(f.g.temperature_limits()[0]==16 && fake_nvs_durable.count("limits"));
    const auto commits=fake_nvs_commits;f.rx(limits,200);assert(fake_nvs_commits==commits);
    auto invalid=limits;byte(invalid,9,255);byte(invalid,10,255);f.rx(invalid,300);
    assert(f.g.temperature_limits()[0]==16 && fake_nvs_commits==commits);
  }
  {Fixture f;assert(f.g.temperature_limits()[0]==16);
    f.g.set_fallback_limits(18,23,23,30);assert(f.g.reload_limits());assert(f.g.temperature_limits()[0]==16);
    const auto commits=fake_nvs_commits;f.rx(limits,100);assert(fake_nvs_commits==commits);
    f.g.set_model_aqua(true);assert(f.g.reload_limits());assert(f.g.temperature_limits()[0]==18);
  }
  reset_storage();fake_nvs_durable["limits"]={1,2,3};
  {Fixture f;f.g.set_fallback_limits(18,23,23,30);assert(f.g.reload_limits());assert(f.g.temperature_limits()[0]==18);}
  reset_storage();{
    Fixture f;fake_nvs_commit_ok=false;f.rx(limits,100);
    assert(f.g.temperature_limits()[0]==16 && !fake_nvs_durable.count("limits"));
    fake_nvs_commit_ok=true;f.rx(limits,200);assert(fake_nvs_durable.count("limits"));
    f.rx(frame(),300);f.g.request_setpoint(0,25);assert(f.port.writes.empty());
    f.g.request_setpoint(0,24);assert(f.port.writes.size()==1);
  }
}
static void acquisition_lifecycle() {
  reset_storage();{
    Fixture f;f.rx(frame(),100);assert(f.g.request_acquisition(0x23));assert(f.port.writes.empty());
    f.rx(frame(),20100);assert(f.port.writes.empty());f.rx(frame(),40100);assert(f.port.writes.size()==1);
    f.rx(frame(0x20),40200);f.rx(frame(),40300);assert(f.g.acquisition()!=0);
    f.rx(frame(),60300);assert(f.port.writes.size()==2);
    f.rx(frame(),80300);assert(f.port.writes.size()==3 && f.port.writes.back()[4]==0x41);
    Frame schedules{};schedules.size=sizeof(capture_23);std::copy_n(capture_23,schedules.size,schedules.bytes.begin());
    f.rx(schedules,80400);f.rx(frame(),80500);
    assert(f.g.acquisition()==0 && f.message.state.find("Acquisition complete")!=std::string::npos);
  }
  for(bool valid:{false,true}) {
    reset_storage();Fixture f;f.rx(frame(),100);assert(f.g.request_acquisition(0x23));
    f.g.request_setpoint(0,valid?23:50);
    assert((f.g.acquisition()==0)==valid && f.port.writes.size()==(valid?1U:0U));
    if(valid)assert(f.port.writes.back()[4]==0x10);
    else {f.g.request_acquisition(0x21);f.rx(frame(),20100);f.rx(frame(),40100);assert(f.port.writes.empty());}
  }
  reset_storage();{
    Fixture f;f.stable();assert(f.g.request_acquisition(0x23));f.rx(frame(0x20),40200);
    time_at(40300);f.g.loop();const auto sent=f.port.writes.size();
    time_at(400100);f.g.loop();assert(f.g.acquisition()==0 && f.port.writes.size()==sent);
    f.rx(frame(),400200);assert(f.port.writes.size()==sent);
  }
}
static void continuous_technical_monitoring() {
  reset_storage();{
    Fixture f;f.continuous.write_state(true);
    assert(f.continuous.state && f.port.writes.empty());
    auto first=frame();time_at(100);f.port.receive(first.bytes.data(),32);f.g.loop();
    assert(f.port.writes.empty());
    time_at(101);f.port.receive(first.bytes.data()+32,first.size-32);f.g.loop();
    assert(f.port.writes.size()==1); // First complete P21, no stabilization.
    f.rx(report24(2200),200);
    f.g.set_link_available(false);time_at(300);f.g.loop();
    assert(f.continuous.state && f.port.writes.size()==1 && f.g.journal()==0);
  }
  for(bool aqua : {false,true}) {
    reset_storage();Fixture f;f.g.set_model_aqua(aqua);f.stable();
    f.continuous.write_state(true);assert(f.continuous.state && f.port.writes.size()==1);
    // More successful cycles than the recovery retry allowance, without normal
    // stabilization or the 60-second cooldown between any of them.
    for(unsigned i=0;i<15;i++) {
      f.rx(report24(2200),40200+i*200);
      const auto sent=f.port.writes.size();
      f.rx(frame(),40300+i*200);
      assert(f.port.writes.size()==sent+1 && f.g.journal()==0);
      assert(!f.g.session().ready(40300+i*200));
    }
    f.rx(report24(2200),43200);
    const auto sent=f.port.writes.size();
    f.continuous.write_state(false);assert(!f.continuous.state);
    // Existing event-driven return: spontaneous P21 ends without a K1 write.
    f.rx(frame(),43300);assert(f.port.writes.size()==sent && f.g.acquisition()==0);
    f.rx(frame(),63300);f.rx(frame(),83300);assert(f.port.writes.size()==sent);
  }
  reset_storage();{
    Fixture f;f.stable();f.continuous.write_state(true);
    // A valid but unwanted response is transient: keep retrying within the
    // existing six-control budget, without requiring three stable P21 reports.
    for(unsigned i=0;i<6;i++) f.rx(frame(),40200+i*100);
    assert(f.continuous.state && f.port.writes.size()==6 && f.g.acquisition()==0);
    for(unsigned i=0;i<20;i++) f.rx(frame(),41000+i*20000);
    assert(f.port.writes.size()==6); // No fresh acquisition budget every loop.
    f.continuous.write_state(false);f.continuous.write_state(true);
    assert(f.port.writes.size()==7); // Explicit opt-in resumes after suspension.
  }
  reset_storage();{
    Fixture f;f.stable();f.g.request_setpoint(0,23);
    f.continuous.write_state(true);assert(f.continuous.state && f.port.writes.size()==1);
    finish_setting(f,frame(0x21,2300),40200);
    assert(f.port.writes.size()==2); // Transaction deferral does not disable mode.
    f.rx(report24(2300),40300);
    f.g.request_acquisition(0x21);assert(!f.continuous.state); // Existing exit button wins.
    f.rx(report24(2300),40400);assert(f.g.journal()!=0); // Existing guarded K1 path.
  }
  reset_storage();{
    Fixture f(false,false);f.stable();f.continuous.write_state(true);
    assert(!f.continuous.state && f.port.writes.empty());
  }
  {Fixture reboot;assert(!reboot.continuous.state && reboot.port.writes.empty());}
}

static void event_driven_technical_return() {
  // Both a monitored acquisition and an independently received P24 can return
  // spontaneously. Repeated button presses must not skip the next-report wait.
  for(bool monitored : {false,true}) {
    reset_storage();Fixture f;f.g.set_model_aqua(true);f.stable();
    if(monitored) assert(f.g.request_acquisition(0x24));
    f.rx(report24(2200),40200);
    const auto sent=f.port.writes.size();
    time_at(55100);assert(f.g.request_acquisition(0x21));
    assert(f.g.request_acquisition(0x21));f.g.loop();
    assert(f.port.writes.size()==sent && f.g.journal()==0);
    // A bad checksum and an incomplete prefix cannot authorize the excursion.
    auto bad=report24(2200);bad.bytes[bad.size-1]^=1;f.rx(bad,56000);
    auto normal=frame();time_at(60118);f.port.receive(normal.bytes.data(),32);f.g.loop();
    assert(f.port.writes.size()==sent && f.g.journal()==0);
    time_at(60119);f.port.receive(normal.bytes.data()+32,normal.size-32);f.g.loop();
    assert(f.port.writes.size()==sent && f.g.journal()==0 && f.g.acquisition()==0);
  }
  // No report means no K1 write, even beyond the former 20-second interval.
  // The existing 90-second deadline and link-loss cancellation remain effective.
  for(bool disconnect : {false,true}) {
    reset_storage();Fixture f;f.stable();f.rx(report24(2200),40200);
    time_at(55100);assert(f.g.request_acquisition(0x21));
    time_at(80000);f.g.loop();assert(f.port.writes.empty() && f.g.acquisition()!=0);
    assert(f.g.request_acquisition(0x21)); // Must not extend the original deadline.
    if(disconnect) f.g.set_link_available(false);
    time_at(disconnect?80001:145100);f.g.loop();
    assert(f.port.writes.empty() && f.g.journal()==0 && f.g.acquisition()==0);
  }
}

static void monitoring_and_manual_ownership() {
  reset_storage();{
    Fixture f;f.stable();assert(f.g.request_acquisition(0x24));f.rx(report24(1600),40200);
    for(uint32_t at=60200;at<=1240200;at+=20000)f.rx(report24(1600),at);
    assert(f.port.writes.size()==1 && f.g.journal()==0 && f.g.acquisition()!=0);
    assert(f.g.request_acquisition(0x21));time_at(1240201);f.g.loop();
    assert(f.port.writes.size()==1 && f.g.journal()==0);
    f.rx(report24(1600),1240250);
    assert(f.port.writes.size()==2 && f.g.session().command().value==1700);
    finish_setting(f,frame(0x21,1700),1240300);
    f.rx(frame(0x21,1700),1260301);f.rx(frame(0x21,1700),1280301);
    assert(f.port.writes.size()==2);f.rx(frame(0x21,1700),1300301);
    assert(f.port.writes.size()==3 && f.g.session().command().value==1600);
    finish_setting(f,frame(0x21,1600),1300400);assert(f.g.journal()==0 && f.g.acquisition()==0);
  }
  reset_storage();{
    Fixture f(true);f.stable();assert(f.g.request_ack(0x25));
    for(uint32_t at=40200;at<3800000;at+=20000)f.rx(navigation_report(0x26),at);
    assert(f.port.writes.size()==1 && f.g.session().recovery_retries==0 && f.status.state=="manual_control");
    f.rx(frame(),3800000);f.rx(frame(),3820000);assert(f.port.writes.size()==1);
    f.rx(frame(),3840000);f.rx(navigation_report(0x20),3860000);
    assert(f.port.writes.size()==2 && f.port.writes.back()[4]==0x40);
  }
}

static void test_clock_out_of_sync() {
  setenv("TZ", "UTC0", 1); tzset();
  reset_storage(); Fixture f(false, false);
  esphome::binary_sensor::BinarySensor diagnostic;
  esphome::time::RealTimeClock source;
  f.g.set_clock_out_of_sync(&diagnostic); f.g.set_time_source(&source);
  assert(!diagnostic.has_state());
  f.rx(frame(), 50); assert(!diagnostic.has_state() && !diagnostic.publications);
  uint32_t raw; assert(encode_fat_datetime({2026, 12, 16, 12, 0, 0}, raw));
  auto report = frame();
  for (unsigned i=0; i<4; i++) report.bytes[77+i] = raw >> (8*i);
  seal(report.bytes.data(), report.size);
  auto local = esphome::ESPTime::from_epoch_local(0);
  local.year=2026; local.month=12; local.day_of_month=16; local.hour=12;
  local.minute=local.second=0; local.recalc_timestamp_local();
  source.timestamp = local.timestamp;
  f.rx(report, 100); assert(diagnostic.has_state() && !diagnostic.state && diagnostic.publications==1);
  f.rx(report, 200); assert(diagnostic.publications==1);
  uint32_t at=300;
  for (int delta : {120, -120, 121, -121, 0}) {
    source.timestamp = local.timestamp + delta;
    f.rx(report, at); at+=100;
    assert(diagnostic.has_state() && diagnostic.state == (std::abs(delta)>120));
  }
  const auto count=diagnostic.publications;
  source.timestamp += 3600;
  time_at(10000); f.g.loop(); // No comparison against the retained PAC clock.
  assert(diagnostic.has_state() && !diagnostic.state && diagnostic.publications==count);
  time_at(60422); f.g.loop(); assert(diagnostic.has_state() && !diagnostic.state);
  f.rx(report, 61000); assert(diagnostic.has_state() && diagnostic.state);
  source.valid=false; time_at(62000); f.g.loop(); assert(diagnostic.has_state() && diagnostic.state);
  f.rx(report, 62500); assert(diagnostic.has_state() && diagnostic.state);
  source.valid=true;
  time_at(63000); f.g.loop(); assert(diagnostic.has_state() && diagnostic.state); // retained
  f.rx(report, 64000); assert(diagnostic.has_state());
  f.rx(frame(), 65000); assert(diagnostic.has_state() && diagnostic.state); // invalid PAC date ignored
  f.rx(report, 66000); assert(diagnostic.has_state());
  f.g.set_link_available(false); time_at(67000); f.g.loop(); assert(diagnostic.has_state() && diagnostic.state);
  const auto retained_count=diagnostic.publications;
  time_at(130000); f.g.clock_sample(raw, 66000); // stale deferred observation
  assert(diagnostic.state && diagnostic.publications==retained_count);
  source.timestamp=local.timestamp+5;
  time_at(135000); f.g.clock_sample(raw, 130000); // receipt-time comparison
  assert(diagnostic.has_state() && !diagnostic.state);
  assert(f.port.writes.empty()); // passive, including outside developer mode
}

int main(){test_clock_out_of_sync();optimistic_modes_and_publication();explicit_activation_and_memory();default_activation();persistent_limits();continuous_technical_monitoring();event_driven_technical_return();acquisition_lifecycle();monitoring_and_manual_ownership();energy_waiting_settings();waiting_deadlines_and_conflicts();vacation_transactions();k1_return_safety();ack_connection_changes();rejected_capture_bounds();fragmented_k1_restoration();ack_before_presentation();immediate_technical_navigation();immediate_navigation_acks();captured_timeout_recovery();old_report_after_tx_drain();commands_and_queue();native_failures();stream_and_retention();recovery_and_acquisition();journal_and_revalidation();journal_protocol_recovery();captured_queue_replay();test_report21_entities();test_ecs_level();test_zone_temperature_steps();test_no_fan_modes();test_raw_report_sensors();test_indoor_fan_speed();test_compressor_frequencies();test_shared_probe_sensors();test_aquaair_valves_and_pressure();test_dhw_heating();test_household_composition();test_unknown_86();test_unknown_words();test_heating_setback();test_installation_id();std::cout<<"PASS T.One UART commands, queue, readback, failure/no replay, retention, recovery and K1 journal\n";}
