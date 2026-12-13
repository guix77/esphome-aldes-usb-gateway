// SPDX-License-Identifier: Apache-2.0
// Actual ESPHome adapter, state machine and USB driver with fake platform I/O.
#include "aldes_usb.h"
#include "fixtures/write_readbacks.h"
#include "fixtures/secondary_captures.h"
#include "fixtures/aquaair_ecs_captures.h"
#include "fixtures/queue_captures.h"
#include "usb_descriptors.h"
#include "tinyusb.h"
#include "nvs.h"
#include "esp_intr_alloc.h"
#include "soc/periph_defs.h"
#include <algorithm>
#include <cassert>
#include <iostream>
using namespace esphome::aldes_usb;
using namespace esphome::aldes_usb::protocol;
static const usbd_class_driver_t *driver;
static void time_at(uint32_t ms){fake_time=int64_t(ms)*1000;}
static void open_interfaces(){
 driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+9),58);
 driver->open(0,reinterpret_cast<const tusb_desc_interface_t *>(usb::CONFIG_DESCRIPTOR+44),23);
}
static Frame frame(uint8_t page=0x21,uint16_t value=2200){
 Frame f{};f.size=page==0x21?90:41;f.bytes[0]=page==0x21?0xFF:0xFA;f.bytes[1]=0xFD;
 f.bytes[2]=uint8_t(f.size);f.bytes[3]=0xFF;f.bytes[4]=page;f.bytes[f.size-2]=0xFE;
 if(page==0x21){f.bytes[13]=value&255;f.bytes[14]=value>>8;f.bytes[81]=1;f.bytes[82]=1;f.bytes[73]=75;}
 seal(f.bytes.data(),f.size);return f;
}
static void receive(AldesUSB &g,const Frame &f,uint32_t at){
 time_at(at);
 for(size_t off=0;off<f.size;off+=64){
  auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});assert(it!=fake_transfers.rend());
  const auto n=std::min(size_t(64),size_t(f.size)-off);std::memcpy(it->buffer,f.bytes.data()+off,n);driver->xfer_cb(0,1,0,n);
 }
 g.loop();
}
static void stable(AldesUSB &g){receive(g,frame(),100);receive(g,frame(),20100);receive(g,frame(),40100);}
static void deferred(){assert(fake_deferred);auto f=fake_deferred;fake_deferred=nullptr;f(nullptr);}
static size_t in_count(){return std::count_if(fake_transfers.begin(),fake_transfers.end(),[](const FakeTransfer &t){return t.ep==0x81;});}
static void clean(){
 fake_logs.clear();fake_log_hook=nullptr;
 fake_install_result=fake_uninstall_result=ESP_OK;fake_uninstall_delay_ms=0;fake_mount_during_install=false;
 usb::stop();fake_transfers.clear();fake_deferred=nullptr;fake_mounted=true;fake_suspended=false;fake_nvs_durable.clear();fake_nvs_staged.clear();
 fake_nvs_commit_hook=nullptr;fake_nvs_open_ok=fake_nvs_commit_ok=true;time_at(0);
}
struct TestZoneClimate : ZoneClimate {
 using ZoneClimate::control; using ZoneClimate::traits;
 void on_change(std::function<void()> callback) {state_callback_.add([callback](esphome::climate::Climate &){callback();});}
 void track(std::vector<float> &values) {state_callback_.add([&values](esphome::climate::Climate &c){values.push_back(c.target_temperature);});}
};
static bool fixture_aqua = false;
struct Fixture {
 struct Gateway : AldesUSB {const Session &session() const {return session_;}
  uint8_t acquisition() const {return acquisition_phase_;}
  uint8_t journal() const {return return_journal_.phase;}
  bool suspended() const {return acquisition_suspended_;}
  uint32_t interruptions() const {return framer_.resynchronized_frames;}
  bool waiting(uint8_t zone) const {return pending_settings_[zone].active;}
  void limits(const std::array<float,4> &values) {observe_limits_(values);}
  void initial_counters() {const auto s=usb::stats();seen_overflows_=s.overflows;seen_errors_=s.rx_errors+s.rearm_errors;}
  size_t waiting_count() const {size_t n=0;for(const auto &t:pending_settings_)n+=t.active;return n;}
  void seed_legacy_return(uint16_t original,uint16_t temporary,uint8_t phase) {
   return_journal_.original=original;return_journal_.temporary=temporary;return_journal_.phase=phase;return_journal_.mode=1;
   assert(save_return_());
  }
  bool reload_limits() {return load_limits_();}} gateway;
 esphome::sensor::Sensor candidate;TestZoneClimate climate;
 esphome::text_sensor::TextSensor status,last_command,last_message,recovery;esphome::binary_sensor::BinarySensor available;
 Fixture(bool recovery=false,bool developer=true,bool raw=false){
  gateway.set_model_aqua(fixture_aqua);
  gateway.enable_zone(0);gateway.set_zone_climate(0,&climate);climate.set_parent(&gateway,0);
  climate.set_fake_id(101);
  gateway.set_zone_report_temperature(0,&candidate);
  gateway.set_diagnostic_text(0,&status);gateway.set_diagnostic_text(2,&last_command);gateway.set_diagnostic_text(3,&this->recovery);gateway.set_diagnostic_binary(1,&available);
  gateway.set_last_message(&last_message);
  gateway.set_developer_mode(developer);gateway.set_raw_logging(raw);gateway.set_automatic_recovery(recovery);
  gateway.setup();assert(!gateway.failed);open_interfaces();
  // Transport counters are process-lifetime globals; fixtures emulate separate
  // boots without resetting those globals. Losses injected after setup still count.
  gateway.initial_counters();
 }
 ~Fixture(){for(unsigned i=0;i<82;i++)gateway.set_secondary_sensor(i,nullptr);for(unsigned i=0;i<33;i++)gateway.set_raw_sensor(i,0,0,0,nullptr);gateway.on_shutdown();}
};
static void test_startup_and_feedback() {
 clean(); {
  Fixture f;driver->reset(0);open_interfaces();receive(f.gateway,frame(),100);
  assert(f.gateway.session().write_ready(100));
  tinyusb_event_t attached{};attached.id=TINYUSB_EVENT_ATTACHED;fake_config.event_cb(&attached,nullptr);
  driver->reset(0);open_interfaces();receive(f.gateway,frame(),200);assert(!f.gateway.session().write_ready(200));
  receive(f.gateway,frame(),300);assert(!f.gateway.session().write_ready(300));
  receive(f.gateway,frame(),400);assert(f.gateway.session().write_ready(400));
 }
 clean(); {
  Fixture f;assert(f.last_message.state=="Starting. Waiting for connection.");
  receive(f.gateway,frame(),100);assert(f.gateway.session().write_ready(100));
  assert(f.last_message.state=="Connected. Ready.");
  f.gateway.request_setpoint(0,50);assert(f.last_message.state=="Thermostat K1: Not sent. Choose a valid temperature.");
  receive(f.gateway,frame(),200);assert(f.last_message.state=="Thermostat K1: Not sent. Choose a valid temperature.");
  f.gateway.request_setpoint(0,24);assert(f.last_message.state=="Thermostat K1: Request accepted. Waiting for delivery.");
  f.gateway.request_setpoint(0,23);assert(f.gateway.waiting(0) && f.last_message.state.find("23.0 C queued")!=std::string::npos);
  f.gateway.request_setpoint(0,24);assert(!f.gateway.waiting(0)); // latest intention already in progress
  deferred();time_at(300);driver->xfer_cb(0,0x81,0,88);f.gateway.loop();assert(f.last_message.state=="Thermostat K1: Sent. Waiting for confirmation.");
  receive(f.gateway,frame(0x21,2400),400);assert(f.last_message.state=="Thermostat K1: Change confirmed.");
  receive(f.gateway,frame(0x21,2400),500);assert(f.last_message.state=="Thermostat K1: Change confirmed.");
  auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,600);
  assert(f.last_message.state=="Connection problem. Waiting for recovery checks.");
  receive(f.gateway,frame(),700);assert(f.last_message.state=="Connection recovering: 1 of 3 checks complete.");
  receive(f.gateway,frame(),800);assert(f.last_message.state=="Connection recovering: 2 of 3 checks complete.");
  receive(f.gateway,frame(),900);assert(f.last_message.state=="Connection restored. Ready to try again.");
  receive(f.gateway,frame(),1000);assert(f.last_message.state=="Connection restored. Ready to try again.");
 }
 clean(); {
  Fixture f;receive(f.gateway,frame(),100);f.gateway.request_setpoint(0,24);deferred();
  time_at(200);driver->xfer_cb(0,0x81,0,88);f.gateway.loop();time_at(60200);f.gateway.loop();
  assert(f.last_message.state=="Thermostat K1: Sent but not confirmed. Check settings before retrying.");
 }
 clean(); {
  Fixture f;receive(f.gateway,frame(),100);f.gateway.request_setpoint(0,24);deferred();
  time_at(200);driver->xfer_cb(0,0x81,1,0);f.gateway.loop();
  assert(f.last_message.state=="Thermostat K1: Delivery uncertain. Check settings before retrying.");
 }
}
struct TestModeSelect : ModeSelect {
 using ModeSelect::control;
 void track(std::vector<size_t> &values) {state_callback_.add([&values](size_t i){values.push_back(i);});}
 size_t index() const {assert(has_state());return active_index_;}
};
static void test_individual_off() {
 esphome::fake_preferences.clear();clean(); {
  Fixture f(false);stable(f.gateway);assert(f.climate.remembered()==2200);
  assert(f.climate.traits().supports_mode(esphome::climate::CLIMATE_MODE_OFF));
  assert(f.climate.traits().supports_mode(esphome::climate::CLIMATE_MODE_HEAT));
  assert(f.climate.traits().supports_mode(esphome::climate::CLIMATE_MODE_COOL));
  esphome::climate::ClimateCall call;call.mode=esphome::climate::CLIMATE_MODE_OFF;
  f.climate.control(call);assert(fake_deferred && f.climate.mode==esphome::climate::CLIMATE_MODE_OFF && f.climate.target_temperature==22);
  assert(f.climate.remembered()==2200);deferred();assert(fake_transfers.back().buffer[13]==0 && fake_transfers.back().buffer[14]==0);
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();
  receive(f.gateway,frame(),40300);assert(f.gateway.session().pending() && f.climate.remembered()==2200);
  receive(f.gateway,frame(0x21,0),40400);assert(!f.gateway.session().pending() && f.climate.mode==esphome::climate::CLIMATE_MODE_OFF);
  auto count=in_count();f.climate.control(call);assert(in_count()==count && !fake_deferred);
  call.mode=esphome::climate::CLIMATE_MODE_COOL;f.climate.control(call);assert(!fake_deferred);
  call.mode=esphome::climate::CLIMATE_MODE_HEAT;call.target.reset();f.climate.control(call);assert(fake_deferred && f.climate.mode==esphome::climate::CLIMATE_MODE_HEAT);
  deferred();driver->xfer_cb(0,0x81,0,88);time_at(40500);f.gateway.loop();
  receive(f.gateway,frame(0x21,2200),40600);assert(f.gateway.session().status==CommandStatus::CONFIRMED);
  receive(f.gateway,frame(0x21,2350),41000);assert(f.climate.remembered()==2350);
  receive(f.gateway,frame(0x21,0),42000);assert(f.climate.mode==esphome::climate::CLIMATE_MODE_OFF && f.climate.target_temperature==23.5f);
  auto global=frame(0x21,0);global.bytes[81]=5;seal(global.bytes.data(),global.size);
  receive(f.gateway,global,42100);assert(f.climate.mode==esphome::climate::CLIMATE_MODE_OFF && !fake_deferred);
  global.bytes[81]=0;seal(global.bytes.data(),global.size);receive(f.gateway,global,42200);
  call.mode=esphome::climate::CLIMATE_MODE_HEAT;f.climate.control(call);assert(!fake_deferred);
  auto invalid=frame(0x21,0xFFFF);receive(f.gateway,invalid,42300);time_at(43400);f.gateway.loop();assert(f.climate.has_state() && f.climate.remembered()==2350);
 }
 clean(); {
  Fixture f(false);assert(f.climate.remembered()==2350);
  receive(f.gateway,frame(0x21,0),100);receive(f.gateway,frame(0x21,0),20100);receive(f.gateway,frame(0x21,0),40100);
  assert(f.climate.mode==esphome::climate::CLIMATE_MODE_OFF && f.climate.target_temperature==23.5f && !fake_deferred);
  esphome::climate::ClimateCall call;call.mode=esphome::climate::CLIMATE_MODE_HEAT;f.climate.control(call);assert(!fake_deferred); // fractional remembered target is not replayed
  f.gateway.request_setpoint(0,23);assert(fake_deferred);
 }
 esphome::fake_preferences.clear();clean(); {
  Fixture f(false);receive(f.gateway,frame(0x21,0),100);receive(f.gateway,frame(0x21,0),20100);receive(f.gateway,frame(0x21,0),40100);
  esphome::climate::ClimateCall call;call.mode=esphome::climate::CLIMATE_MODE_HEAT;f.climate.control(call);assert(!fake_deferred && std::isnan(f.climate.target_temperature));
 }
 esphome::fake_preferences.clear();clean(); {
  Fixture f(false);stable(f.gateway);esphome::climate::ClimateCall call;call.mode=esphome::climate::CLIMATE_MODE_OFF;
  f.climate.control(call);deferred();time_at(40200);driver->xfer_cb(0,0x81,0,88);f.gateway.loop();
  receive(f.gateway,frame(0x21,2250),100100);assert(f.climate.remembered()==2200 && f.gateway.session().pending());
  time_at(100200);f.gateway.loop();assert(f.gateway.session().status==CommandStatus::UNCONFIRMED);
  assert(f.climate.remembered()==2250 && f.climate.mode==esphome::climate::CLIMATE_MODE_HEAT && f.climate.target_temperature==22.5f);
  assert(!fake_deferred);
 }
 esphome::fake_preferences.clear(); {
  TestZoneClimate a,b;a.set_fake_id(11);b.set_fake_id(12);a.init_memory();b.init_memory();a.remember(1800);b.remember(2300);
  TestZoneClimate reload_a,reload_b;reload_a.set_fake_id(11);reload_b.set_fake_id(12);reload_a.init_memory();reload_b.init_memory();
  assert(reload_a.remembered()==1800 && reload_b.remembered()==2300);
  esphome::fake_preference_save_ok=false;reload_a.remember(1900);esphome::fake_preference_save_ok=true;
  TestZoneClimate failed;failed.set_fake_id(11);failed.init_memory();assert(failed.remembered()==1800);
  reload_a.remember(1900);TestZoneClimate retried;retried.set_fake_id(11);retried.init_memory();assert(retried.remembered()==1900);
  esphome::fake_preferences[11^0xA1248F31U]={1,2,3,4};TestZoneClimate corrupt;corrupt.set_fake_id(11);corrupt.init_memory();assert(corrupt.remembered()==0);
 }
}
static void test_individual_mode_compatibility() {
 for (uint8_t air=0;air<=8;air++) for (bool off : {false,true}) {
  esphome::fake_preferences.clear();clean(); {
   Fixture f;stable(f.gateway);assert(f.climate.remembered()==2200);
   auto current=frame(0x21,off?0:2200);current.bytes[81]=air;
   current.bytes[15]=0x08;current.bytes[16]=0x07;seal(current.bytes.data(),current.size);
   receive(f.gateway,current,41000);
   const auto other=f.gateway.session().report.setpoints[1];
   esphome::climate::ClimateCall call;
   call.mode=air>=5?esphome::climate::CLIMATE_MODE_HEAT:esphome::climate::CLIMATE_MODE_COOL;
   f.climate.control(call);assert(!fake_deferred && f.gateway.session().report.air==air && f.gateway.session().report.setpoints[1]==other);
   if (air==0) {call.mode=esphome::climate::CLIMATE_MODE_HEAT;f.climate.control(call);assert(!fake_deferred);}
   else {
    call.mode=air<5?esphome::climate::CLIMATE_MODE_HEAT:esphome::climate::CLIMATE_MODE_COOL;
    f.climate.control(call);assert(bool(fake_deferred)==off);
    if (off) {deferred();assert(fake_transfers.back().buffer[81]==0xFF && fake_transfers.back().buffer[15]==0xFF && fake_transfers.back().buffer[16]==0xFF);}
   }
  }
 }
}
static void test_optimistic_controls() {
 for(uint8_t zone=0;zone<6;zone++) {
  clean(); {
   Fixture f;ZoneClimate extra;ZoneClimate *climate=zone==0?&f.climate:&extra;
   f.gateway.enable_zone(zone);f.gateway.set_zone_climate(zone,climate);climate->set_parent(&f.gateway,zone);
   auto initial=frame();initial.bytes[13+2*zone]=0x98;initial.bytes[14+2*zone]=0x08;seal(initial.bytes.data(),initial.size);
   receive(f.gateway,initial,100);receive(f.gateway,initial,20100);receive(f.gateway,initial,40100);f.gateway.request_setpoint(zone,24);
   assert(climate->target_temperature==24 && f.gateway.session().status==CommandStatus::USB_PENDING);
   assert(f.gateway.session().report.setpoints[zone]==2200);
   deferred();auto early=frame();early.bytes[13+2*zone]=0x60;early.bytes[14+2*zone]=0x09;
   seal(early.bytes.data(),early.size);receive(f.gateway,early,42000);
   assert(climate->target_temperature==24 && f.gateway.session().status==CommandStatus::USB_PENDING);
   f.gateway.request_setpoint(zone,23);f.gateway.request_setpoint(zone,50);
   assert(climate->target_temperature==23 && !fake_deferred);
   driver->xfer_cb(0,0x81,0,88);time_at(42100);f.gateway.loop();
   auto mismatch=frame();mismatch.bytes[13+2*zone]=0xCA;mismatch.bytes[14+2*zone]=0x08; // 22.5 C
   seal(mismatch.bytes.data(),mismatch.size);receive(f.gateway,mismatch,43000);
   assert(climate->target_temperature==24 && f.gateway.session().report.setpoints[zone]==2250);
   assert(f.gateway.session().status==CommandStatus::AWAITING_READBACK);
   auto damaged=mismatch;damaged.bytes[89]^=1;receive(f.gateway,damaged,44000);
   time_at(45000);f.gateway.loop();assert(climate->target_temperature==24 && !f.available.state);
   auto matching=mismatch;matching.bytes[13+2*zone]=0x60;matching.bytes[14+2*zone]=0x09;
   seal(matching.bytes.data(),matching.size);receive(f.gateway,matching,45100);
   assert(climate->target_temperature==24 && f.gateway.session().status==CommandStatus::CONFIRMED);
   receive(f.gateway,mismatch,47000);assert(climate->target_temperature==22.5f);
  }
 }
 for(bool ecs : {false,true}) {
  clean(); {
   TestModeSelect air,water;Fixture f;
   air.options={"0","1","2","3","4","5","6","7","8"};water.options={"0","1","2"};
   air.set_parent(&f.gateway,false);water.set_parent(&f.gateway,true);
   f.gateway.set_air_mode(&air);f.gateway.set_ecs_mode(&water);f.gateway.set_model_aqua(true);stable(f.gateway);
   TestModeSelect &select=ecs?water:air;const uint8_t requested=ecs?2:5;
   select.control(std::to_string(requested));
   assert(select.index()==requested && f.gateway.session().report.air==1 && f.gateway.session().report.ecs==1);
   assert(f.climate.mode==(ecs?esphome::climate::CLIMATE_MODE_HEAT:esphome::climate::CLIMATE_MODE_COOL));
   deferred();receive(f.gateway,frame(),42000);assert(select.index()==requested);
   driver->xfer_cb(0,0x81,0,88);time_at(42100);f.gateway.loop();
   receive(f.gateway,frame(),43000);assert(select.index()==requested);
   auto matching=frame();matching.bytes[ecs?82:81]=requested;seal(matching.bytes.data(),matching.size);
   receive(f.gateway,matching,43100);assert(select.index()==requested && f.gateway.session().status==CommandStatus::CONFIRMED);
   receive(f.gateway,frame(),45000);assert(select.index()==1 && f.climate.mode==esphome::climate::CLIMATE_MODE_HEAT);
  }
 }
}
static void test_optimistic_rollback() {
 // Failure, cancellation, both deadlines, and framing faults preserve the latest
 // actual value for rollback, which remains in the native entity after expiry.
 for(unsigned failure=0;failure<8;failure++) {
  clean(); {
   Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
   receive(f.gateway,frame(0x21,2250),42000);
   if(failure==0 || failure==1) {
    driver->xfer_cb(0,0x81,0,88);time_at(42100);f.gateway.loop();
    if(failure==0) receive(f.gateway,frame(0x21,2300),44000);
    else {auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,44000);}
    time_at(104001);f.gateway.loop(); // readback timeout, real report is now stale/invalid
    assert(f.gateway.session().status==CommandStatus::UNCONFIRMED);
   } else if(failure==2) {time_at(130100);f.gateway.loop();}
   else if(failure==3) {fake_suspended=true;time_at(42100);f.gateway.loop();fake_suspended=false;}
   else if(failure==4) {time_at(42100);f.gateway.on_shutdown();}
   else if(failure==5) {auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,42100);}
   else if(failure==6) {driver->xfer_cb(0,0x81,1,0);time_at(42100);f.gateway.loop();}
   else {
    auto missing=frame(0x21,0xFFFF);missing.bytes[81]=0xFF;seal(missing.bytes.data(),missing.size);
    receive(f.gateway,missing,43000);assert(f.climate.target_temperature==24);
    fake_suspended=true;time_at(43100);f.gateway.loop();fake_suspended=false;
   }
   assert(f.climate.target_temperature==(failure==0?23:22.5f));
   assert(!f.gateway.session().pending() && in_count()==1 && !fake_deferred);
   if(failure!=4) {time_at(uint32_t(fake_time/1000)+1000);f.gateway.loop();assert(f.climate.has_state());}
  }
 }
 for(bool ecs : {false,true}) {
  clean(); {
   Fixture f;TestModeSelect select;select.set_parent(&f.gateway,ecs);
   f.gateway.set_model_aqua(true);if(ecs)f.gateway.set_ecs_mode(&select);else f.gateway.set_air_mode(&select);
   stable(f.gateway);f.gateway.request_mode(ecs,ecs?2:5);assert(select.index()==(ecs?2:5));deferred();
   auto real=frame();real.bytes[ecs?82:81]=0;seal(real.bytes.data(),real.size);receive(f.gateway,real,42000);
   fake_suspended=true;time_at(42100);f.gateway.loop();fake_suspended=false;
   assert(select.index()==0 && !f.gateway.session().available(42100));
   if(!ecs)assert(f.climate.mode==esphome::climate::CLIMATE_MODE_OFF);
   time_at(43100);f.gateway.loop();assert(select.has_state());
  }
 }
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);assert(f.climate.target_temperature==24);
  fake_claim=false;deferred();fake_claim=true;time_at(40200);f.gateway.loop();
  assert(f.climate.target_temperature==22 && f.gateway.session().status==CommandStatus::DELIVERY_UNKNOWN);
 }
 clean(); {
  esphome::sensor::Sensor external;external.publish_state(19);
  Fixture f;f.gateway.set_zone_temperature_sensor(0,&external);stable(f.gateway);
  f.gateway.request_setpoint(0,24);deferred();
  external.publish_state(20);time_at(100101);f.gateway.loop(); // observations stale, USB still pending
  assert(f.climate.target_temperature==24 && f.climate.current_temperature==20);
  assert(!f.gateway.session().available(100101) && f.gateway.session().status==CommandStatus::USB_PENDING);
  f.gateway.on_shutdown();assert(f.climate.target_temperature==22);
 }
}
static std::string rejected_reason;
static std::vector<uint8_t> rejected_bytes;
static void rejection(void *,const uint8_t *p,size_t n,const char *reason){rejected_reason=reason;rejected_bytes.assign(p,p+n);}
static void test_rejections(){
 Framer parser;parser.set_rejected_callback(rejection);
 auto packet=frame();packet.bytes[30]^=1;
 parser.feed_packet(packet.bytes.data(),64,0);parser.feed_packet(packet.bytes.data()+64,26,1);
 assert(rejected_reason=="checksum mismatch" && rejected_bytes.size()==90 && rejected_bytes[30]==packet.bytes[30]);
 parser.feed_packet(packet.bytes.data(),10,2);assert(rejected_reason=="incomplete frame at USB transfer boundary");
 parser.feed_packet(packet.bytes.data(),64,3);parser.expire(1504);assert(rejected_reason=="incomplete frame timeout");
}
static uint32_t fat(unsigned y,unsigned m,unsigned d,unsigned h,unsigned min,unsigned sec){return ((y-1980)<<25)|(m<<21)|(d<<16)|(h<<11)|(min<<5)|(sec/2);}
static void test_report21_entities(){
 clean();{
  Fixture f;ObservedTextSensor clock,departure,return_date;esphome::sensor::Sensor level;ModeSelect ecs;esphome::time::RealTimeClock source;
  ecs.options={"Off","On","Boost"};f.gateway.set_ecs_mode(&ecs);f.gateway.set_ecs_level(&level);
  f.gateway.set_vacation_departure(&departure);f.gateway.set_vacation_return(&return_date);f.gateway.set_time_source(&source);f.gateway.set_pac_clock(&clock);
  auto report=frame();auto stamp=fat(2026,11,26,12,34,56);
  for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  auto depart=fat(2026,7,10,12,0,0),ret=fat(2026,11,26,12,0,0);
  for(unsigned i=0;i<4;i++){report.bytes[5+i]=depart>>(8*i);report.bytes[9+i]=ret>>(8*i);}
  report.bytes[82]=2;report.bytes[73]=24;seal(report.bytes.data(),report.size);
  source.valid=false;receive(f.gateway,report,50);
  assert(!clock.has_state() && !departure.has_state() && !return_date.has_state());
  source.valid=true;
  setenv("TZ","UTC0",1);tzset();receive(f.gateway,report,1100);
  assert(departure.state=="2026-07-10T12:00:00Z" && return_date.state=="2026-11-26T12:00:00Z");
  assert(clock.state=="2026-11-26T12:34:56Z" && level.state==1 && ecs.has_state());
  const auto clock_count=clock.publications,climate_count=f.climate.publications,departure_count=departure.publications;
  receive(f.gateway,report,2200);assert(clock.publications==clock_count && f.climate.publications==climate_count && departure.publications==departure_count);
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);tzset();receive(f.gateway,report,3300);
  assert(clock.state=="2026-11-26T11:34:56Z");
  assert(departure.state=="2026-07-10T10:00:00Z" && return_date.state=="2026-11-26T11:00:00Z");
  stamp=fat(2026,7,1,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);receive(f.gateway,report,4400);assert(clock.state=="2026-07-01T10:00:00Z");
  stamp=fat(2026,3,29,2,30,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);receive(f.gateway,report,5500);assert(clock.has_state() && clock.state=="2026-07-01T10:00:00Z");
  const auto invalid_date=fat(2025,2,29,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[5+i]=invalid_date>>(8*i);
  report.bytes[82]=3;report.bytes[73]=101;for(unsigned i=77;i<81;i++)report.bytes[i]=0;
  seal(report.bytes.data(),report.size);receive(f.gateway,report,6600);
  assert(clock.has_state() && ecs.has_state() && level.has_state() && departure.has_state() && return_date.has_state() && f.available.state);
  for(unsigned i=5;i<13;i++)report.bytes[i]=0;seal(report.bytes.data(),report.size);
  receive(f.gateway,report,7700);assert(!departure.has_state() && !return_date.has_state());
  time_at(69000);f.gateway.loop();assert(clock.has_state() && !departure.has_state() && !return_date.has_state() && !f.available.state);
  setenv("TZ","UTC0",1);tzset();
 }
 clean();
}
static void test_native_functional_retention() {
 for(bool aqua:{false,true}) {
  clean();Fixture f;TestModeSelect air,water;ObservedTextSensor clock;
  esphome::time::RealTimeClock source;
  f.gateway.set_model_aqua(aqua);air.set_parent(&f.gateway,false);water.set_parent(&f.gateway,true);
  air.options={"Off","Heating comfort","Heating eco"};water.options={"Off","On","Boost"};
  f.gateway.set_air_mode(&air);if(aqua)f.gateway.set_ecs_mode(&water);
  f.gateway.set_time_source(&source);f.gateway.set_pac_clock(&clock);
  assert(!f.climate.has_state() && !air.has_state() && !water.has_state() && !clock.has_state());
  auto r=frame();r.bytes[53]=2;r.bytes[54]=8; // 20.5 C
  const auto stamp=fat(2026,12,12,12,0,0);
  for(unsigned i=0;i<4;i++)r.bytes[77+i]=stamp>>(8*i);
  seal(r.bytes.data(),r.size);receive(f.gateway,r,100);
  const auto climate_count=f.climate.publications,air_count=air.publications,clock_count=clock.publications;
  const auto clock_value=clock.state;
  receive(f.gateway,frame(0x20),1200);time_at(102001);f.gateway.loop();
  assert(f.climate.has_state() && f.climate.target_temperature==22 && f.climate.current_temperature==20.5f);
  assert(air.has_state() && air.index()==1 && (!aqua || (water.has_state() && water.index()==1)));
  assert(clock.state==clock_value && clock.has_state());
  assert(f.climate.publications==climate_count && air.publications==air_count && clock.publications==clock_count);
  assert(!f.available.state && !f.gateway.session().write_ready(102001));
  f.gateway.request_setpoint(0,23);air.control("Heating eco");
  assert(!fake_deferred && !f.gateway.waiting_count() && in_count()==0 && f.climate.target_temperature==22);
  // New invalid fields cannot replace the last valid display or renew its timestamp.
  auto missing=r;missing.bytes[13]=missing.bytes[14]=0xFF;missing.bytes[81]=missing.bytes[82]=0xFF;
  missing.bytes[53]=missing.bytes[54]=0;for(unsigned i=77;i<81;i++)missing.bytes[i]=0;
  seal(missing.bytes.data(),missing.size);receive(f.gateway,missing,103100);
  assert(f.climate.publications==climate_count && air.publications==air_count && clock.publications==clock_count);
  assert(f.climate.target_temperature==22 && f.climate.current_temperature==20.5f);
  // Real observations update the display; holding it never changes command evidence.
  r.bytes[13]=0xFC;r.bytes[14]=8;r.bytes[53]=0x34;seal(r.bytes.data(),r.size);receive(f.gateway,r,104200);
  assert(f.climate.target_temperature==23 && f.climate.current_temperature==21);
  f.gateway.on_shutdown();assert(f.climate.has_state() && air.has_state() && clock.has_state());
 }
}
static void test_ecs_level() {
 clean(); {
  Fixture f;esphome::sensor::Sensor level;f.gateway.set_model_aqua(true);f.gateway.set_ecs_level(&level);
  auto report=frame();
  auto observe=[&](uint8_t raw) {
   report.bytes[73]=raw;seal(report.bytes.data(),report.size);
   receive(f.gateway,report,uint32_t(fake_time/1000)+1100);
   assert(f.gateway.session().report.ecs_level==raw); // Protocol observations stay raw.
  };
  observe(0);observe(255);assert(!level.has_state());
  const uint8_t codes[]={24,25,50,75,100};
  for(unsigned i=0;i<5;i++) {
   observe(codes[i]);assert(level.has_state() && level.state==i+1);
   const auto count=level.publications;
   observe(codes[i]);assert(level.publications==count);
  }
  const auto count=level.publications;
  for(unsigned raw=0;raw<256;raw++) {
   if(std::find(std::begin(codes),std::end(codes),raw)!=std::end(codes))continue;
   observe(uint8_t(raw));assert(level.state==5 && level.publications==count);
  }
  observe(24);assert(level.state==1 && level.publications==count+1);
  receive(f.gateway,frame(0x20),uint32_t(fake_time/1000)+1100);
  time_at(uint32_t(fake_time/1000)+100001);f.gateway.loop();
  assert(level.has_state() && level.state==1 && level.publications==count+1 && !f.available.state);
 }
}
static void test_zone_temperature_steps(){
 for(bool aqua:{false,true}) for(bool developer:{false,true}) {
  clean();Fixture f(false,developer);f.gateway.set_model_aqua(aqua);
  for(uint8_t zone=0;zone<6;zone++) {
   TestZoneClimate climate;climate.set_parent(&f.gateway,zone);
   for(uint8_t air=1;air<=8;air++) {
    Report21 report{};report.air=air;report.setpoints[zone]=2250;
    climate.observed(&report,21.87f);
    const auto traits=climate.traits();
    assert(traits.get_visual_target_temperature_step()==1.0f);
    assert(traits.get_visual_current_temperature_step()==0.1f);
    assert(climate.current_temperature==21.87f && climate.target_temperature==22.5f);
   }
  }
 }
 clean();
}
static void finish_target(Fixture &f,const Frame &readback,uint32_t at);
static void test_fractional_target_rejection(){
 for(bool aqua:{false,true}) for(uint8_t air:{uint8_t(1),uint8_t(5)}) for(uint8_t zone=0;zone<6;zone++) {
  clean();Fixture f;f.gateway.set_model_aqua(aqua);f.gateway.enable_zone(zone);
  auto initial=frame();initial.bytes[81]=air;seal(initial.bytes.data(),initial.size);
  receive(f.gateway,initial,100);receive(f.gateway,initial,20100);receive(f.gateway,initial,40100);
  f.gateway.request_setpoint(zone,22.5f);assert(!fake_deferred && !f.gateway.waiting_count());
  f.gateway.request_setpoint(zone,24);assert(fake_deferred);
  f.gateway.request_setpoint(zone,23);assert(f.gateway.waiting(zone));
  f.gateway.request_setpoint(zone,23.5f);assert(f.gateway.waiting(zone));
  finish_target(f, [&](){auto r=initial;r.bytes[13+2*zone]=0x60;r.bytes[14+2*zone]=0x09;seal(r.bytes.data(),r.size);return r;}(),40200);
  assert(f.gateway.session().command().value==2300); // invalid request did not replace the valid successor
 }
 clean();
}
static void test_no_fan_modes(){
 struct ExposedClimate : ZoneClimate {using ZoneClimate::traits;};
 ExposedClimate climate;assert(!climate.traits().get_supports_fan_modes() && !climate.fan_mode.has_value());
 Report21 report{};report.air=1;report.setpoints[0]=1800;
 climate.fan_mode=esphome::climate::CLIMATE_FAN_ON;climate.observed(&report,15.0f);
 assert(!climate.fan_mode.has_value() && !climate.has_custom_fan_mode());
 const auto count=climate.publications;
 climate.fan_mode=esphome::climate::CLIMATE_FAN_ON;climate.observed(&report,15.0f);
 assert(!climate.fan_mode.has_value() && climate.publications==count+1);
 climate.observed(nullptr,NAN);assert(!climate.fan_mode.has_value() && climate.has_state());
}
static void enqueue_fragment(const Frame &packet,size_t offset,size_t count){
 auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});
 assert(it!=fake_transfers.rend());std::memcpy(it->buffer,packet.bytes.data()+offset,count);driver->xfer_cb(0,1,0,count);
}
static void test_rx_clock_races(){
 for(uint32_t at:{uint32_t(1000),UINT32_MAX-1}){
  clean();{
   Fixture f;esphome::sensor::Sensor age;f.gateway.set_diagnostic_sensor(6,&age);
   const auto packet=frame();time_at(at-1000);f.gateway.loop();time_at(at);
   // Simulate a complete RX arriving just after the loop-entry time sample.
   fake_timer_hook=[&](){time_at(at+2);enqueue_fragment(packet,0,64);enqueue_fragment(packet,64,26);};
   f.gateway.loop();assert(f.available.state);
   // ESPHome's RTOS-clock offset must not affect the transport clock domain.
   fake_millis_bias=-10000;time_at(at+10002);f.gateway.loop();
   assert(f.available.state && age.has_state() && age.state>=10 && age.state<10.01f);
   fake_millis_bias=0;
  }
  clean();{
   Fixture f;const auto packet=frame();time_at(at);
   fake_timer_hook=[&](){time_at(at+2);enqueue_fragment(packet,0,64);};
   f.gateway.loop();assert(!f.available.state);
   // The 64-byte fragment must survive post-drain expiry and join the tail.
   time_at(at+3);enqueue_fragment(packet,64,26);f.gateway.loop();assert(f.climate.has_state() && f.climate.target_temperature==22);
   time_at(at+1003);f.gateway.loop();assert(f.available.state);
  }
 }
 clean();
}
static Frame report22();
static Frame report22() {
 auto f=frame(0x22); f.size=112; f.bytes[2]=112; f.bytes[39]=0; f.bytes[110]=0xFE; seal(f.bytes.data(),f.size); return f;
}
static void test_direct23_and_ack() {
 clean(); {
  Fixture f(true); stable(f.gateway);
  auto page=frame(0x23); page.size=119; page.bytes[2]=119; page.bytes[117]=0xFE; seal(page.bytes.data(),page.size);
  receive(f.gateway,page,40300); assert(!fake_deferred); assert(f.gateway.request_ack(0x23));
  assert(!f.gateway.request_ack(0x24)); deferred(); const uint8_t expected[]={0xFD,0xFA,0x08,0xFF,0x43,0x23,0xFE,0x9E};
  assert(fake_transfers.back().size==8 && std::memcmp(fake_transfers.back().buffer,expected,8)==0);
  driver->xfer_cb(0,0x81,0,8); time_at(40400); f.gateway.loop(); receive(f.gateway,page,40500);
  assert(!f.gateway.request_ack(0x23)); time_at(45300); assert(f.gateway.request_ack(0x24));
  deferred(); assert(fake_transfers.back().buffer[4]==0x44 && fake_transfers.back().buffer[7]==0x9C);
 }
}
static void test_manual_pong() {
 clean(); {
  Fixture f(true); assert(!f.gateway.request_ack(0x4A));
  auto ping=frame(0x4A); ping.size=7; ping.bytes[2]=7; ping.bytes[5]=0xFE; seal(ping.bytes.data(),7);
  receive(f.gateway,ping,100); time_at(60101); assert(!f.gateway.request_ack(0x4A));
  receive(f.gateway,ping,60200); assert(f.gateway.request_ack(0x4A)); assert(!f.gateway.request_ack(0x4A));
  deferred(); const uint8_t expected[]={0xFD,0xFA,0x07,0xFF,0x13,0xFE,0xF2};
  assert(fake_transfers.back().size==7 && std::memcmp(fake_transfers.back().buffer,expected,7)==0);
  driver->xfer_cb(0,0x81,0,7); time_at(60300); f.gateway.loop(); receive(f.gateway,ping,60400);
  assert(!f.gateway.request_ack(0x4A)); time_at(65200); assert(f.gateway.request_ack(0x4A));
 }
 clean(); {
  Fixture f(true); auto other=frame(0x4A); receive(f.gateway,other,100); assert(!f.gateway.request_ack(0x4A));
 }
}
static void test_developer_write_serialization() {
 for (bool developer : {false,true}) {
  clean(); {
   Fixture f;f.gateway.set_developer_mode(developer);stable(f.gateway);
   if (developer) {
    assert(f.gateway.request_ack(0x23));
    f.gateway.request_setpoint(0,24);assert(f.climate.target_temperature==22);
    deferred();driver->xfer_cb(0,0x81,0,8);time_at(40200);f.gateway.loop();
    receive(f.gateway,frame(0x25),40250);
    f.gateway.request_setpoint(0,24);assert(!fake_deferred);
    receive(f.gateway,frame(),40300);
    f.gateway.request_setpoint(0,24);assert(fake_deferred);
    { assert(!f.gateway.request_ack(0x23));deferred();driver->xfer_cb(0,0x81,0,88);time_at(40400);f.gateway.loop();
      assert(!f.gateway.request_ack(0x23));receive(f.gateway,frame(0x21,2400),40500); }
   } else {
    assert(!f.gateway.request_ack(0x23));
    f.gateway.request_setpoint(0,24);assert(fake_deferred);
   }
  }
 }
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.set_energy_poll_interval(1000);
  f.gateway.request_setpoint(0,24);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();assert(!fake_deferred);
  time_at(41000);f.gateway.loop();assert(!fake_deferred); // Awaiting readback blocks periodic navigation.
  receive(f.gateway,frame(0x21,2400),42000);
 }
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.set_energy_poll_interval(1000);
  time_at(41100);f.gateway.loop();assert(fake_deferred);
  assert(!f.gateway.request_ack(0x23));
  f.gateway.request_setpoint(0,24);assert(f.climate.target_temperature==24);
  deferred();driver->xfer_cb(0,0x81,0,8);time_at(41200);f.gateway.loop();
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  time_at(41250);enqueue_fragment(frame(),0,64);f.gateway.loop();
  receive(f.gateway,energy,41300);
  assert(!f.gateway.request_ack(0x23));
  time_at(46100);f.gateway.loop();assert(fake_deferred);deferred();driver->xfer_cb(0,0x81,0,8);time_at(46200);f.gateway.loop();
  time_at(46250);enqueue_fragment(energy,0,64);f.gateway.loop();
  receive(f.gateway,frame(),46300);
  assert(f.gateway.session().status==CommandStatus::USB_PENDING && f.gateway.session().command().value==2400);
  assert(!f.gateway.waiting(0) && fake_deferred); // automatically dispatched on return to 21
  assert(!f.gateway.request_ack(0x23));f.gateway.request_setpoint(0,24);assert(fake_deferred);
 }
}
static void test_spontaneous_navigation_and_expiry() {
 clean(); {
  Fixture f;stable(f.gateway);
  receive(f.gateway,frame(0x25),40200);f.gateway.request_setpoint(0,24);assert(!fake_deferred);
  receive(f.gateway,frame(),40300);assert(f.gateway.session().write_ready(40300));
  time_at(40400);enqueue_fragment(frame(),0,64);f.gateway.loop();
  time_at(41901);f.gateway.loop(); // Actual incomplete-frame timeout is a fault.
  receive(f.gateway,frame(),42000);assert(!f.gateway.session().write_ready(42000));
  receive(f.gateway,frame(),43000);assert(!f.gateway.session().write_ready(43000));
  receive(f.gateway,frame(),44000);assert(f.gateway.session().write_ready(44000));
  assert(!fake_deferred && in_count()==0);
 }
}
static void test_secondary_and_periodic_energy() {
 clean(); {
  Fixture f(true); esphome::sensor::Sensor heating,total;f.gateway.set_secondary_sensor(14,&heating);f.gateway.set_secondary_sensor(15,&total);
  stable(f.gateway); f.gateway.set_energy_poll_interval(3600000);
  receive(f.gateway,frame(),3600000);receive(f.gateway,frame(),3620000);receive(f.gateway,frame(),3640000);
  assert(fake_deferred);deferred();assert(fake_transfers.back().buffer[4]==0x45);
  assert(!f.gateway.request_ack(0x24));driver->xfer_cb(0,0x81,0,8);time_at(3640100);f.gateway.loop();
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+sizeof(capture_26),energy.bytes.begin());
  receive(f.gateway,energy,3640200);assert(heating.state==3145 && total.state==3264);
  time_at(3645000);f.gateway.loop();assert(fake_deferred);deferred();assert(fake_transfers.back().buffer[4]==0x46);
  driver->xfer_cb(0,0x81,0,8);time_at(3645100);f.gateway.loop();
  receive(f.gateway,frame(),3645200);receive(f.gateway,frame(),3665200);receive(f.gateway,frame(),3685200);
  assert(heating.state==3145 && !fake_deferred);
 }
}
static void test_write_limits_and_secondary_availability() {
 clean(); {
  Fixture f; auto limits=report22(); limits.bytes[9]=0x40;limits.bytes[10]=6;limits.bytes[11]=0x60;limits.bytes[12]=9;seal(limits.bytes.data(),limits.size);
  receive(f.gateway,limits,50);stable(f.gateway);f.gateway.request_setpoint(0,25);assert(!fake_deferred);
  f.gateway.request_setpoint(0,24);assert(fake_deferred);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();assert(f.last_command.state!="confirmed_by_readback");
  receive(f.gateway,frame(0x21,2400),40300);time_at(41300);f.gateway.loop();assert(f.climate.target_temperature==24);
  receive(f.gateway,report22(),41400);time_at(42500);f.gateway.loop();assert(f.available.state);
  f.gateway.request_setpoint(0,23);assert(!fake_deferred);
 }
 // P22 configuration is retained independently of P24 freshness on both models.
 for(bool aqua:{false,true}) {
  clean();Fixture f;f.gateway.set_model_aqua(aqua);std::array<esphome::sensor::Sensor,51> parameters;
  for(unsigned i=0;i<parameters.size();i++)f.gateway.set_secondary_sensor(31+i,&parameters[i]);
  auto r=report22();std::fill(r.bytes.begin()+17,r.bytes.begin()+87,255);
  for(unsigned off:{17U,19U}){r.bytes[off]=100;r.bytes[off+1]=0;}
  for(unsigned slot=0;slot<10;slot++){
   const uint16_t open=slot==0?65535:1000+slot, closed=slot==9?40000:2000+slot;
   r.bytes[47+2*slot]=open&255;r.bytes[48+2*slot]=open>>8;
   r.bytes[67+2*slot]=closed&255;r.bytes[68+2*slot]=closed>>8;
   r.bytes[97+slot]=246+slot;
  }
  for(unsigned code=0;code<6;code++)r.bytes[91+code]=250+code;
  r.bytes[95]=10;
  seal(r.bytes.data(),r.size);receive(f.gateway,r,100);
  for(unsigned i=0;i<parameters.size();i++){
   const float expected=i<2?10.0f:i<15?65535.0f:
       i<25?(i==15?65535.0f:1000.0f+i-15):i<35?(i==34?40000.0f:2000.0f+i-25):
       i<45?246.0f+i-35:i==49?10.0f:250.0f+i-45;
   assert(parameters[i].has_state() && parameters[i].state==expected);
  }
  Frame technical{};technical.size=sizeof(capture_24);std::copy(capture_24,capture_24+technical.size,technical.bytes.begin());
  receive(f.gateway,frame(),200);receive(f.gateway,technical,300);
  time_at(60301);f.gateway.loop();
  for(const auto &entity:parameters)assert(entity.has_state());
  r.bytes[39]^=1;receive(f.gateway,r,60400); // Invalid P22 cannot update configuration.
  assert(parameters[11].state==65535.0f && !fake_deferred);
 }

}
static void test_ack_event_order_and_cancellation() {
 clean(); {
  Fixture f(true); stable(f.gateway); assert(f.gateway.request_ack(0x23)); deferred();
  receive(f.gateway,frame(),40200); // A report before TX_DONE cannot complete the transaction.
  assert(!f.gateway.request_ack(0x24));
  driver->xfer_cb(0,0x81,0,8); time_at(40300);f.gateway.loop();
  time_at(45100);assert(!f.gateway.request_ack(0x24));
  receive(f.gateway,frame(),45200);assert(f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  time_at(130100);f.gateway.loop();assert(!f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  driver->xfer_cb(0,0x81,0,8);time_at(40200);f.gateway.loop();
  time_at(220100);f.gateway.loop();assert(!f.gateway.request_ack(0x24));
  receive(f.gateway,frame(),220200);assert(f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  fake_suspended=true;time_at(40200);f.gateway.loop();assert(!f.gateway.request_ack(0x24));fake_suspended=false;
 }
}
static void test_framing_after_confirmed_usb_delivery() {
 for(bool deliver : {false,true}) {
  clean(); {
   Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
   if(deliver){driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();}
   const auto stops=fake_uninstalls;auto damaged=frame();damaged.bytes[89]^=1;
   receive(f.gateway,damaged,40211);
   if(deliver) {
    assert(fake_uninstalls==stops && usb::running());const auto count=in_count();
    f.gateway.request_setpoint(0,23);assert(!fake_deferred && in_count()==count);
    time_at(41211);f.gateway.loop();assert(f.last_command.state=="awaiting_readback");
    receive(f.gateway,frame(0x21,2400),42000);time_at(43000);f.gateway.loop();
    assert(f.last_command.state=="usb_pending" && fake_uninstalls==stops && fake_deferred);
    assert(f.gateway.session().command().value==2300 && !f.gateway.waiting(0)); // successor, not a replay of 24
   } else assert(fake_uninstalls==stops+1 && !usb::running());
  }
 }
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();
  auto damaged=frame();damaged.bytes[89]^=1;receive(f.gateway,damaged,50000);
  receive(f.gateway,damaged,90000);time_at(100200);f.gateway.loop();
  assert(f.last_command.state=="unconfirmed_no_retry" && usb::running());
 }
}
static void test_captured_write_readbacks() {
 const uint8_t *bad[]={write_0_rejected,write_1_rejected,write_2_rejected};
 const uint8_t *good[]={write_0_readback,write_1_readback,write_2_readback};
 const uint16_t expected[]={2000,1950,1850};
 for(unsigned zone=0;zone<3;zone++) {
  clean(); {
   Fixture f;f.gateway.enable_zone(zone);
   auto initial=frame();initial.bytes[13+2*zone]=0x98;initial.bytes[14+2*zone]=0x08;seal(initial.bytes.data(),initial.size);
   receive(f.gateway,initial,100);receive(f.gateway,initial,20100);receive(f.gateway,initial,40100);
   f.gateway.request_setpoint(zone,expected[zone]/100.0f);
   const bool fractional=expected[zone]%100!=0;
   if(fractional)assert(!fake_deferred); // historical request is no longer admissible
   else {deferred();driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();}
   const auto stops=fake_uninstalls;
   Frame rejected{},readback{};rejected.size=readback.size=90;
   std::copy(bad[zone],bad[zone]+90,rejected.bytes.begin());std::copy(good[zone],good[zone]+90,readback.bytes.begin());
   assert(!valid_frame(rejected.bytes.data(),90) && valid_frame(readback.bytes.data(),90));
   for(unsigned i=0;i<90;i++)if(rejected.bytes[i]!=readback.bytes[i])assert(i==13+zone*2 || i==14+zone*2);
   assert(rejected.bytes[89]==readback.bytes[89] && readback.bytes[86]==10);
   receive(f.gateway,rejected,40211);assert(usb::running() && fake_uninstalls==stops);
   receive(f.gateway,readback,40349);time_at(41400);f.gateway.loop();
   assert((fractional ? in_count()==0 : f.last_command.state=="confirmed_by_readback") && fake_uninstalls==stops);
   assert(!fake_deferred); // No replay after rejection/readback.
  }
 }
}
static void test_fast_successive_writes_and_status() {
 clean(); {
  Fixture f;esphome::binary_sensor::BinarySensor writes;
  f.gateway.set_diagnostic_binary(2,&writes);stable(f.gateway);
  assert(writes.state && f.status.state=="ready");
  for(unsigned i=0;i<3;i++) {
   uint32_t at=41000+i*3000;time_at(at);
   const uint16_t target=uint16_t(i%2?2300:2400);
   f.gateway.request_setpoint(0,target/100.0f);
   assert(fake_deferred && !writes.state && f.status.state=="usb_pending");deferred();
   driver->xfer_cb(0,0x81,0,88);time_at(at+100);f.gateway.loop();
   auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,at+110);
   assert(usb::running() && !writes.state);
   receive(f.gateway,frame(0x21,target),at+1200);
   assert(writes.state && f.status.state=="ready" && f.last_command.state=="confirmed_by_readback");
   assert(!fake_deferred);
  }
  time_at(50000);f.gateway.request_setpoint(0,23);assert(fake_deferred);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(50100);f.gateway.loop();
  receive(f.gateway,frame(0x21,2300),50200);time_at(51200);f.gateway.loop();
  assert(writes.state && f.status.state=="ready"); // successor without rejection
  receive(f.gateway,frame(0x25),53000);receive(f.gateway,frame(),54000);
  assert(writes.state && f.status.state=="ready");
  f.gateway.request_setpoint(0,24);assert(fake_deferred);
 }
}
static void test_fast_write_partial_timeout() {
 clean(); {
  Fixture f;esphome::binary_sensor::BinarySensor writes;
  f.gateway.set_diagnostic_binary(2,&writes);stable(f.gateway);
  f.gateway.request_setpoint(0,24);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();
  auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,40210);
  time_at(40300);enqueue_fragment(frame(),0,64);f.gateway.loop();
  time_at(41801);f.gateway.loop(); // expiry without any new USB packet
  receive(f.gateway,frame(0x21,2400),42000);time_at(43000);f.gateway.loop();
  assert(f.last_command.state=="confirmed_by_readback" && !writes.state && f.status.state!="ready");
  assert(usb::running() && !fake_deferred); // readback remains valid, aptitude is revoked
 }
}
static void test_diagnostic_classification_and_age_cadence() {
 clean(); {
  Fixture f;esphome::sensor::Sensor interruptions,errors;
  f.gateway.set_diagnostic_sensor(7,&interruptions);f.gateway.set_diagnostic_sensor(8,&errors);
  for(const uint8_t *bytes:{write_0_rejected,write_1_rejected,write_2_rejected}) {
   Frame bad{};bad.size=90;std::copy(bytes,bytes+90,bad.bytes.begin());receive(f.gateway,bad,100);
  }
  Frame energy{};energy.size=175;std::copy(energy_current_capture,energy_current_capture+175,energy.bytes.begin());
  time_at(200);enqueue_fragment(frame(),0,64);f.gateway.loop();receive(f.gateway,energy,201);
  time_at(300);enqueue_fragment(energy,0,64);f.gateway.loop();receive(f.gateway,frame(),301);
  time_at(1301);f.gateway.loop();
  assert(interruptions.state==2 && errors.state==3);
 }
 for(uint32_t start:{10000U,UINT32_MAX-5000}) {
  clean(); {
   Fixture f;esphome::sensor::Sensor last;
   f.gateway.set_diagnostic_sensor(6,&last);
   receive(f.gateway,frame(),start);assert(last.state==0);
   auto other=last.publications;
   for(uint32_t dt=1000;dt<10000;dt+=1000) {
    time_at(start+dt);f.gateway.loop();
    assert(last.publications==other);
   }
   time_at(start+10000);f.gateway.loop();assert(last.state==10);
   assert(last.publications==other+1);
   // Internal freshness is checked every loop, independent of age publication.
   time_at(start+60000);f.gateway.loop();assert(f.available.state);
   time_at(start+60001);f.gateway.loop();
   assert(last.state==60); // next age sample not due yet
   // Binary diagnostics retain their usual one-second cadence.
   time_at(start+61001);f.gateway.loop();assert(!f.available.state);
  }
 }
}
static void test_schedule_entities() {
 clean(); {
  Fixture f;ObservedTextSensor display;
  f.gateway.set_program_schedule(0,&display);
  assert(!display.has_state());
  Frame page{};page.size=sizeof(capture_23);std::copy(capture_23,capture_23+page.size,page.bytes.begin());
  receive(f.gateway,page,100);
  assert(display.state=="Mon-Fri 07:00-09:00, 17:00-22:00; Sat-Sun 08:00-23:00");
  assert(display.publications==1);
  receive(f.gateway,page,1100);assert(display.publications==1);
  page.bytes[118]^=1;receive(f.gateway,page,2100);assert(display.publications==1);
 }
}
static Frame report24(uint16_t k1=1850) {
 Frame f{};f.size=sizeof(capture_24);std::copy(capture_24,capture_24+f.size,f.bytes.begin());
 f.bytes[5]=k1&255;f.bytes[6]=k1>>8;seal(f.bytes.data(),f.size);return f;
}
static void test_installation_id() {
 for(bool aqua:{false,true}) {
  clean();Fixture f;esphome::text_sensor::TextSensor identity;
  f.gateway.set_model_aqua(aqua);f.gateway.set_installation_id(&identity);
  assert(!identity.has_state());
  auto p22=report22();
  auto assign=[&](uint32_t value) {
   for(unsigned i=0;i<4;i++)p22.bytes[5+i]=uint8_t(value>>(8*i));
   seal(p22.bytes.data(),p22.size);
  };
  // Synthetic identifiers verify all 32 bits without retaining a real installation ID.
  for(uint32_t value:{0U,0x01000001U,0x12345678U,UINT32_MAX}) {
   assign(value);receive(f.gateway,p22,uint32_t(fake_time/1000)+1100);
   assert(identity.has_state() && identity.state==std::to_string(value));
   const auto count=identity.publications;
   receive(f.gateway,p22,uint32_t(fake_time/1000)+1100);assert(identity.publications==count);
  }
  const auto count=identity.publications;
  assign(42);p22.bytes[111]^=1;receive(f.gateway,p22,uint32_t(fake_time/1000)+1100);
  assert(identity.state=="4294967295" && identity.publications==count);
  auto short_frame=p22;short_frame.size--;seal(short_frame.bytes.data(),short_frame.size);
  receive(f.gateway,short_frame,uint32_t(fake_time/1000)+1100);
  receive(f.gateway,frame(),uint32_t(fake_time/1000)+1100);
  time_at(uint32_t(fake_time/1000)+61001);f.gateway.loop();
  f.gateway.on_shutdown();
  assert(identity.has_state() && identity.state=="4294967295" && identity.publications==count);
  assert(!fake_deferred && in_count()==0 && !fake_nvs_durable.count("installation_id"));
 }
}
static void test_data_policy_and_limits() {
 auto captured_limits=[](){Frame f{};f.size=sizeof(capture_22);std::copy(capture_22,capture_22+f.size,f.bytes.begin());return f;};
 for(bool aqua : {false,true}) {
  clean();Fixture f;f.gateway.set_model_aqua(aqua);
  std::array<esphome::sensor::Sensor,82> sensors;
  for(unsigned i=0;i<sensors.size();i++)f.gateway.set_secondary_sensor(i,&sensors[i]);
  auto r=report24(1600);receive(f.gateway,r,100);
  assert(sensors[6].has_state() && sensors[22].has_state());
  const auto held=sensors;
  auto unchanged=[&]() {
   for(unsigned i=0;i<sensors.size();i++) {
    assert(sensors[i].has_state()==held[i].has_state());
    if(held[i].has_state()) assert(sensors[i].state==held[i].state);
    assert(sensors[i].publications==held[i].publications);
   }
  };
  receive(f.gateway,frame(),200);
  unchanged();
  receive(f.gateway,r,300);assert(sensors[6].has_state());
  time_at(60301);f.gateway.loop();unchanged();
  receive(f.gateway,r,60400);assert(sensors[6].has_state());
  fake_suspended=true;time_at(60500);f.gateway.loop();unchanged();
  assert(!fake_nvs_durable.count("limits") && !fake_nvs_durable.count("return"));
 }
 clean();{
  Fixture f;esphome::sensor::Sensor tariff,energy;f.gateway.set_secondary_sensor(20,&tariff);f.gateway.set_secondary_sensor(14,&energy);
  receive(f.gateway,captured_limits(),100);
  Frame r{};r.size=sizeof(capture_26);std::copy(capture_26,capture_26+r.size,r.bytes.begin());receive(f.gateway,r,200);
  receive(f.gateway,frame(),300);time_at(86401000);f.gateway.loop();assert(tariff.has_state() && energy.has_state());
 }
 clean();{
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24.5f);assert(!fake_deferred);
  auto r=frame();r.bytes[81]=5;seal(r.bytes.data(),r.size);receive(f.gateway,r,41000);
  f.gateway.request_setpoint(0,31);assert(fake_deferred);
 }
 clean();{
  Fixture f;f.gateway.set_fallback_limits(17,23,23,30);assert(f.gateway.reload_limits());
  assert(f.gateway.temperature_limits()[0]==17);
  receive(f.gateway,captured_limits(),100);assert(f.gateway.temperature_limits()[0]==16);
  assert(fake_nvs_durable.count("limits"));const auto commits=fake_nvs_commits;
  receive(f.gateway,captured_limits(),200);assert(fake_nvs_commits==commits);
  auto invalid=captured_limits();invalid.bytes[9]=0xff;invalid.bytes[10]=0xff;seal(invalid.bytes.data(),invalid.size);
  receive(f.gateway,invalid,300);assert(f.gateway.temperature_limits()[0]==16 && fake_nvs_commits==commits);
 }
 fake_transfers.clear();fake_deferred=nullptr;time_at(0);
 {Fixture f;assert(f.gateway.reload_limits());assert(f.gateway.temperature_limits()[0]==16);
  const auto commits=fake_nvs_commits;receive(f.gateway,captured_limits(),100);assert(fake_nvs_commits==commits);}
 clean();{Fixture f;fake_nvs_commit_ok=false;receive(f.gateway,captured_limits(),100);
  assert(!fake_nvs_durable.count("limits"));fake_nvs_commit_ok=true;
  receive(f.gateway,captured_limits(),200);assert(fake_nvs_durable.count("limits"));}
 clean();{fake_nvs_durable["limits"]={1,2,3};Fixture f;f.gateway.set_fallback_limits(18,23,23,30);
  assert(f.gateway.reload_limits());assert(f.gateway.temperature_limits()[0]==18);}
 clean();{Fixture f;receive(f.gateway,captured_limits(),100);}

 fake_transfers.clear();fake_deferred=nullptr;time_at(0);
 {Fixture f;f.gateway.set_model_aqua(true);f.gateway.set_fallback_limits(18,23,23,30);assert(f.gateway.reload_limits());assert(f.gateway.temperature_limits()[0]==18);}
}
static void complete_poll_tx(Fixture &f,uint32_t at,unsigned size=8) {
 deferred();driver->xfer_cb(0,0x81,0,size);time_at(at);f.gateway.loop();
}
static void test_acquisition_admission_messages() {
 // Manual acquisition works at the heating limit without periodic polling.
 for (uint8_t page : {uint8_t(0x20),uint8_t(0x22),uint8_t(0x23),uint8_t(0x24)}) {
  clean();Fixture f;
  receive(f.gateway,frame(0x21,1600),100);receive(f.gateway,frame(0x21,1600),20100);receive(f.gateway,frame(0x21,1600),40100);
  assert(f.gateway.temperature_limits()[0]==16 && f.gateway.temperature_limits()[1]==24);
  assert(f.gateway.request_acquisition(page) && fake_deferred);
 }
 clean();{Fixture f;f.gateway.set_model_aqua(true);stable(f.gateway);
  assert(f.gateway.request_acquisition(0x20) && fake_deferred);}
 for(uint16_t current:{uint16_t(2250),uint16_t(2200)}) {
  clean();Fixture f;
  if(current==2200)f.gateway.limits({{21.5f,22.5f,22,31}});
  receive(f.gateway,frame(0x21,current),100);receive(f.gateway,frame(0x21,current),20100);receive(f.gateway,frame(0x21,current),40100);
  assert(!f.gateway.request_acquisition(0x22) && !fake_deferred);
  assert(f.last_message.state.find(current==2250?"not in 1 degree steps":"no 1 degree K1 variation")!=std::string::npos);
 }
 clean();{Fixture f;
  auto r=frame(0x21,0);receive(f.gateway,r,100);receive(f.gateway,r,20100);receive(f.gateway,r,40100);
  assert(!f.gateway.request_acquisition(0x20));assert(f.last_message.state=="Acquisition not started: K1 is off or has no active setpoint.");}
 clean();{Fixture f;
  assert(!f.gateway.request_acquisition(0x20));assert(f.last_message.state=="Acquisition not started: PAC report 0x21 is not ready or stabilized.");}
 clean();{Fixture f;
  receive(f.gateway,frame(0x21,2500),100);receive(f.gateway,frame(0x21,2500),20100);receive(f.gateway,frame(0x21,2500),40100);
  assert(!f.gateway.request_acquisition(0x20));assert(f.last_message.state=="Acquisition not started: K1 setpoint is outside the effective temperature limits.");}
}
static void test_manual_acquisition_retries() {
 // Each target can pass through 0x20 then return to 0x21 without success.
 for(uint8_t target : {uint8_t(0x20),uint8_t(0x22),uint8_t(0x23),uint8_t(0x24)}) {
  clean();Fixture f;stable(f.gateway);
  assert(f.gateway.request_acquisition(target));complete_poll_tx(f,40200);
  // 0x22 is non-target even when the target is 0x20.
  Frame other{};other.size=sizeof(capture_22);std::copy(capture_22,capture_22+other.size,other.bytes.begin());
  if(target==0x22) other=frame(0x20);
  receive(f.gateway,other,40300);receive(f.gateway,frame(),40400);
  assert(!fake_deferred && f.gateway.acquisition());
  receive(f.gateway,frame(),60400);assert(!fake_deferred);
  receive(f.gateway,frame(),80400);assert(fake_deferred);
  deferred();assert(fake_transfers.back().buffer[4]==0x41 && fake_transfers.back().buffer[5]==0x21);
  driver->xfer_cb(0,0x81,0,8);time_at(80500);f.gateway.loop();
  if(target==0x20) receive(f.gateway,frame(0x20),80600);
  if(target==0x22) receive(f.gateway,other=report22(),80600);
  if(target==0x23) {Frame p{};p.size=sizeof(capture_23);std::copy(capture_23,capture_23+p.size,p.bytes.begin());receive(f.gateway,p,80600);}
  if(target==0x24) receive(f.gateway,report24(),80600);
  receive(f.gateway,frame(),80700);assert(!fake_deferred && !f.gateway.acquisition());
  assert(f.last_message.state=="Acquisition complete. Normal operation restored.");
 }
 // The two observed partial excursions are retried within the same budget.
 clean();{Fixture f;stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);
  receive(f.gateway,frame(0x20),40300);receive(f.gateway,frame(),40400);receive(f.gateway,frame(),60400);receive(f.gateway,frame(),80400);
  assert(fake_deferred);complete_poll_tx(f,80500);receive(f.gateway,report22(),80600);receive(f.gateway,frame(),80700);
  receive(f.gateway,frame(),100700);receive(f.gateway,frame(),120700);assert(fake_deferred);complete_poll_tx(f,120800);
  Frame p{};p.size=sizeof(capture_23);std::copy(capture_23,capture_23+p.size,p.bytes.begin());receive(f.gateway,p,120900);
  receive(f.gateway,frame(),121000);assert(!fake_deferred && !f.gateway.acquisition());
  assert(f.last_message.state=="Acquisition complete. Normal operation restored.");
 }
 // At most six controls in one acquisition, despite repeated 0x21 returns.
 clean();{Fixture f;stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));uint32_t now=40100;
  for(unsigned attempt=0;attempt<6;attempt++) {
   complete_poll_tx(f,now+100);if(attempt<5)receive(f.gateway,frame(0x20),now+200);receive(f.gateway,frame(),now+300);
   if(attempt<5) {receive(f.gateway,frame(),now+20300);receive(f.gateway,frame(),now+40300);assert(fake_deferred);now+=40300;}
  }
  assert(!fake_deferred && !f.gateway.acquisition());
  assert(f.last_message.state=="Partial acquisition. Normal operation restored; requested report not received.");
 }
 // The six-minute deadline is shared across attempts and stabilization.
 clean();{Fixture f;stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);
  receive(f.gateway,frame(0x20),40300);receive(f.gateway,frame(),40400);
  time_at(400100);f.gateway.loop();assert(!fake_deferred && !f.gateway.acquisition());
 }
 // A user command cancels a retry while normal 0x21 is available.
 clean();{Fixture f;stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);receive(f.gateway,frame(0x20),40300);receive(f.gateway,frame(),40400);
  f.gateway.request_setpoint(0,23);assert(!f.gateway.acquisition() && fake_deferred);
  deferred();assert(fake_transfers.back().size==88 && fake_transfers.back().buffer[4]==0x10);
 }
 // Explicit normal operation cancels pending retries.
 clean();{Fixture f;stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);receive(f.gateway,frame(0x20),40300);
  assert(f.gateway.request_acquisition(0x21));receive(f.gateway,frame(),40400);assert(!fake_deferred && !f.gateway.acquisition());
 }
 // A control whose USB delivery timed out is never automatically replayed.
 clean();{Fixture f;stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));deferred();time_at(130100);f.gateway.loop();
  assert(!fake_deferred && !f.gateway.journal());
 }
}
static void test_acquisition_stabilization_priority() {
 // Fast write readiness after a valid 0x21 permits user control during retry wait.
 clean();{Fixture f;esphome::binary_sensor::BinarySensor writes;f.gateway.set_diagnostic_binary(2,&writes);
  stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);
  receive(f.gateway,frame(0x20),40300);assert(!writes.state);receive(f.gateway,frame(),40400);
  assert(f.gateway.acquisition() && f.gateway.session().write_ready(40400) && writes.state);
  f.gateway.request_setpoint(0,23);assert(!f.gateway.acquisition() && fake_deferred);
 }
 // A new manual acquisition can wait for three reports; all targets are supported.
 for(uint8_t page : {uint8_t(0x20),uint8_t(0x22),uint8_t(0x23),uint8_t(0x24)}) {
  clean();Fixture f;esphome::binary_sensor::BinarySensor writes;f.gateway.set_diagnostic_binary(2,&writes);
  receive(f.gateway,frame(),100);
  assert(f.gateway.session().write_ready(100) && !f.gateway.session().ready(100));
  assert(f.gateway.request_acquisition(page) && !fake_deferred);
  assert(f.last_message.state=="Acquisition queued. Waiting for report 0x21 to stabilize.");
  time_at(1100);f.gateway.loop();assert(writes.state);
  receive(f.gateway,frame(),20100);assert(!fake_deferred);
  receive(f.gateway,frame(),40100);assert(fake_deferred);
  deferred();assert(fake_transfers.back().buffer[4]==0x41);
 }
 // A user write preempts a queued request and no navigation is replayed.
 clean();{Fixture f;receive(f.gateway,frame(),100);
  assert(f.gateway.request_acquisition(0x23));f.gateway.request_setpoint(0,23);
  assert(!f.gateway.acquisition() && fake_deferred);deferred();assert(fake_transfers.back().size==88);
 }
 // Resume cancels the queue, and invalid prerequisites never enter it.
 clean();{Fixture f;receive(f.gateway,frame(),100);
  assert(f.gateway.request_acquisition(0x23));assert(f.gateway.request_acquisition(0x21));assert(!f.gateway.acquisition() && !fake_deferred);
 }
 clean();{Fixture f;receive(f.gateway,frame(0x21,2250),100);assert(!f.gateway.request_acquisition(0x23) && !f.gateway.acquisition());}
 // Loss, restart, and expiry do not start a queued request later.
 clean();{Fixture f;receive(f.gateway,frame(),100);
  assert(f.gateway.request_acquisition(0x23));driver->reset(0);open_interfaces();time_at(200);f.gateway.loop();
  assert(!f.gateway.acquisition() && !fake_deferred);
 }
 clean();{Fixture f;receive(f.gateway,frame(),100);
  assert(f.gateway.request_acquisition(0x23));time_at(360100);f.gateway.loop();assert(!f.gateway.acquisition() && !fake_deferred);
 }
}
static void test_legacy_return_journal() {
 for(uint8_t scenario=0;scenario<3;scenario++) {
  clean();
  {Fixture f;f.gateway.seed_legacy_return(scenario==1?2250:2200,scenario==1?2200:2150,scenario==2?2:1);}
  fake_deferred=nullptr;fake_transfers.clear();time_at(0);
  {Fixture f;receive(f.gateway,frame(0x21,scenario==1?2200:2150),100);
   if(scenario!=2) {
    assert(!fake_deferred);
    receive(f.gateway,frame(0x21,scenario==1?2200:2150),20100);
    receive(f.gateway,frame(0x21,scenario==1?2200:2150),40100);
    receive(f.gateway,frame(0x21,scenario==1?2200:2150),60100);
   }
   if(scenario==0) {
    assert(fake_deferred && f.gateway.session().command().value==2200);
    complete_poll_tx(f,60200,88);receive(f.gateway,frame(),60300);assert(!f.gateway.journal());
   } else assert(!fake_deferred && f.gateway.journal() && f.gateway.suspended());
  }
 }
}
static void test_return_stability_window() {
 // Reconcile an unsent restoration with the same fast write aptitude as the
 // reported failure. Neither aptitude nor elapsed wall time bypasses the hold.
 for(unsigned interruption=0;interruption<6;interruption++) {
  clean();Fixture f;f.gateway.seed_legacy_return(2200,2100,1);
  receive(f.gateway,frame(0x21,2100),100);
  receive(f.gateway,frame(0x21,2100),20100);
  receive(f.gateway,frame(0x21,2100),40100);
  assert(!fake_deferred && f.gateway.journal()==1);
  uint32_t first=100;
  if(interruption) {
   if(interruption==2) receive(f.gateway,frame(0x20),50100);
   if(interruption==3) {
    auto changed=frame(0x21,2100);changed.bytes[81]=2;seal(changed.bytes.data(),changed.size);
    receive(f.gateway,changed,50100);
   }
   if(interruption==4) {driver->reset(0);open_interfaces();time_at(50100);f.gateway.loop();}
   if(interruption==5) {auto corrupt=frame(0x21,2100);corrupt.bytes[30]^=1;receive(f.gateway,corrupt,50100);}
   // A stale interval is also detected when no loop ran during the gap.
   first=interruption==1?100101:60100;
   receive(f.gateway,frame(0x21,2100),first);
   receive(f.gateway,frame(0x21,2100),first+20000);
   receive(f.gateway,frame(0x21,2100),first+40000);
  }
  receive(f.gateway,frame(0x21,2100),first+59999);assert(!fake_deferred);
  time_at(first+60000);f.gateway.loop();assert(!fake_deferred);
  receive(f.gateway,frame(0x21,2100),first+60000);
  assert(fake_deferred && f.gateway.journal()==2 && f.gateway.session().command().value==2200);
 }
 // A physical change during the hold is preserved, including an early manual
 // restoration to the original target. No delayed write may follow it.
 for(uint16_t external:{uint16_t(2200),uint16_t(2300)}) {
  clean();Fixture f;f.gateway.seed_legacy_return(2200,2100,1);
  receive(f.gateway,frame(0x21,2100),100);
  receive(f.gateway,frame(0x21,external),20100);
  receive(f.gateway,frame(0x21,external),80100);
  assert(!fake_deferred && !f.gateway.journal() && !f.gateway.acquisition());
 }
}
static void confirm_k1_restoration(Fixture &f) {
 f.gateway.seed_legacy_return(2200,2100,1);
 receive(f.gateway,frame(0x21,2100),100);
 receive(f.gateway,frame(0x21,2100),20100);
 receive(f.gateway,frame(0x21,2100),40100);
 assert(!fake_deferred);
 receive(f.gateway,frame(0x21,2100),60100);
 assert(fake_deferred && f.gateway.session().command().value==2200);
 complete_poll_tx(f,60200,88);receive(f.gateway,frame(0x21,2200),60300);
 assert(!f.gateway.journal() && !f.gateway.acquisition() && !fake_deferred);
 assert(f.gateway.session().status==CommandStatus::CONFIRMED);
}
static size_t k1_reversion_warnings() {
 return std::count_if(fake_logs.begin(),fake_logs.end(),[](const std::string &line){
  return line.find("K1 reverted to temporary setpoint")==0;
 });
}
static void test_passive_k1_restoration_watch() {
 for(uint32_t delay:{40000U,60000U,60001U}) {
  clean();Fixture f;confirm_k1_restoration(f);
  const auto writes=in_count();
  receive(f.gateway,frame(0x21,2200),80300);
  receive(f.gateway,frame(0x21,2100),60300+delay);
  assert(k1_reversion_warnings()==(delay<=60000U?1U:0U));
  if(delay<=60000U) {
   assert(f.last_message.state=="K1 reverted to the temporary setpoint after restoration. Check the thermostat or PAC interface; no automatic rewrite.");
   // Repeated reports do not repeat the warning or trigger a write.
   receive(f.gateway,frame(0x21,2100),60301+delay);
   assert(k1_reversion_warnings()==1);
  }
  assert(in_count()==writes && !fake_deferred && !f.gateway.journal() && !f.gateway.acquisition());
  assert(f.gateway.session().status==CommandStatus::CONFIRMED);
 }
 // Only complete valid 0x21 reports count. A fault does not extend the watch.
 clean();{Fixture f;confirm_k1_restoration(f);const auto writes=in_count();
  auto corrupt=frame(0x21,2100);corrupt.bytes[30]^=1;
  receive(f.gateway,corrupt,80300);assert(!k1_reversion_warnings());
  receive(f.gateway,report24(2100),90300);assert(!k1_reversion_warnings());
  time_at(120301);f.gateway.loop();
  receive(f.gateway,frame(0x21,2100),120302);
  assert(!k1_reversion_warnings() && in_count()==writes && !fake_deferred);
 }
 // Normal controls remain usable; an explicit new K1 write supersedes the watch.
 clean();{Fixture f;confirm_k1_restoration(f);const auto writes=in_count();
  f.gateway.request_setpoint(0,21);assert(fake_deferred);
  complete_poll_tx(f,60400,88);receive(f.gateway,frame(0x21,2100),60500);
  assert(!k1_reversion_warnings() && in_count()==writes+1 && !fake_deferred);
  assert(f.gateway.session().status==CommandStatus::CONFIRMED);
 }
 // Observing a manual restoration without a confirmed restore command cannot
 // arm the watch. Neither can a phase-2 journal recovered after reboot.
 for(uint8_t phase:{uint8_t(1),uint8_t(2)}) {
  clean();Fixture f;f.gateway.seed_legacy_return(2200,2100,phase);
  receive(f.gateway,frame(0x21,2200),100);
  receive(f.gateway,frame(0x21,2100),20100);
  assert(!k1_reversion_warnings() && !fake_deferred);
 }
}
static void test_monitoring_unlimited() {
 clean();Fixture f;stable(f.gateway);
 assert(f.gateway.request_acquisition(0x24));complete_poll_tx(f,40200);
 // Start the clock on first valid 0x24, not on the request or navigation.
 const uint32_t first=60300;receive(f.gateway,report24(1600),first);
 for(uint32_t offset=20000;offset<1200000;offset+=20000) {
  receive(f.gateway,report24(1600),first+offset);assert(!fake_deferred);
 }
 time_at(first+1199999);f.gateway.loop();assert(!fake_deferred);
 receive(f.gateway,report24(1600),first+1200000);assert(!fake_deferred);
 assert(f.gateway.request_acquisition(0x21));time_at(first+1200001);f.gateway.loop();assert(fake_deferred && f.gateway.session().command().value==1700);
 complete_poll_tx(f,first+1200100,88);receive(f.gateway,frame(0x21,1700),first+1200200);
 receive(f.gateway,frame(0x21,1700),first+1220200);receive(f.gateway,frame(0x21,1700),first+1240200);
 assert(!fake_deferred);receive(f.gateway,frame(0x21,1700),first+1260200);
 assert(fake_deferred && f.gateway.session().command().value==1600);
 complete_poll_tx(f,first+1260300,88);receive(f.gateway,frame(0x21,1600),first+1260400);assert(!f.gateway.journal());
}
static void test_requested_monitoring() {
 for(bool developer : {false,true}) for(bool raw : {false,true}) for(bool explicit_stop : {false,true}) {
  clean();Fixture f(false,developer,raw);
  esphome::sensor::Sensor fan;f.gateway.set_secondary_sensor(22,&fan);
  stable(f.gateway);assert(f.gateway.request_acquisition(0x24));complete_poll_tx(f,40200);
  receive(f.gateway,report24(1600),40300);assert(fan.has_state());
  receive(f.gateway,report24(1600),60300);assert(!fake_deferred);
  if(explicit_stop) {assert(f.gateway.request_acquisition(0x21));assert(fan.has_state());time_at(60301);f.gateway.loop();}
  else {receive(f.gateway,report24(1600),100300);assert(!fake_deferred && fan.has_state());assert(f.gateway.request_acquisition(0x21));time_at(100301);f.gateway.loop();}
  assert(fake_deferred && f.gateway.session().command().value==1700);
  complete_poll_tx(f,100400,88);receive(f.gateway,frame(0x21,1700),100500);
  receive(f.gateway,frame(0x21,1700),120500);receive(f.gateway,frame(0x21,1700),140500);
  assert(!fake_deferred);receive(f.gateway,frame(0x21,1700),160500);
  assert(f.gateway.session().command().value==1600);complete_poll_tx(f,160600,88);
  receive(f.gateway,frame(0x21,1600),160700);assert(!f.gateway.journal());
  assert(f.last_message.state=="Acquisition complete. Normal operation restored.");
 }
}
static void test_monitoring_interruptions_and_energy() {
 for(unsigned outcome=0;outcome<4;outcome++) {
  clean();Fixture f(true);esphome::sensor::Sensor fan;f.gateway.set_secondary_sensor(22,&fan);
  stable(f.gateway);assert(f.gateway.request_acquisition(0x24));complete_poll_tx(f,40200);
  receive(f.gateway,report24(1600),40300);f.gateway.set_energy_poll_interval(3600000);
  assert(fan.has_state() && f.climate.has_state() && !fake_deferred);
  if(outcome==0) {
   receive(f.gateway,frame(),60400);assert(!f.gateway.acquisition() && !fake_deferred && fan.has_state());
   receive(f.gateway,frame(),80400);receive(f.gateway,frame(),100400);assert(!fake_deferred);
   receive(f.gateway,frame(),120400);assert(fake_deferred && f.gateway.acquisition()==1);
   deferred();assert(fake_transfers.back().buffer[4]==0x45); // periodic energy resumes
  } else if(outcome==1) {
   receive(f.gateway,frame(0x20),60400);assert(!f.gateway.acquisition() && f.gateway.suspended());
   time_at(61400);f.gateway.loop();assert(fake_deferred && fan.has_state());
   assert(f.gateway.session().command().kind==CommandKind::RECOVERY && f.gateway.session().command().value==0x20);
  } else if(outcome==2) {
   time_at(100301);f.gateway.loop();assert(!f.gateway.acquisition() && f.gateway.suspended());
   assert(!fake_deferred && fan.has_state() && !f.available.state);
  } else {
   driver->reset(0);open_interfaces();time_at(50000);f.gateway.loop();
   assert(!f.gateway.acquisition() && f.gateway.suspended() && !fake_deferred && fan.has_state());
  }
 }
 clean();{Fixture f;stable(f.gateway);assert(f.gateway.request_acquisition(0x24));complete_poll_tx(f,40200);
  receive(f.gateway,report24(1600),40300);assert(!f.gateway.journal());}
 fake_deferred=nullptr;fake_transfers.clear();time_at(0);
 {Fixture f(true);receive(f.gateway,report24(1600),100);assert(!f.gateway.acquisition() && !fake_deferred);}
}
static void test_one_shot_secondary_safety() {
 // Entry requires an active, admissible K1 and explicit permission.
 for(unsigned guard=2;guard<4;guard++) {
  clean();Fixture f;
  auto r=frame(0x21,guard==2?0:guard==3?2450:2200);
  receive(f.gateway,r,100);receive(f.gateway,r,20100);receive(f.gateway,r,60100);
  assert(!fake_deferred);
 }
 for(bool external : {false,true}) {
  clean();Fixture f;
  stable(f.gateway);assert(f.gateway.request_acquisition(0x20));receive(f.gateway,frame(),60100);assert(fake_deferred && f.gateway.acquisition()==10);
  complete_poll_tx(f,60200);
  // Direct jump to 24, fresh K1 differs from departure: restoration must use 23, not 22.
  receive(f.gateway,report24(2300),60300);
  time_at(80300);f.gateway.loop();assert(fake_deferred && f.gateway.journal()==1);
  assert(f.gateway.session().command().value==2200);
  complete_poll_tx(f,80400,88);
  receive(f.gateway,frame(0x21,external?2350:2200),80500);
  if(external) {
   time_at(140500);f.gateway.loop();receive(f.gateway,frame(0x21,2350),140600);
   assert(!fake_deferred && !f.gateway.journal());
  }
  else {
   // Write aptitude alone does not bypass the 60-second temporary-target hold.
   receive(f.gateway,frame(0x21,2200),100500);receive(f.gateway,frame(0x21,2200),120500);
   assert(!fake_deferred);receive(f.gateway,frame(0x21,2200),140500);
   assert(fake_deferred && f.gateway.journal()==2);
   assert(f.gateway.session().command().value==2300);
   complete_poll_tx(f,140600,88);receive(f.gateway,frame(0x21,2300),140700);
   assert(!f.gateway.journal() && !f.gateway.acquisition());
  }
  // A completed one-shot request never starts another technical acquisition.
  receive(f.gateway,frame(),180700);receive(f.gateway,frame(),200700);receive(f.gateway,frame(),220700);
  assert(!fake_deferred);
  receive(f.gateway,frame(),960100);receive(f.gateway,frame(),980100);receive(f.gateway,frame(),1000100);
  assert(!fake_deferred && !f.gateway.acquisition());
 }
 // Follow observed 22/23 pages, then accept spontaneous 21 before any nudge.
 clean();{
  Fixture f;
  stable(f.gateway);assert(f.gateway.request_acquisition(0x23));receive(f.gateway,frame(),60100);complete_poll_tx(f,60200);
  Frame p22{};p22.size=sizeof(capture_22);std::copy(capture_22,capture_22+p22.size,p22.bytes.begin());
  receive(f.gateway,p22,70100);time_at(71100);f.gateway.loop();assert(fake_deferred);
  complete_poll_tx(f,71200);
  Frame p23{};p23.size=sizeof(capture_23);std::copy(capture_23,capture_23+p23.size,p23.bytes.begin());
  receive(f.gateway,p23,80100);time_at(81100);f.gateway.loop();assert(fake_deferred);
  complete_poll_tx(f,81200);receive(f.gateway,report24(2200),90100);
  receive(f.gateway,frame(),100100);assert(!fake_deferred && !f.gateway.journal() && !f.gateway.acquisition());
 }
 // Spontaneous acquisition of every technical page suppresses an unnecessary excursion.
 clean();{
  Fixture f;
  receive(f.gateway,frame(0x20),100);
  Frame p22{};p22.size=sizeof(capture_22);std::copy(capture_22,capture_22+p22.size,p22.bytes.begin());
  receive(f.gateway,p22,200);
  Frame p23{};p23.size=sizeof(capture_23);std::copy(capture_23,capture_23+p23.size,p23.bytes.begin());
  receive(f.gateway,p23,300);receive(f.gateway,report24(),400);
  receive(f.gateway,frame(),1000);receive(f.gateway,frame(),21000);receive(f.gateway,frame(),61000);
  assert(!fake_deferred);
 }
 // A report queued during the durable commit defers submission instead of suspending.
 clean();{
  Fixture f;
  stable(f.gateway);assert(f.gateway.request_acquisition(0x20));receive(f.gateway,frame(0x21,1600),60100);complete_poll_tx(f,60200);
  receive(f.gateway,report24(1600),60300);
  fake_nvs_commit_hook=[](){fake_nvs_commit_hook=nullptr;auto r=report24(1600);enqueue_fragment(r,0,64);enqueue_fragment(r,64,23);};
  time_at(80300);f.gateway.loop();assert(!fake_deferred && !f.gateway.suspended());
  time_at(80400);f.gateway.loop();assert(fake_deferred && f.gateway.session().command().value==1700);
 }
 // Durable journal survives a reboot; an already-submitted restore is never replayed.
 for(bool restore_sent : {false,true}) {
  clean();{
   Fixture f;
   stable(f.gateway);assert(f.gateway.request_acquisition(0x20));receive(f.gateway,frame(),60100);complete_poll_tx(f,60200);
   receive(f.gateway,report24(2200),60300);time_at(80300);f.gateway.loop();
   if(restore_sent) {
    complete_poll_tx(f,80400,88);receive(f.gateway,frame(0x21,2100),80500);
    receive(f.gateway,frame(0x21,2100),100500);receive(f.gateway,frame(0x21,2100),120500);
    assert(!fake_deferred);receive(f.gateway,frame(0x21,2100),140500);
    assert(f.gateway.journal()==2);
   }
  }
  fake_deferred=nullptr;fake_transfers.clear();time_at(0);
  {Fixture f;receive(f.gateway,frame(0x21,2100),100);
   if(restore_sent) {assert(!fake_deferred && f.gateway.suspended());}
   else {
    assert(!fake_deferred && f.gateway.journal()==1);
    receive(f.gateway,frame(0x21,2100),20100);receive(f.gateway,frame(0x21,2100),40100);
    receive(f.gateway,frame(0x21,2100),60100);
    assert(fake_deferred && f.gateway.journal()==2);
    complete_poll_tx(f,60200,88);receive(f.gateway,frame(0x21,2200),60300);
    assert(!f.gateway.journal());
   }
  }
 }
 // Failed journal persistence must prevent the temporary write.
 clean();{
  Fixture f;
  stable(f.gateway);assert(f.gateway.request_acquisition(0x20));receive(f.gateway,frame(),60100);complete_poll_tx(f,60200);
  receive(f.gateway,report24(2200),60300);fake_nvs_commit_ok=false;
  time_at(80300);f.gateway.loop();assert(!fake_deferred && f.gateway.suspended());
 }
 // The 20+21 batch must not trigger another ACK20 from the frame callback.
 clean();{
  Fixture f;
  stable(f.gateway);assert(f.gateway.request_acquisition(0x20));complete_poll_tx(f,40200);
  receive(f.gateway,frame(0x20),40300);time_at(41300);f.gateway.loop();assert(!fake_deferred); // cooldown
  receive(f.gateway,frame(),41310);assert(!fake_deferred && !f.gateway.acquisition());
 }
 // 80 second report20 interval remains available, while writes remain unavailable.
 clean();{Fixture f;receive(f.gateway,frame(0x20),100);time_at(80100);f.gateway.loop();assert(f.available.state);}
}
static void test_raw_report_sensors() {
 for(bool aqua:{false,true}) {
  clean();Fixture f;f.gateway.set_model_aqua(aqua);
  esphome::sensor::Sensor system,parameter,byte,word,tail,technical;
  f.gateway.set_raw_sensor(0,0x20,7,2,&system);
  f.gateway.set_secondary_sensor(42,&parameter);
  f.gateway.set_raw_sensor(2,0x21,74,1,&byte);
  f.gateway.set_raw_sensor(3,0x21,84,2,&word);
  f.gateway.set_raw_sensor(4,0x21,87,1,&tail);
  f.gateway.set_raw_sensor(5,0x24,65,2,&technical);
  auto info=frame(0x20);info.bytes[7]=0xFF;info.bytes[8]=0xFF;seal(info.bytes.data(),info.size);
  receive(f.gateway,info,1100);assert(system.has_state() && system.state==65535);
  auto limits=report22();limits.bytes[39]=200;limits.bytes[40]=0;seal(limits.bytes.data(),limits.size);
  receive(f.gateway,limits,2200);assert(parameter.has_state() && parameter.state==200 && system.state==65535);
  auto normal=frame();normal.bytes[74]=255;normal.bytes[75]=0x5A;normal.bytes[84]=0xFF;normal.bytes[85]=0xFF;
  normal.bytes[86]=12;normal.bytes[87]=0;seal(normal.bytes.data(),normal.size);
  receive(f.gateway,normal,3300);
  assert(byte.has_state() && byte.state==255 && word.state==65535 && tail.has_state() && tail.state==0);
  auto probes=report24();probes.bytes[65]=0x60;probes.bytes[66]=0xF0;seal(probes.bytes.data(),probes.size);
  receive(f.gateway,probes,4400);
  assert(technical.has_state() && technical.state==61536); // Raw marker is not a physical -40 C.
  assert(byte.has_state() && word.has_state() && tail.has_state());
  assert(system.has_state() && parameter.has_state());
  time_at(64401);f.gateway.loop();assert(technical.has_state());
  receive(f.gateway,probes,65000);assert(technical.has_state());
  auto corrupt=normal;corrupt.bytes[87]=99; // Invalid checksum must not publish the new byte.
  receive(f.gateway,corrupt,66000);assert(tail.has_state() && technical.has_state());
  receive(f.gateway,normal,67100);assert(tail.has_state() && tail.state==0 && technical.has_state());
  normal.bytes[0]=0xFA;normal.bytes[87]=42;seal(normal.bytes.data(),normal.size);
  receive(f.gateway,normal,68200);assert(tail.has_state()); // Wrong report-21 signature.
  assert(system.has_state() && parameter.has_state() && !fake_deferred && in_count()==0);
 }
}
static void test_indoor_fan_speed() {
 for(bool aqua : {false,true}) {
  clean(); {Fixture f;f.gateway.set_developer_mode(false);f.gateway.set_model_aqua(aqua);
   esphome::sensor::Sensor fan;f.gateway.set_secondary_sensor(22,&fan);
   auto report=report24();report.bytes[39]=0xf8;report.bytes[40]=0x0c;seal(report.bytes.data(),report.size);
   receive(f.gateway,report,1100);assert(fan.has_state() && std::fabs(fan.state-332.0f)<0.001f);
   report.bytes[39]=0;report.bytes[40]=0;seal(report.bytes.data(),report.size);
   receive(f.gateway,report,2200);assert(fan.has_state() && fan.state==0);
   report.bytes[39]=100;receive(f.gateway,report,3300);assert(fan.state==0 && fan.has_state());
  }
 }
}
static void test_compressor_frequencies() {
 for(bool aqua : {false,true}) {
  clean(); {Fixture f;f.gateway.set_model_aqua(aqua);
   esphome::sensor::Sensor target,actual,top,bottom,fan;
   f.gateway.set_secondary_sensor(27,&target);f.gateway.set_secondary_sensor(28,&actual);
   f.gateway.set_secondary_sensor(7,&top);f.gateway.set_secondary_sensor(8,&bottom);
   f.gateway.set_secondary_sensor(22,&fan);
   // Nonzero full-width values from the AquaAIR 7 December capture.
   auto r=report24();const unsigned offsets[]={39,41,43,47,49};const uint16_t values[]={4422,538,402,4329,1673};
   for(unsigned i=0;i<5;i++){r.bytes[offsets[i]]=values[i]&255;r.bytes[offsets[i]+1]=values[i]>>8;}
   seal(r.bytes.data(),r.size);receive(f.gateway,r,1100);
   assert(target.has_state() && std::fabs(target.state-53.8f)<0.001f);
   assert(actual.has_state() && std::fabs(actual.state-40.2f)<0.001f);
   assert(fan.has_state() && std::fabs(fan.state-442.2f)<0.001f);
   if(aqua){assert(std::fabs(top.state-43.29f)<0.001f && std::fabs(bottom.state-16.73f)<0.001f);}
   else assert(!top.has_state() && !bottom.has_state());
   r.bytes[41]=r.bytes[42]=r.bytes[43]=r.bytes[44]=0;seal(r.bytes.data(),r.size);
   receive(f.gateway,r,2200);assert(target.has_state() && target.state==0 && actual.has_state() && actual.state==0);
   r.bytes[41]=1;receive(f.gateway,r,3300);assert(target.has_state() && actual.has_state());
   seal(r.bytes.data(),r.size);receive(f.gateway,r,4400);assert(target.has_state() && actual.has_state());
   time_at(64401);f.gateway.loop();assert(target.has_state() && actual.has_state());
   receive(f.gateway,r,65000);receive(f.gateway,frame(),66100);assert(target.has_state() && actual.has_state());
  }
 }
}
static void test_shared_probe_sensors() {
 for(bool aqua : {false,true}) {
  clean(); {Fixture f; f.gateway.set_developer_mode(false); f.gateway.set_model_aqua(aqua);
   esphome::sensor::Sensor th5,th6,th3,thor,th4,hp,pressure,raw75; esphome::sensor::Sensor *sensors[]={&th5,&th6,&th3,&thor};
   f.gateway.set_secondary_sensor(29,&th4);f.gateway.set_secondary_sensor(11,&hp);f.gateway.set_secondary_sensor(30,&pressure);
   f.gateway.set_raw_sensor(32,0x24,75,2,&raw75);
   for(unsigned i=0;i<4;i++) f.gateway.set_secondary_sensor(23+i,sensors[i]);
   auto report=report24(); const unsigned offsets[]={51,53,59,67}; const int16_t values[]={4664,4576,4731,-10};
   for(unsigned i=0;i<4;i++){report.bytes[offsets[i]]=uint16_t(values[i])&255;report.bytes[offsets[i]+1]=uint16_t(values[i])>>8;}
   // Synthetic distinct values verify signed temperature/pressure and unsigned raw 75.
   const unsigned extra_offsets[]={57,61,63,75};const uint16_t extra_values[]={2791,uint16_t(-2705),40000,61536};
   for(unsigned i=0;i<4;i++){report.bytes[extra_offsets[i]]=extra_values[i]&255;report.bytes[extra_offsets[i]+1]=extra_values[i]>>8;}
   seal(report.bytes.data(),report.size);receive(f.gateway,report,1100);
   for(unsigned i=0;i<4;i++) assert(sensors[i]->has_state() && std::fabs(sensors[i]->state-values[i]/100.0f)<0.001f);
   assert(raw75.has_state() && raw75.state==61536);
   if(aqua) assert(std::fabs(th4.state-27.91f)<0.001f && std::fabs(hp.state+27.05f)<0.001f && std::fabs(pressure.state+255.36f)<0.001f);
   else assert(!th4.has_state() && !hp.has_state() && !pressure.has_state());
   report.bytes[51]=0x60;report.bytes[52]=0xf0;seal(report.bytes.data(),report.size);receive(f.gateway,report,2200);assert(th5.has_state() && std::fabs(th5.state-46.64f)<0.001f);
  }
 }
}
static void test_aquaair_valves_and_pressure() {
 const float pressures[]={-0.76f,-0.22f,0.28f,1.58f,9.66f,10.02f};
 const unsigned angles[][4]={{90,45,90,45},{90,45,90,45},{90,45,90,45},{90,90,90,53},{0,0,69,69},{0,0,0,0}};
 for(bool aqua : {false,true}) {
  clean(); {esphome::sensor::Sensor valves[4],raw[4],pressure,raw_pressure;
   Fixture f;f.gateway.set_model_aqua(aqua);
   for(unsigned i=0;i<4;i++) {
    f.gateway.set_secondary_sensor(82+i,&valves[i]);
    if(!aqua)f.gateway.set_raw_sensor(i,0x24,29+2*i,2,&raw[i]);
   }
   f.gateway.set_secondary_sensor(30,&pressure);
   if(!aqua)f.gateway.set_raw_sensor(4,0x24,63,2,&raw_pressure);
   Frame r{};r.size=87;
   for(unsigned n=0;n<6;n++) {
    std::copy_n(aquaair_ecs_captures[n],87,r.bytes.begin());receive(f.gateway,r,1100+n*1100);
    for(unsigned i=0;i<4;i++) {
     assert(valves[i].has_state()==aqua);
     if(aqua)assert(valves[i].state==angles[n][i]);
     else assert(raw[i].has_state() && raw[i].state==angles[n][i]);
    }
    if(aqua)assert(pressure.has_state() && std::fabs(pressure.state-pressures[n])<0.001f);
    else assert(!pressure.has_state() && raw_pressure.state==le16(r.bytes.data()+63));
   }
   const auto publications=valves[0].publications;
   receive(f.gateway,r,7700);assert(valves[0].publications==publications);
   time_at(67701);f.gateway.loop();
   for(unsigned i=0;i<4;i++)assert(valves[i].has_state()==aqua && raw[i].has_state()!=aqua);
   assert(pressure.has_state()==aqua);
   receive(f.gateway,r,69000);receive(f.gateway,frame(),70100);
   for(unsigned i=0;i<4;i++)assert(valves[i].has_state()==aqua && raw[i].has_state()!=aqua);
   receive(f.gateway,r,71200);r.bytes[86]^=1;receive(f.gateway,r,72300);
   for(unsigned i=0;i<4;i++)assert(valves[i].has_state()==aqua && raw[i].has_state()!=aqua);
   assert(pressure.has_state()==aqua && !fake_deferred && in_count()==0);
  }
 }
}
static void test_unknown_83() {
 clean(); {Fixture f;f.gateway.set_developer_mode(false);esphome::sensor::Sensor routing;
  f.gateway.set_unknown_83(&routing);
  const uint8_t values[]={0,1,2,3,4,5,6,255};
  for(unsigned i=0;i<8;i++) {
   auto r=frame();r.bytes[83]=values[i];seal(r.bytes.data(),r.size);receive(f.gateway,r,1100+i*1100);
   assert(routing.state==values[i]);
  }
  auto bad=frame();bad.bytes[83]=2;receive(f.gateway,bad,10000); // checksum not repaired
  assert(routing.has_state());
  receive(f.gateway,frame(0x20),11100);assert(routing.has_state());
 }
}
static void test_unknown_86() {
 clean(); {
  esphome::sensor::Sensor raw;Fixture f;f.gateway.set_unknown_86(&raw);assert(!raw.has_state());
  const uint8_t values[]={0,9,10,11,128,255};
  for(unsigned i=0;i<6;i++) {
   auto r=frame();r.bytes[85]=0xA5;r.bytes[86]=values[i];r.bytes[87]=0x5A;seal(r.bytes.data(),r.size);
   receive(f.gateway,r,1100+i*1100);
   assert(raw.has_state() && raw.state==values[i] && f.gateway.session().report.unknown_86==values[i]);
  }
  const auto count=raw.publications;
  auto r=frame(0x21,2350);r.bytes[81]=2;r.bytes[86]=255;seal(r.bytes.data(),r.size);receive(f.gateway,r,7700);
  assert(raw.state==255 && raw.publications==count); // No interpretation from mode/target changes.
 }
 for(unsigned loss=0;loss<4;loss++) {
  clean();esphome::sensor::Sensor raw;Fixture f;f.gateway.set_unknown_86(&raw);stable(f.gateway);assert(raw.has_state());
  if(loss==0)receive(f.gateway,frame(0x20),41200);
  else if(loss==1){time_at(100101);f.gateway.loop();}
  else if(loss==2){fake_suspended=true;time_at(41200);f.gateway.loop();}
  else {auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,41200);}
  assert(raw.has_state());
 }
 clean(); {
  esphome::sensor::Sensor raw;Fixture f;f.gateway.set_unknown_86(&raw);stable(f.gateway);
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();complete_poll_tx(f,44000);
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  receive(f.gateway,energy,44500);assert(f.climate.has_state() && raw.has_state()); // Native measurement retention.
 }
}
static void test_unknown_words() {
 clean(); {Fixture f; esphome::sensor::Sensor sensors[8];
  for (unsigned i=0;i<8;i++) f.gateway.set_unknown_word(i,&sensors[i]);
  auto r=frame(); const unsigned offsets[]={25,27,29,31,65,67,69,71};
  const uint16_t words[]={0,65535,32768,4660,1,65280,255,43981};
  for (unsigned i=0;i<8;i++) {r.bytes[offsets[i]]=words[i]&255;r.bytes[offsets[i]+1]=words[i]>>8;}
  seal(r.bytes.data(),r.size);receive(f.gateway,r,1100);
  for (unsigned i=0;i<8;i++) assert(sensors[i].has_state() && sensors[i].state==words[i]);
  auto bad=r;bad.bytes[25]^=1;receive(f.gateway,bad,2200);
  for (unsigned i=0;i<8;i++) assert(sensors[i].has_state() && sensors[i].state==words[i]);
 }
}
static void test_heating_setback() {
 clean(); {
  esphome::sensor::Sensor setback;Fixture f;f.gateway.set_developer_mode(false);f.gateway.set_heating_setback(&setback);
  auto r=frame();receive(f.gateway,r,1100);assert(setback.has_state() && setback.state==0);
  r.bytes[81]=2;seal(r.bytes.data(),r.size);receive(f.gateway,r,2200);
  assert(setback.state==0); // Eco alone must not synthesize the setback.
  r.bytes[75]=0xC8;seal(r.bytes.data(),r.size);receive(f.gateway,r,3300);
  assert(setback.state==2 && f.climate.target_temperature==22 && f.gateway.session().report.setpoints[0]==2200);
  r.bytes[81]=1;seal(r.bytes.data(),r.size);receive(f.gateway,r,4400);
  assert(setback.state==2 && f.climate.target_temperature==22); // One-report lag back to Comfort.
  r.bytes[75]=0;seal(r.bytes.data(),r.size);receive(f.gateway,r,5500);assert(setback.state==0);
  for(uint16_t raw:{uint16_t(0x1234),uint16_t(0xFFFF)}) {
   r.bytes[75]=raw&255;r.bytes[76]=raw>>8;seal(r.bytes.data(),r.size);receive(f.gateway,r,uint32_t(fake_time/1000)+1100);
   assert(f.gateway.session().report.heating_setback==raw);
   assert(std::fabs(setback.state-raw/100.0f)<0.0001f); // Unsigned LE16, no guessed sentinel/clamp.
   assert(f.climate.target_temperature==22);
  }
 }
 for(unsigned loss=0;loss<4;loss++) {
  clean();esphome::sensor::Sensor setback;Fixture f;f.gateway.set_heating_setback(&setback);stable(f.gateway);assert(setback.has_state());
  if(loss==0)receive(f.gateway,frame(0x20),41200);
  else if(loss==1){time_at(100101);f.gateway.loop();}
  else if(loss==2){fake_suspended=true;time_at(41200);f.gateway.loop();}
  else {auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,41200);}
  assert(setback.has_state());
 }
 // A healthy energy cycle also retains this real P21 measurement.
 clean(); {
  esphome::sensor::Sensor setback;Fixture f;f.gateway.set_heating_setback(&setback);stable(f.gateway);
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();complete_poll_tx(f,44000);
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  receive(f.gateway,energy,44500);assert(f.climate.has_state() && setback.has_state());
 }
}
static void test_new_diagnostic_sensors() {
 clean(); {Fixture f;f.gateway.set_developer_mode(false);
  esphome::sensor::Sensor peak,offpeak;
  f.gateway.set_secondary_sensor(20,&peak);f.gateway.set_secondary_sensor(21,&offpeak);
  Frame tariff{};tariff.size=sizeof(capture_22);std::copy(capture_22,capture_22+tariff.size,tariff.bytes.begin());
  receive(f.gateway,tariff,3300);assert(std::fabs(peak.state-0.270f)<0.0001f && std::fabs(offpeak.state-0.207f)<0.0001f);
  tariff.bytes[87]=0x0f;seal(tariff.bytes.data(),tariff.size);receive(f.gateway,tariff,4400);
  assert(std::fabs(peak.state-0.271f)<0.0001f && std::fabs(offpeak.state-0.207f)<0.0001f);
  tariff.bytes[87]=0x10;receive(f.gateway,tariff,5500);assert(std::fabs(peak.state-0.271f)<0.0001f);
 }
}
static void matrix_irq(void *) {}
static void test_logging_modes() {
 for(bool developer : {false,true}) for(bool raw : {false,true}) {
  clean();Fixture f(false,developer,raw);
  intr_handle_t handle{};void *arg=reinterpret_cast<void *>(0x0100);
  assert(__wrap_esp_intr_alloc(ETS_USB_INTR_SOURCE,ESP_INTR_FLAG_LOWMED,matrix_irq,arg,&handle)==ESP_OK);
  assert((fake_irq_handler!=matrix_irq)==(developer&&raw));
  assert(fake_irq_arg==arg && fake_irq_ret==&handle);
  stable(f.gateway);
  f.gateway.request_setpoint(0,23);assert(fake_deferred);
  deferred();assert(fake_transfers.back().size==88);
  Command expected;assert(setpoint_command(0,23,expected));
  assert(std::equal(expected.frame.bytes.begin(),expected.frame.bytes.begin()+88,fake_transfers.back().buffer));
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();receive(f.gateway,frame(0x21,2300),40300);
  assert(f.gateway.session().status==CommandStatus::CONFIRMED && in_count()==1);
  const auto contains=[](const char *prefix){return std::any_of(fake_logs.begin(),fake_logs.end(),[prefix](const std::string &line){return line.find(prefix)==0;});};
  assert(contains("RAW RX +")== (developer&&raw));
  assert(contains("Settings TX +")== (developer&&raw));
 }

}
static void test_recovery_switch_runtime() {
 clean(); {
  Fixture f(true);
  struct TestSwitch : RecoverySwitch { using RecoverySwitch::write_state; } control;
  control.set_parent(&f.gateway);
  control.write_state(false); assert(!control.state);
  receive(f.gateway,frame(0x20),100);
  assert(!fake_deferred);
  control.write_state(true); assert(control.state);
  receive(f.gateway,frame(0x20),200); assert(fake_deferred);
 }
 clean();
}
static void test_vacation_atomic_transaction() {
 struct Date : VacationDateTime {using VacationDateTime::control;};
 clean(); {
  Fixture f;Date departure,ret;ObservedTextSensor actual_departure,actual_return;esphome::time::RealTimeClock source;
  f.gateway.set_vacation_departure(&actual_departure);f.gateway.set_vacation_return(&actual_return);
  departure.set_parent(&f.gateway);ret.set_parent(&f.gateway);
  f.gateway.set_vacation_departure_draft(&departure);f.gateway.set_vacation_return_draft(&ret);f.gateway.set_time_source(&source);
  auto before=frame(0x21,0);auto clock=fat(2026,12,2,12,0,0);
  for(unsigned i=0;i<4;i++)before.bytes[77+i]=clock>>(8*i);seal(before.bytes.data(),before.size);
  receive(f.gateway,before,100);receive(f.gateway,before,20100);receive(f.gateway,before,40100);
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);tzset();
  departure.control({2026,12,26,10,0,37});assert(departure.second==0);assert(!fake_deferred);
  f.gateway.request_vacation_program();assert(!fake_deferred);
  ret.control({2026,12,29,10,0,59});assert(ret.second==0);assert(!fake_deferred);
  assert(!actual_departure.has_state() && !actual_return.has_state());
  f.gateway.request_vacation_program();assert(fake_deferred);deferred();
  auto tx=fake_transfers.back();assert(tx.size==88 && tx.buffer[13]==0xff);
  auto after=before;
  for(unsigned i=5;i<13;i++)after.bytes[i]=tx.buffer[i];seal(after.bytes.data(),after.size);
  receive(f.gateway,after,40200);assert(f.gateway.session().pending());
  driver->xfer_cb(0,0x81,0,88);time_at(40300);f.gateway.loop();
  auto wrong=after;wrong.bytes[5]^=2;seal(wrong.bytes.data(),wrong.size);
  receive(f.gateway,wrong,40400);assert(f.gateway.session().pending());
  receive(f.gateway,after,40500);assert(f.gateway.session().status==CommandStatus::CONFIRMED);
  assert(f.gateway.session().report.setpoints[0]==0 && departure.day==26 && ret.day==29);
  time_at(42000);f.gateway.loop();assert(actual_departure.has_state() && actual_return.has_state());
  const auto count=in_count();ret.control({2027,3,28,2,30,0});assert(ret.month==12 && in_count()==count);
  ret.control({2027,10,31,2,30,0});assert(ret.month==12 && in_count()==count);
  setenv("TZ","UTC0",1);tzset();
 }
}
static Frame zone_targets(const std::array<uint16_t,6> &targets) {
 auto r=frame();
 for(size_t i=0;i<targets.size();i++) {r.bytes[13+2*i]=targets[i]&255;r.bytes[14+2*i]=targets[i]>>8;}
 seal(r.bytes.data(),r.size);return r;
}
static void finish_target(Fixture &f,const Frame &readback,uint32_t at) {
 assert(f.gateway.session().status==CommandStatus::USB_PENDING && fake_deferred);
 deferred();time_at(at);driver->xfer_cb(0,0x81,0,88);f.gateway.loop();
 receive(f.gateway,readback,at+1);
}
static void test_waiting_targets() {
 // Rapid updates preserve the submitted target and keep just the latest successor.
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);
  time_at(40200);f.gateway.request_setpoint(0,23);f.gateway.request_setpoint(0,21.0f);
  assert(f.gateway.waiting_count()==1 && f.climate.target_temperature==21.0f);
  std::vector<float> publications;f.climate.track(publications);
  assert(f.gateway.session().report.setpoints[0]==2200 && f.climate.remembered()==2200);
  assert(f.gateway.session().command().value==2400);
  finish_target(f,frame(0x21,2400),40300);
  assert(f.gateway.session().command().value==2100 && !f.gateway.waiting(0));
  assert(publications.empty()); // No flash of the confirmed predecessor, even within the same loop.
  assert(f.climate.remembered()==2400); // Only readback, not the displayed 21, is remembered.
  finish_target(f,frame(0x21,2100),40400);
  assert(!f.gateway.session().pending() && in_count()==2 && f.climate.target_temperature==21.0f);
  f.gateway.request_setpoint(0,21.0f);assert(!fake_deferred && !f.gateway.waiting(0));
 }
 // Returning to the original observed value is still a successor when another value is in flight.
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);f.gateway.request_setpoint(0,22);
  finish_target(f,frame(0x21,2400),40200);assert(f.gateway.session().command().value==2200 && fake_deferred);
  finish_target(f,frame(),40300);assert(in_count()==2);
 }
 // Six-zone automation; a busy-zone replacement must not jump ahead of older zones.
 clean(); {
  Fixture f;std::array<uint16_t,6> targets{{2200,2200,2200,2200,2200,2200}};
  for(uint8_t i=0;i<6;i++) f.gateway.enable_zone(i);
  const auto initial=zone_targets(targets);receive(f.gateway,initial,100);receive(f.gateway,initial,20100);receive(f.gateway,initial,40100);
  f.gateway.set_energy_poll_interval(1000);f.gateway.request_setpoint(0,24);
  for(uint8_t i=1;i<6;i++) {time_at(40100+i);f.gateway.request_setpoint(i,23);}
  time_at(40110);f.gateway.request_setpoint(0,21.0f);
  time_at(40120);f.gateway.request_setpoint(1,21.0f);
  assert(f.gateway.waiting_count()==6);
  for(uint8_t i=0;i<6;i++) {
   assert(f.gateway.session().command().zone==i);
   targets[i]=i==0?2400:i==1?2100:2300;
   finish_target(f,zone_targets(targets),41000+i*1000);
   assert(f.gateway.acquisition()==0);
  }
  assert(f.gateway.session().command().zone==0 && f.gateway.session().command().value==2100);
  targets[0]=2100;finish_target(f,zone_targets(targets),47000);
  assert(in_count()==7 && !f.gateway.waiting_count());
 }
 // A burst during queued RX is not sent until it has been decoded.
 for(bool external:{false,true}) {
  clean();Fixture f;stable(f.gateway);
  const auto rx=frame(0x21,external?2300:2200);
  enqueue_fragment(rx,0,64);enqueue_fragment(rx,64,26);
  f.gateway.request_setpoint(0,24);assert(f.gateway.waiting(0) && !fake_deferred && f.climate.target_temperature==24);
  time_at(40200);f.gateway.loop();
  assert(!f.gateway.waiting(0) && bool(fake_deferred)==!external);
  if(external)assert(f.last_message.state.find("changed externally")!=std::string::npos);
 }
}
static void test_waiting_display_precedence() {
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);
  f.gateway.request_setpoint(0,23);assert(f.climate.target_temperature==23);
  f.gateway.request_setpoint(0,50);assert(f.climate.target_temperature==23 && f.gateway.waiting(0));
  f.gateway.request_setpoint(0,24);assert(f.climate.target_temperature==24 && !f.gateway.waiting(0));
  f.gateway.request_setpoint(0,22);assert(f.climate.target_temperature==22 && f.gateway.waiting(0));
  std::vector<float> values;f.climate.track(values);
  finish_target(f,frame(0x21,2400),40200);
  assert(values.empty() && f.climate.target_temperature==22 && f.climate.remembered()==2400);
  assert(f.gateway.session().command().value==2200);
  finish_target(f,frame(),40300);assert(in_count()==2);
 }
 // A climate on_state automation may replace Air during publication. The older
 // projection must not overwrite the select after the nested publication.
 clean(); {
  std::vector<size_t> values;bool replaced=false;TestModeSelect air;Fixture f;
  air.set_parent(&f.gateway,false);f.gateway.set_air_mode(&air);stable(f.gateway);air.track(values);
  f.climate.on_change([&](){if(!replaced){replaced=true;f.gateway.request_mode(false,6);}});
  f.gateway.request_mode(false,5);
  assert(replaced && air.index()==6 && values==std::vector<size_t>{6});
  auto state=frame();state.bytes[81]=5;seal(state.bytes.data(),state.size);finish_target(f,state,40200);
  state.bytes[81]=6;seal(state.bytes.data(),state.size);finish_target(f,state,40300);
  assert(in_count()==2 && air.index()==6);
 }

 for(bool ecs:{false,true}) {
  clean();TestModeSelect select;Fixture f;select.set_parent(&f.gateway,ecs);
  f.gateway.set_model_aqua(true);if(ecs)f.gateway.set_ecs_mode(&select);else f.gateway.set_air_mode(&select);
  stable(f.gateway);f.gateway.request_mode(ecs,2);f.gateway.request_mode(ecs,0);
  assert(select.index()==0);
  std::vector<size_t> values;select.track(values);
  auto state=frame();state.bytes[ecs?82:81]=2;seal(state.bytes.data(),state.size);
  finish_target(f,state,40200);
  assert(values.empty() && select.index()==0 && f.gateway.session().command().value==0);
  state.bytes[ecs?82:81]=0;seal(state.bytes.data(),state.size);finish_target(f,state,40300);
  assert(in_count()==2 && select.index()==0);
 }
}
static void test_waiting_target_expiry_and_conflicts() {
 // Deadline is per intention, absolute, and wraps safely. Replacing a different
 // zone or processing reports must not refresh it; an actual new intention may.
 for(uint32_t start:{40100U,UINT32_MAX-30000}) {
  clean();Fixture f;receive(f.gateway,frame(),start-40000);receive(f.gateway,frame(),start-20000);receive(f.gateway,frame(),start);
  f.gateway.request_setpoint(0,24);time_at(start+1);f.gateway.request_setpoint(0,23);
  deferred();receive(f.gateway,frame(),start+20000);receive(f.gateway,frame(),start+40000);
  time_at(start+50000);driver->xfer_cb(0,0x81,0,88);f.gateway.loop();
  receive(f.gateway,frame(),start+60000);receive(f.gateway,frame(),start+80000);
  time_at(start+90000);f.gateway.loop();assert(f.gateway.waiting(0));
  receive(f.gateway,frame(),start+90001);assert(!f.gateway.waiting(0) && !fake_deferred);
  assert(f.last_message.state.find("Expired")!=std::string::npos);
  assert(f.climate.target_temperature==24 && f.climate.remembered()==2200);
 }
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);f.gateway.request_setpoint(0,23);
  deferred();time_at(40200);driver->xfer_cb(0,0x81,0,88);f.gateway.loop();
  receive(f.gateway,frame(),60000);time_at(70000);f.gateway.request_setpoint(0,21.0f);
  receive(f.gateway,frame(0x21,2400),100100); // replacement is still under its own deadline
  assert(fake_deferred && f.gateway.session().command().value==2100);
 }
 // Detect external targets, including a change then return in one event drain,
 // and changes of air mode. Preserve unrelated-zone changes.
 for(unsigned change=0;change<4;change++) {
  clean();Fixture f;f.gateway.enable_zone(1);
  std::array<uint16_t,6> targets{{2200,2200,0,0,0,0}};
  auto initial=zone_targets(targets);receive(f.gateway,initial,100);receive(f.gateway,initial,20100);receive(f.gateway,initial,40100);
  f.gateway.request_setpoint(0,24);f.gateway.request_setpoint(1,23);
  auto changed=initial;
  if(change==0 || change==1) {targets[1]=2250;changed=zone_targets(targets);}
  if(change==2) {changed.bytes[81]=5;seal(changed.bytes.data(),changed.size);}
  if(change==3) {targets[0]=2250;changed=zone_targets(targets);}
  time_at(40200);enqueue_fragment(changed,0,64);enqueue_fragment(changed,64,26);
  if(change==1) {enqueue_fragment(initial,0,64);enqueue_fragment(initial,64,26);}
  f.gateway.loop();assert(f.gateway.waiting(1)==(change==3));
 }
 // Recheck effective limits at dispatch; never clamp a queued target.
 clean(); {
  Fixture f;f.gateway.enable_zone(1);std::array<uint16_t,6> targets{{2200,2200,0,0,0,0}};
  const auto initial=zone_targets(targets);receive(f.gateway,initial,100);receive(f.gateway,initial,20100);receive(f.gateway,initial,40100);
  f.gateway.request_setpoint(0,24);f.gateway.request_setpoint(1,24);
  f.gateway.limits({{16,23,22,31}}); // same observation path as a decoded report 22
  targets[0]=2400;finish_target(f,zone_targets(targets),40200);
  assert(!f.gateway.waiting(1) && !fake_deferred && in_count()==1);
  assert(f.last_message.state.find("Choose a valid temperature")!=std::string::npos);
 }
}
static void test_waiting_targets_energy_and_failures() {
 // Follow the measured ~23 s energy cycle. Controls retain their observed
 // state, but no setting is sent until the actual report 21 returns.
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.set_energy_poll_interval(3600000);
  time_at(41100);f.gateway.loop();assert(fake_deferred && f.gateway.acquisition());
  f.gateway.request_setpoint(0,23);assert(f.gateway.waiting(0));
  complete_poll_tx(f,44300);
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  receive(f.gateway,energy,44400);assert(f.climate.has_state() && f.climate.target_temperature==23 && f.gateway.waiting(0));
  f.gateway.request_setpoint(0,21.0f);assert(f.gateway.waiting(0) && f.climate.has_state());
  time_at(46100);f.gateway.loop();assert(fake_deferred);complete_poll_tx(f,64300);
  receive(f.gateway,frame(),64400);
  assert(f.gateway.session().command().value==2100 && fake_deferred && !f.gateway.waiting(0));
  finish_target(f,frame(0x21,2100),65000);assert(in_count()==3);
 }
 // A slow energy excursion loses the old intention at its deadline, even with
 // fresh energy reports once the source 21 context expires. Never send it on eventual recovery.
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();
  f.gateway.request_setpoint(0,23);complete_poll_tx(f,44000);
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  receive(f.gateway,energy,44500);time_at(46100);f.gateway.loop();complete_poll_tx(f,47000);
  receive(f.gateway,energy,65000);receive(f.gateway,energy,85000);receive(f.gateway,energy,101100);
  assert(!f.gateway.waiting(0) && in_count()==2);
  receive(f.gateway,frame(),102000);assert(!fake_deferred && in_count()==2);
 }
 // Every real discontinuity cancels unsent work. The original setting is never
 // replayed, and a newly constructed component starts without intentions.
 for(unsigned failure=0;failure<8;failure++) {
  clean();Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);f.gateway.request_setpoint(0,23);
  deferred();time_at(40200);
  if(failure==0) fake_suspended=true;
  else if(failure==1) {driver->reset(0);open_interfaces();}
  else if(failure==2) driver->xfer_cb(0,0x81,1,0);
  else if(failure==3) {auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,40200);}
  else if(failure==4) {
   driver->xfer_cb(0,0x81,0,88);f.gateway.loop();
   receive(f.gateway,frame(),60000);receive(f.gateway,frame(),80000);receive(f.gateway,frame(),100200);
  } else if(failure==5) {
   driver->xfer_cb(0,0x81,0,88);f.gateway.loop();
   auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,40300);assert(f.gateway.waiting(0));
   receive(f.gateway,bad,40400);
  } else if(failure==6) f.gateway.on_shutdown();
  else {
   // Overflow the RX event queue without relying on a successor packet.
   for(unsigned i=0;i<40;i++) enqueue_fragment(frame(),0,0);
  }
  f.gateway.loop();assert(!f.gateway.waiting_count() && in_count()==1 && !fake_deferred);
 }
 clean(); {Fixture f;assert(!f.gateway.waiting_count());f.gateway.request_setpoint(0,23);assert(!fake_deferred && !f.gateway.waiting_count());}
}
static void test_waiting_targets_admission() {
 clean(); {
  Fixture f;receive(f.gateway,frame(),100);assert(f.gateway.request_acquisition(0x23));
  f.gateway.request_setpoint(0,50);assert(f.gateway.acquisition() && !f.gateway.waiting_count() && !fake_deferred);
 }
 clean(); {
  Fixture f;stable(f.gateway);auto unknown=frame();unknown.bytes[81]=0xFF;seal(unknown.bytes.data(),unknown.size);
  receive(f.gateway,unknown,42000);f.gateway.request_setpoint(0,23);assert(!fake_deferred && !f.gateway.waiting_count());
 }
 // Developer navigation / monitoring and K1 ownership never acquire waiting work.
 for(bool monitoring:{false,true}) {
  clean();Fixture f;stable(f.gateway);assert(f.gateway.request_acquisition(0x24));
  if(monitoring) {complete_poll_tx(f,40200);receive(f.gateway,report24(2200),40300);}
  f.gateway.request_setpoint(0,23);assert(!f.gateway.waiting_count());
 }
 // A newer Off intention replaces the waiting temperature and is dispatched
 // only after the active target has completed.
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);f.gateway.request_setpoint(0,23);
  f.gateway.request_zone_mode(0,esphome::climate::CLIMATE_MODE_OFF);assert(f.gateway.waiting_count()==1);
  finish_target(f,frame(0x21,2400),40200);assert(fake_deferred && f.gateway.session().command().value==0);
  finish_target(f,frame(0x21,0),40300);assert(!fake_deferred && in_count()==2);
 }
 // Logging can block or receive an event; recheck the absolute deadline and USB
 // guards after logging, before session admission.
 for(bool expire:{false,true}) {
  clean();Fixture f;f.gateway.set_raw_logging(true);stable(f.gateway);
  fake_log_hook=[&](){if(expire)time_at(130100);else enqueue_fragment(frame(),0,64);};
  f.gateway.request_setpoint(0,24);assert(!fake_deferred);
  if(expire) {f.gateway.loop();assert(!f.gateway.waiting_count());}
  else {enqueue_fragment(frame(),64,26);time_at(40200);f.gateway.loop();assert(fake_deferred);}
 }
}
static Frame energy_report() {
 Frame r{};r.size=sizeof(capture_26);std::copy(capture_26,capture_26+r.size,r.bytes.begin());return r;
}
static void test_explicit_zone_reactivation() {
 using namespace esphome::climate;
 for(uint8_t air:{1,5}) for(bool combined:{false,true}) {
  esphome::fake_preferences.clear();clean();Fixture f;
  auto state=frame(0x21,0);state.bytes[81]=air;seal(state.bytes.data(),state.size);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  assert(!fake_deferred && f.climate.remembered()==0 && std::isnan(f.climate.target_temperature));
  ClimateCall call;call.mode=air==1?CLIMATE_MODE_HEAT:CLIMATE_MODE_COOL;
  f.climate.control(call);assert(!fake_deferred && !f.gateway.waiting_count());
  assert(f.last_message.state.find("provide a target temperature in Home Assistant")!=std::string::npos);
  if(!combined)call.mode.reset();call.target=23;
  f.climate.control(call);
  assert(fake_deferred && f.gateway.session().command().value==2300);
  assert(f.climate.target_temperature==23 && f.climate.mode==(air==1?CLIMATE_MODE_HEAT:CLIMATE_MODE_COOL));
  assert(f.gateway.session().report.setpoints[0]==0 && f.climate.remembered()==0 && esphome::fake_preferences.empty());
  state.bytes[13]=0xFC;state.bytes[14]=0x08;seal(state.bytes.data(),state.size);
  finish_target(f,state,40200);
  assert(f.climate.remembered()==2300 && !esphome::fake_preferences.empty() && in_count()==1);
 }
 for(unsigned invalid=0;invalid<7;invalid++) {
  esphome::fake_preferences.clear();clean();Fixture f;
  auto state=frame(0x21,0);if(invalid==0)state.bytes[81]=0;seal(state.bytes.data(),state.size);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  ClimateCall call;call.target=23;
  if(invalid==1)call.mode=CLIMATE_MODE_OFF;
  if(invalid==2)call.mode=CLIMATE_MODE_COOL;
  if(invalid==3)call.target=25; // Outside effective heating limits.
  if(invalid==4)call.target=NAN;
  if(invalid==5)call.target=INFINITY;
  if(invalid==6)call.mode=static_cast<ClimateMode>(3);
  f.climate.control(call);
  assert(!fake_deferred && !f.gateway.waiting_count() && in_count()==0 && f.climate.remembered()==0);
  assert(std::isnan(f.climate.target_temperature) && f.climate.mode==CLIMATE_MODE_OFF);
 }
 // An explicit temperature overrides an incompatible remembered target, without clamping it.
 esphome::fake_preferences.clear();clean(); {
  Fixture f;f.climate.remember(1800);
  auto state=frame(0x21,0);state.bytes[81]=5;seal(state.bytes.data(),state.size);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  ClimateCall call;call.mode=CLIMATE_MODE_COOL;f.climate.control(call);
  assert(!fake_deferred && f.last_message.state.find("outside current limits")!=std::string::npos);
  call.target=23;f.climate.control(call);
  assert(fake_deferred && f.climate.target_temperature==23 && f.climate.remembered()==1800);
  state.bytes[13]=0xFC;state.bytes[14]=0x08;seal(state.bytes.data(),state.size);finish_target(f,state,40200);
  assert(f.climate.remembered()==2300);
 }
 // Combined requests retain their explicit targets when replacing a pending intention.
 esphome::fake_preferences.clear();clean(); {
  Fixture f;auto state=frame(0x21,0);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  ClimateCall call;call.mode=CLIMATE_MODE_HEAT;call.target=23;f.climate.control(call);
  call.target=24;f.climate.control(call);
  assert(f.gateway.waiting(0) && f.climate.target_temperature==24 && f.climate.remembered()==0);
  finish_target(f,frame(0x21,2300),40200);
  assert(fake_deferred && f.gateway.session().command().value==2400 && f.climate.target_temperature==24);
  assert(f.climate.remembered()==2300);finish_target(f,frame(0x21,2400),40300);assert(in_count()==2);
 }
 // Waiting explicit activation also works in energy acquisition; dispatch checks fresh limits.
 for(bool restrict_limits:{false,true}) {
  esphome::fake_preferences.clear();clean();Fixture f;auto state=frame(0x21,0);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();complete_poll_tx(f,44000);
  receive(f.gateway,energy_report(),44500);
  ClimateCall call;call.mode=CLIMATE_MODE_HEAT;call.target=23;f.climate.control(call);
  call.target=24.0f;f.climate.control(call);
  assert(f.gateway.waiting(0) && f.climate.target_temperature==24.0f && f.climate.remembered()==0);
  if(restrict_limits)f.gateway.limits({{16,23,22,31}});
  time_at(46100);f.gateway.loop();complete_poll_tx(f,47000);receive(f.gateway,state,48000);
  assert(!f.gateway.waiting(0) && bool(fake_deferred)==!restrict_limits);
  if(restrict_limits)assert(std::isnan(f.climate.target_temperature) && f.climate.mode==CLIMATE_MODE_OFF && in_count()==2);
  else {
   assert(f.gateway.session().command().value==2400);
   finish_target(f,frame(0x21,2400),49000);assert(f.climate.remembered()==2400 && in_count()==3);
  }
 }
 // Failure never creates a remembered target, and no new gateway replays it.
 esphome::fake_preferences.clear();clean(); {
  Fixture f;auto state=frame(0x21,0);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  ClimateCall call;call.target=23;f.climate.control(call);deferred();
  fake_suspended=true;time_at(40200);f.gateway.loop();
  assert(f.climate.remembered()==0 && esphome::fake_preferences.empty() && in_count()==1);
  assert(std::isnan(f.climate.target_temperature) && f.climate.mode==CLIMATE_MODE_OFF);
 }
 clean();{Fixture f;assert(f.climate.remembered()==0 && !fake_deferred && !f.gateway.waiting_count());}
}
static void test_energy_all_p21_retention() {
 for(bool aqua:{false,true}) for(unsigned ending=0;ending<6;ending++) {
  clean();esphome::sensor::Sensor gauge,setback,routing,counter,legacy,raw_byte,raw_word,raw_tail;
  ObservedTextSensor clock;esphome::time::RealTimeClock source;Fixture f;
  f.gateway.set_model_aqua(aqua);f.gateway.set_ecs_level(&gauge);f.gateway.set_heating_setback(&setback);
  f.gateway.set_unknown_83(&routing);f.gateway.set_unknown_86(&counter);f.gateway.set_unknown_word(0,&legacy);
  f.gateway.set_raw_sensor(0,0x21,74,1,&raw_byte);f.gateway.set_raw_sensor(1,0x21,84,2,&raw_word);
  f.gateway.set_raw_sensor(2,0x21,87,1,&raw_tail);f.gateway.set_time_source(&source);f.gateway.set_pac_clock(&clock);
  auto state=frame();state.bytes[53]=2;state.bytes[54]=8; // 20.5 C
  state.bytes[25]=0xFF;state.bytes[26]=0xFF;state.bytes[73]=24;state.bytes[74]=255;
  state.bytes[75]=200;state.bytes[83]=2;state.bytes[84]=0x60;state.bytes[85]=0xF0;state.bytes[86]=10;
  const auto when=fat(2026,12,7,1,1,0);for(unsigned i=0;i<4;i++)state.bytes[77+i]=when>>(8*i);
  seal(state.bytes.data(),state.size);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  assert(clock.has_state() && f.candidate.state==20.5f);
  const auto clock_value=clock.state;const auto source_at=f.gateway.session().report_at;
  const auto byte_publications=raw_byte.publications;
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();
  complete_poll_tx(f,44000);receive(f.gateway,energy_report(),44500);
  assert(!f.gateway.session().available(44500) && !f.gateway.session().write_ready(44500));
  assert(f.gateway.session().report_at==source_at && f.gateway.session().age(44500)==4400);
  assert(f.candidate.has_state() && f.candidate.state==20.5f && gauge.state==1 && setback.state==2);
  assert(routing.has_state() && routing.state==2 && counter.state==10 && legacy.state==65535);
  assert(raw_byte.has_state() && raw_byte.state==255 && raw_word.state==61536 && raw_tail.state==0);
  assert(clock.has_state() && clock.state==clock_value && raw_byte.publications==byte_publications);
  f.gateway.request_setpoint(0,23);assert(!fake_deferred && in_count()==1 && f.gateway.waiting(0));
  if(ending==0) { // Fresh P21 updates telemetry and only then permits dispatch.
   time_at(46100);f.gateway.loop();complete_poll_tx(f,47000);
   state.bytes[53]=0x34;state.bytes[54]=8;state.bytes[73]=50;state.bytes[86]=11;state.bytes[74]=7;
   seal(state.bytes.data(),state.size);receive(f.gateway,state,48000);
   assert(f.candidate.state==21 && gauge.state==3 && counter.state==11 && raw_byte.state==7);
   assert(fake_deferred && f.gateway.session().report_at==48000);continue;
  }
  if(ending==1) { // Source expiry is not renewed by repeated P26 reports.
   time_at(46100);f.gateway.loop();complete_poll_tx(f,47000);
   receive(f.gateway,energy_report(),65000);receive(f.gateway,energy_report(),85000);
   time_at(100101);f.gateway.loop();
  } else if(ending==2) {fake_suspended=true;time_at(45000);f.gateway.loop();}
  else if(ending==3)receive(f.gateway,report24(),45000);
  else if(ending==4) {auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,45000);}
  else if(ending==5) {driver->reset(0);open_interfaces();time_at(45000);f.gateway.loop();}
  assert(f.candidate.has_state() && f.candidate.state==20.5f && gauge.state==1 && setback.state==2);
  assert(routing.has_state() && routing.state==2 && counter.state==10 && legacy.state==65535);
  assert(raw_byte.has_state() && raw_byte.state==255 && raw_word.state==61536 && raw_tail.state==0 && clock.has_state());
  assert(raw_byte.publications==byte_publications && f.gateway.session().report_at==source_at);
  assert(!f.gateway.session().write_ready(uint32_t(fake_time/1000)));
 }
 // Independent cycle deadline: P21 arrives while entry USB delivery is still
 // pending, refreshing source age without ending the active acquisition.
 clean();{esphome::sensor::Sensor raw;Fixture f;f.gateway.set_unknown_86(&raw);stable(f.gateway);
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();
  receive(f.gateway,frame(),60000);complete_poll_tx(f,80000);receive(f.gateway,energy_report(),80100);
  assert(raw.has_state() && f.gateway.acquisition());
  time_at(101099);f.gateway.loop();assert(raw.has_state());
  time_at(101100);f.gateway.loop();
  assert(raw.has_state() && !f.candidate.has_state() && f.gateway.session().age(101100)==41100);
 }
 // Measurements also survive unsolicited energy reports and manual acquisition.
 for(bool manual:{false,true}) {
  clean();esphome::sensor::Sensor raw;Fixture f;f.gateway.set_unknown_86(&raw);stable(f.gateway);
  if(manual) {assert(f.gateway.request_acquisition(0x20));complete_poll_tx(f,40200);}
  receive(f.gateway,energy_report(),41000);assert(raw.has_state() && !f.candidate.has_state());
 }
}
static void test_energy_control_retention_and_settings() {
 clean(); {
  std::array<TestZoneClimate,5> extra;
  TestModeSelect air,water;Fixture f;air.set_parent(&f.gateway,false);water.set_parent(&f.gateway,true);
  f.gateway.set_air_mode(&air);f.gateway.set_ecs_mode(&water);f.gateway.set_model_aqua(true);
  for(uint8_t i=1;i<6;i++) {f.gateway.enable_zone(i);f.gateway.set_zone_climate(i,&extra[i-1]);extra[i-1].set_parent(&f.gateway,i);}
  std::array<uint16_t,6> targets{{2200,2200,2200,2200,2200,2200}};
  auto state=zone_targets(targets);state.bytes[53]=0x02;state.bytes[54]=0x08; // measured 20.5 C
  const auto departure=fat(2026,12,26,10,0,0),ret=fat(2026,12,29,10,0,0);
  for(unsigned i=0;i<4;i++){state.bytes[5+i]=departure>>(8*i);state.bytes[9+i]=ret>>(8*i);}seal(state.bytes.data(),state.size);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();assert(fake_deferred);
  f.gateway.request_mode(false,5); // queued global cooling precedes targets
  for(uint8_t i=0;i<6;i++) f.gateway.request_setpoint(i,i==0?25:23); // 25 exceeds heating max, valid for requested cooling
  f.gateway.request_mode(true,2);f.gateway.request_vacation_clear();
  assert(f.gateway.waiting_count()==9 && air.index()==5 && water.index()==2);
  complete_poll_tx(f,44300);receive(f.gateway,energy_report(),44400);
  assert(f.climate.has_state() && f.climate.target_temperature==25 && f.climate.current_temperature==20.5f);
  assert(f.candidate.has_state() && f.candidate.state==20.5f && air.has_state() && water.has_state()); // Held real telemetry, separate from optimistic targets.
  for(const auto &climate:extra)assert(climate.has_state() && climate.target_temperature==23);
  assert(f.gateway.session().active_page==0x26 && in_count()==1 && !fake_deferred);
  time_at(46100);f.gateway.loop();complete_poll_tx(f,64300);receive(f.gateway,state,64400);
  assert(f.gateway.session().command().kind==CommandKind::AIR && f.gateway.session().command().value==5);
  state.bytes[81]=5;seal(state.bytes.data(),state.size);finish_target(f,state,65000);
  for(uint8_t i=0;i<6;i++) {
   assert(f.gateway.session().command().kind==CommandKind::SETPOINT && f.gateway.session().command().zone==i);
   targets[i]=i==0?2500:2300;
   state.bytes[13+2*i]=targets[i]&255;state.bytes[14+2*i]=targets[i]>>8;seal(state.bytes.data(),state.size);
   finish_target(f,state,66000+i*1000);
  }
  assert(f.gateway.session().command().kind==CommandKind::ECS);
  state.bytes[82]=2;seal(state.bytes.data(),state.size);finish_target(f,state,72000);
  assert(f.gateway.session().command().kind==CommandKind::VACATION_CLEAR);
  for(unsigned i=5;i<13;i++)state.bytes[i]=0;seal(state.bytes.data(),state.size);finish_target(f,state,73000);
  assert(!f.gateway.waiting_count() && !f.gateway.session().pending() && in_count()==11);
  assert(air.index()==5 && water.index()==2);
 }
 // Three-zone reference installation: ~23 s energy followed by controls whose
 // USB delivery can each take a normal 20 s host polling interval. The third
 // intention must still be admitted, without renewing any reception deadline.
 clean(); {
  Fixture f;std::array<uint16_t,6> targets{{2200,2200,2200,0,0,0}};
  f.gateway.enable_zone(1);f.gateway.enable_zone(2);auto state=zone_targets(targets);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();
  for(uint8_t i=0;i<3;i++)f.gateway.request_setpoint(i,23);
  complete_poll_tx(f,44300);receive(f.gateway,energy_report(),44400);
  time_at(46100);f.gateway.loop();complete_poll_tx(f,64300);receive(f.gateway,state,64400);
  for(uint8_t i=0;i<3;i++) {
   assert(f.gateway.session().command().zone==i && fake_deferred);
   targets[i]=2300;state=zone_targets(targets);finish_target(f,state,84400+i*20000);
  }
  assert(!f.gateway.waiting_count() && in_count()==5);
 }
 // Waiting intentions still expire on source age, USB failure or unexpected
 // navigation. Held native states and an eventual 21 never authorize old work.
 for(unsigned failure=0;failure<3;failure++) {
  clean();Fixture f;stable(f.gateway);f.gateway.set_energy_poll_interval(3600000);
  time_at(41100);f.gateway.loop();complete_poll_tx(f,44000);receive(f.gateway,energy_report(),44500);
  assert(f.climate.has_state());f.gateway.request_setpoint(0,23);
  if(failure==0) {
   time_at(46100);f.gateway.loop();complete_poll_tx(f,47000);
   receive(f.gateway,energy_report(),65000);receive(f.gateway,energy_report(),85000);
   time_at(100101);f.gateway.loop();
  } else if(failure==1) {fake_suspended=true;time_at(45000);f.gateway.loop();}
  else receive(f.gateway,report24(2200),45000);
  assert(!f.gateway.waiting_count() && f.climate.target_temperature==22); // one real rollback publication
  time_at(uint32_t(fake_time/1000)+1000);f.gateway.loop();assert(f.climate.has_state());
  if(failure==2) {
   receive(f.gateway,frame(),46000);assert(!fake_deferred); // no old intention resumes
   f.gateway.request_setpoint(0,23);assert(fake_deferred); // new explicit intent is allowed once trusted normal data returns
  }
 }
 // Physical changes during energy cancel only requests depending on that field.
 for(unsigned field=0;field<3;field++) {
  clean();TestModeSelect water;Fixture f;water.set_parent(&f.gateway,true);f.gateway.set_model_aqua(true);f.gateway.set_ecs_mode(&water);
  auto state=frame();state.bytes[5]=1;state.bytes[9]=2;seal(state.bytes.data(),state.size);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();
  f.gateway.request_setpoint(0,23);f.gateway.request_mode(true,2);f.gateway.request_vacation_clear();
  if(field==0)state.bytes[81]=5;
  if(field==1)state.bytes[82]=0;
  if(field==2)state.bytes[5]=3;
  seal(state.bytes.data(),state.size);receive(f.gateway,state,42000);
  assert(f.gateway.waiting(0)==(field!=0));assert(f.gateway.waiting(7)==(field!=1));assert(f.gateway.waiting(8)==(field!=2));
 }
 // A value matching an old completed command is still an external change for a
 // new intention. Only a predecessor active during this wait may be attributed.
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_mode(false,5);
  auto state=frame();state.bytes[81]=5;seal(state.bytes.data(),state.size);finish_target(f,state,40200);
  state.bytes[81]=6;seal(state.bytes.data(),state.size);receive(f.gateway,state,41000);
  state.bytes[81]=5;seal(state.bytes.data(),state.size);enqueue_fragment(state,0,64);enqueue_fragment(state,64,26);
  f.gateway.request_setpoint(0,23);assert(f.gateway.waiting(0));
  time_at(42000);f.gateway.loop();assert(!f.gateway.waiting_count() && !fake_deferred && in_count()==1);
 }
 // Zone Off/restore are semantic intentions; restoration resolves remembered
 // temperature at actual dispatch and still requires a compatible global mode.
 clean(); {
  Fixture f;stable(f.gateway);f.gateway.request_zone_mode(0,esphome::climate::CLIMATE_MODE_OFF);
  f.gateway.request_zone_mode(0,esphome::climate::CLIMATE_MODE_HEAT);assert(f.gateway.waiting(0));
  finish_target(f,frame(0x21,0),40200);assert(f.gateway.session().command().value==2200 && fake_deferred);
  finish_target(f,frame(),40300);assert(in_count()==2 && f.climate.mode==esphome::climate::CLIMATE_MODE_HEAT);
 }
}
static void test_energy_vacation_programming() {
 struct Date : VacationDateTime {using VacationDateTime::control;};
 for(bool future:{false,true}) {
  clean();Date departure,ret;esphome::time::RealTimeClock source;Fixture f;
  departure.set_parent(&f.gateway);ret.set_parent(&f.gateway);
  f.gateway.set_time_source(&source);f.gateway.set_vacation_departure_draft(&departure);f.gateway.set_vacation_return_draft(&ret);
  auto state=frame();const auto clock=fat(2026,12,2,12,0,0);
  for(unsigned i=0;i<4;i++)state.bytes[77+i]=clock>>(8*i);seal(state.bytes.data(),state.size);
  receive(f.gateway,state,100);receive(f.gateway,state,20100);receive(f.gateway,state,40100);
  f.gateway.set_energy_poll_interval(3600000);time_at(41100);f.gateway.loop();complete_poll_tx(f,44000);
  receive(f.gateway,energy_report(),44500);
  departure.control({2026,12,26,10,0,0});ret.control({2026,12,29,10,0,0});
  f.gateway.request_vacation_program();assert(f.gateway.waiting(8) && !fake_deferred);
  time_at(46100);f.gateway.loop();complete_poll_tx(f,47000);
  if(!future) {const auto later=fat(2026,12,27,12,0,0);for(unsigned i=0;i<4;i++)state.bytes[77+i]=later>>(8*i);seal(state.bytes.data(),state.size);}
  receive(f.gateway,state,48000);assert(!f.gateway.waiting(8));
  if(future) {
   assert(fake_deferred && f.gateway.session().command().kind==CommandKind::VACATION_SET);
   auto confirmed=state;const auto d=fat(2026,12,26,10,0,0),r=fat(2026,12,29,10,0,0);
   for(unsigned i=0;i<4;i++){confirmed.bytes[5+i]=d>>(8*i);confirmed.bytes[9+i]=r>>(8*i);}seal(confirmed.bytes.data(),confirmed.size);
   finish_target(f,confirmed,49000);assert(in_count()==3 && f.gateway.session().status==CommandStatus::CONFIRMED);
  } else assert(!fake_deferred && in_count()==2 && f.last_message.state.find("future departure")!=std::string::npos);
 }
}
static void test_queue_hardware_replay() {
 using namespace queue_hardware;
 for(const auto &capture:frames)
  if(capture.data[0]!=0xFD)assert(valid_frame(capture.data,capture.size)==capture.valid); // RX signatures only
 for(const auto &sequence:sequences) {
  clean();Fixture f;f.gateway.enable_zone(1);f.gateway.enable_zone(2);
  const bool fractional = std::any_of(sequence.steps, sequence.steps + sequence.size,
    [](const Step &step){return step.op==Op::TARGET && step.value%100!=0;});
  if(fractional) {
   stable(f.gateway);
   for(size_t i=0;i<sequence.size;i++) if(sequence.steps[i].op==Op::TARGET && sequence.steps[i].value%100) {
    f.gateway.request_setpoint(sequence.steps[i].argument,sequence.steps[i].value/100.0f);
    assert(!fake_deferred && !f.gateway.waiting_count() && in_count()==0);
   }
   continue; // Do not alter captured TX bytes or claim a historical replay.
  }
  const auto stops=fake_uninstalls;
  const auto &initial=frames[sequence.steps[0].argument];Frame first{};first.size=initial.size;
  std::copy(initial.data,initial.data+initial.size,first.bytes.begin());
  // Only the two stabilization reports are simulated. All replay steps, frame
  // bytes, requests and relative log times below come from the selected capture.
  receive(f.gateway,first,100);receive(f.gateway,first,20100);
  if(sequence.energy)f.gateway.set_energy_poll_interval(3600000);
  size_t sent=0;uint32_t interruptions=0;Report21 final{};
  for(size_t i=0;i<sequence.size;i++) {
   const auto &step=sequence.steps[i];const uint32_t now=40100+step.at;time_at(now);
   if(step.op==Op::TARGET)f.gateway.request_setpoint(step.argument,step.value/100.0f);
   else if(step.op==Op::AIR)f.gateway.request_mode(false,uint8_t(step.argument));
   else if(step.op==Op::TX) {
    f.gateway.loop();assert(fake_deferred);deferred();
    const auto &expected=frames[step.argument];const auto &actual=fake_transfers.back();
    assert(actual.ep==0x81 && actual.size==expected.size);
    assert(std::equal(expected.data,expected.data+expected.size,actual.buffer));sent++;
   } else if(step.op==Op::DONE) {
    driver->xfer_cb(0,0x81,0,step.argument);f.gateway.loop();
   } else {
    const auto &capture=frames[step.argument];Frame packet{};packet.size=capture.size;
    std::copy(capture.data,capture.data+capture.size,packet.bytes.begin());
    receive(f.gateway,packet,now);
    if(step.op==Op::PREFIX)interruptions++;
    if(capture.valid && packet.opcode()==0x21)assert(decode21(packet,final));
    if(sequence.energy && packet.opcode()==0x26 && capture.complete) {
     assert(f.climate.has_state()); // controls stay usable without a current 21
     assert(f.gateway.session().active_page==0x26 && !f.gateway.session().pending());
    }
   }
  }
  assert(!fake_deferred && !f.gateway.waiting_count() && !f.gateway.session().pending());
  assert(f.gateway.session().report.setpoints==final.setpoints && f.gateway.session().report.air==final.air);
  assert(in_count()==sent && f.gateway.session().status==CommandStatus::CONFIRMED);
  assert(usb::running() && fake_uninstalls==stops);
  if(interruptions)assert(sequence.energy && interruptions==2 && f.gateway.interruptions()==2);
 }
 std::cout<<"PASS captured whole-degree replay: energy/host pacing and physical override; fractional historical requests rejected"<<std::endl;
}
// Synthetic reports use the captured lengths; timing/interruptions model the
// manual 30 November navigation. This is automatic software validation only.
static Frame recovery_frame(uint8_t page) {
 Frame r=frame(page);r.size=page==0x20?41:page==0x27?151:page==0x28?127:175;
 r.bytes[2]=uint8_t(r.size);r.bytes[r.size-2]=0xFE;seal(r.bytes.data(),r.size);return r;
}
static void test_recovery_diagnostic() {
 clean();{
  Fixture f(true,false);
  assert(f.recovery.has_state() && f.recovery.state.find("No automatic ACK") == 0);
  receive(f.gateway,recovery_frame(0x26),100);
  assert(f.recovery.state.find("ACK 0x26: USB pending; next report: none;")==0);
  complete_poll_tx(f,200);
  assert(f.recovery.state.find("ACK 0x26: USB confirmed; next report: none;")==0);
  const auto message=f.last_message.state;
  receive(f.gateway,recovery_frame(0x26),300);
  assert(f.recovery.state.find("ACK 0x26: USB confirmed; next report: 0x26;")==0);
  assert(f.recovery.state.find("attempts: 1/10")!=std::string::npos && f.last_message.state==message);
  const auto publications=f.recovery.publications;
  time_at(500);f.gateway.loop();time_at(1500);f.gateway.loop();
  assert(f.recovery.publications==publications); // No per-loop publication or ticking age.
  receive(f.gateway,recovery_frame(0x26),30100);complete_poll_tx(f,30200);
  driver->reset(0);open_interfaces();time_at(30300);f.gateway.loop();
  assert(f.recovery.state.find("USB confirmed; next report: interrupted;")!=std::string::npos);
  assert(f.recovery.state.size()<255);
 }
 clean();{
  Fixture f(false,false);receive(f.gateway,recovery_frame(0x26),100);
  assert(f.recovery.state=="No automatic ACK; wait: recovery_disabled");
  assert(!fake_deferred);
 }
 clean();{
  Fixture f(true,false);receive(f.gateway,recovery_frame(0x26),100);complete_poll_tx(f,200);
  receive(f.gateway,frame(),300);receive(f.gateway,frame(),20300);receive(f.gateway,frame(),40300);
  assert(f.recovery.state.find("USB confirmed; next report: 0x21; wait: normal operation;")!=std::string::npos);
 }
}
static void test_automatic_recovery_lifecycle() {
 for(uint8_t first:{0x20,0x25,0x26,0x27,0x28}) {
  clean();Fixture f(true,false);bool started=false;uint32_t at=100;
  for(uint8_t page:{0x20,0x25,0x26,0x27,0x28}) {
   if(page==first)started=true;
   if(!started)continue;
   receive(f.gateway,recovery_frame(page),at);assert(fake_deferred);
   assert(f.gateway.session().command().value==page);
   complete_poll_tx(f,at+100);
   assert(fake_transfers.back().size==8 && fake_transfers.back().buffer[4]==page+0x20);
   at+=20000;
  }
  receive(f.gateway,frame(),at);receive(f.gateway,frame(),at+20000);receive(f.gateway,frame(),at+40000);
  assert(f.gateway.session().write_ready(at+40000) && !fake_deferred && !f.gateway.journal());
  assert(f.last_message.state=="Connection restored. Ready to try again.");
  assert(!fake_nvs_durable.count("budget"));
 }
 // Repeated page, cancelled preparation, invalid RX, and PAC restart to 20.
 clean();{
  Fixture f(true,false);receive(f.gateway,recovery_frame(0x26),100);complete_poll_tx(f,200);
  receive(f.gateway,recovery_frame(0x26),20100);assert(!fake_deferred);
  receive(f.gateway,recovery_frame(0x26),30100);assert(fake_deferred);complete_poll_tx(f,30200);
  auto bad=recovery_frame(0x26);bad.bytes[10]^=1;receive(f.gateway,bad,31000);assert(!fake_deferred);
  receive(f.gateway,recovery_frame(0x20),40100);assert(fake_deferred);complete_poll_tx(f,40200);
  receive(f.gateway,recovery_frame(0x25),60100);assert(fake_deferred);
 }
 for(bool expire:{false,true}) {
  clean();Fixture f(true,false);
  std::function<void()> inject;
  inject=[&](){
   if(fake_logs.back().find("Recovery ACK 0x20 prepared")==0) {
    if(expire)time_at(2000);else enqueue_fragment(recovery_frame(0x20),0,41);
   } else fake_log_hook=inject;
  };
  fake_log_hook=inject;
  receive(f.gateway,recovery_frame(0x20),100);
  assert(!fake_deferred && f.gateway.session().recovery_attempts==0 && !f.gateway.session().pending());
  assert(f.recovery.state.find("ACK 0x20: cancelled before submission")!=std::string::npos);
  receive(f.gateway,recovery_frame(0x20),3000);assert(fake_deferred && f.gateway.session().recovery_attempts==1);
 }
 // Accepted but failed/uncertain transmission stops the old transport. No replay
 // on restart; only a newly received page authorizes another ACK.
 for(unsigned failure=0;failure<3;failure++) {
  clean();Fixture f(true,false);receive(f.gateway,recovery_frame(0x26),100);deferred();
  uint32_t failed_at=200;
  if(failure==0)driver->xfer_cb(0,0x81,1,0);
  else if(failure==1){fake_suspended=true;}
  else failed_at=90100;
  time_at(failed_at);f.gateway.loop();assert(!usb::running());
  assert(f.recovery.state.find("ACK 0x26: USB delivery uncertain")!=std::string::npos);
  const auto sent=in_count();fake_suspended=false;
  time_at(failed_at+30000);f.gateway.loop();open_interfaces();
  assert(usb::running() && !fake_deferred && in_count()==sent);
  receive(f.gateway,recovery_frame(0x26),failed_at+31000);assert(fake_deferred);
 }
 // Exhaustion automatically rearms without 21, without changing user feedback
 // into a stream of ACK numbers or retry counters.
 clean();{
  Fixture f(true,false);
  for(unsigned i=0;i<10;i++) {receive(f.gateway,recovery_frame(0x20),100+i*80000);assert(fake_deferred);complete_poll_tx(f,200+i*80000);}
  receive(f.gateway,recovery_frame(0x20),800100);assert(!fake_deferred && f.status.state=="recovery_rate_limited");
  assert(f.last_message.state=="Connection recovery paused. It will retry automatically later.");
  time_at(3600100);f.gateway.loop();assert(!fake_deferred); // no fresh evidence
  receive(f.gateway,recovery_frame(0x20),3600200);assert(fake_deferred && f.gateway.session().recovery_attempts==1);
  assert(f.last_message.state=="Connection recovering. Waiting for normal operation.");
 }
 // A refused user setting remains readable through routine automatic retries.
 clean();{
  Fixture f(true,false);receive(f.gateway,recovery_frame(0x20),100);complete_poll_tx(f,200);
  f.gateway.request_setpoint(0,23);const auto feedback=f.last_message.state;
  assert(feedback.find("Not sent.")!=std::string::npos);
  receive(f.gateway,recovery_frame(0x20),80100);assert(fake_deferred && f.last_message.state==feedback);
 }
 // An interrupted 64-byte prefix followed by a valid destination is expected
 // navigation evidence, not a fault or a reason to block the recovery sequence.
 clean();{
  Fixture f(true,false);receive(f.gateway,recovery_frame(0x25),100);complete_poll_tx(f,200);
  time_at(20100);enqueue_fragment(recovery_frame(0x25),0,64);
  receive(f.gateway,recovery_frame(0x26),20100);
  assert(f.gateway.interruptions()==1 && fake_deferred && usb::running());
  assert(f.gateway.session().command().value==0x26);
 }
 // Manual ownership is indefinite, even across timer windows and other pages.
 clean();{
  Fixture f(true,true);stable(f.gateway);assert(f.gateway.request_ack(0x25));complete_poll_tx(f,40200);
  for(uint32_t at=40300;at<3800000;at+=20000) {
   receive(f.gateway,recovery_frame(0x26),at);assert(!fake_deferred && f.gateway.session().recovery_attempts==0);
  }
  assert(f.status.state=="manual_control" && f.recovery.state=="No automatic ACK; wait: manual_control");assert(f.gateway.request_ack(0x26));complete_poll_tx(f,3800400);
  receive(f.gateway,recovery_frame(0x27),3800500);assert(!fake_deferred);
  // Existing release rule: three fresh normal reports hand control back.
  receive(f.gateway,frame(),3820500);receive(f.gateway,frame(),3840500);receive(f.gateway,frame(),3860500);
  receive(f.gateway,recovery_frame(0x20),3880500);assert(fake_deferred);
 }
 // Controlled acquisitions own their ACK sequence. After suspension, recovery
 // may proceed but must not restart polling or create a K1 transaction.
 clean();{
  Fixture f(true,false);stable(f.gateway);f.gateway.set_energy_poll_interval(3600000);
  time_at(40101);f.gateway.loop();assert(fake_deferred && f.gateway.acquisition());complete_poll_tx(f,40200);
  receive(f.gateway,recovery_frame(0x26),40300);assert(!fake_deferred && f.gateway.session().recovery_attempts==0);
  time_at(45200);f.gateway.loop();assert(fake_deferred && f.gateway.session().recovery_attempts==0);complete_poll_tx(f,45300);
  receive(f.gateway,recovery_frame(0x27),45400);assert(f.gateway.suspended() && fake_deferred);
  assert(!f.gateway.acquisition() && !f.gateway.journal() && f.gateway.session().command().kind==CommandKind::RECOVERY);
  complete_poll_tx(f,45500);receive(f.gateway,frame(),60000);receive(f.gateway,frame(),80000);receive(f.gateway,frame(),100000);
  receive(f.gateway,frame(),120000);assert(!fake_deferred && !f.gateway.acquisition());
 }
 for(bool corrupt:{false,true}) {
  clean();fake_nvs_durable["budget"]=corrupt?std::vector<uint8_t>{255,255,255}:std::vector<uint8_t>{1,0,0,0,1,0,10,3};
  fake_nvs_durable["api-key"]={1,2,3};const auto old=fake_nvs_durable;
  Fixture f(true,false);fake_nvs_commit_ok=false;receive(f.gateway,recovery_frame(0x20),100);
  assert(fake_deferred && fake_nvs_durable==old);
 }
 // Old valid/corrupt recovery budgets do not disable TX or hide a K1 journal.
 for(bool corrupt:{false,true}) {
  clean();fake_nvs_durable["budget"]=corrupt?std::vector<uint8_t>{255,255,255}:std::vector<uint8_t>{1,0,0,0,1,0,10,3};
  fake_nvs_durable["return"]={1,0,0,0,0x98,0x08,0x34,0x08,2,1,0,0};
  const auto old=fake_nvs_durable;Fixture f(true,false);
  assert(f.gateway.journal()==2);receive(f.gateway,recovery_frame(0x20),100);
  assert(!fake_deferred && f.gateway.session().recovery_attempts==0 && fake_nvs_durable==old);
 }
 clean();{
  fake_nvs_durable["return"]={255,255,255};Fixture f(true,false);receive(f.gateway,recovery_frame(0x20),100);
  assert(!fake_deferred && f.status.state=="persistence_error_tx_disabled");
 }
 std::cout<<"PASS automatic recovery: entry points, pacing/rearm, pre-submit cancellation, USB faults, manual ownership, acquisition exclusion and legacy NVS"<<std::endl;
}
int main(){
 uint8_t n;driver=usbd_app_driver_get_cb(&n);
 test_recovery_diagnostic();test_automatic_recovery_lifecycle();
 test_queue_hardware_replay();
 test_explicit_zone_reactivation();
 test_energy_all_p21_retention();test_energy_control_retention_and_settings();test_energy_vacation_programming();
 std::cout<<"PASS energy controls: nine settings, retained display, conflicts, Off/restore and vacation dates"<<std::endl;
 test_waiting_display_precedence();
 test_waiting_targets();std::cout<<"PASS waiting targets: rapid changes, six zones, pending RX"<<std::endl;
 test_waiting_target_expiry_and_conflicts();std::cout<<"PASS waiting targets: expiry, rollover, external conflicts and limits"<<std::endl;
 test_waiting_targets_energy_and_failures();std::cout<<"PASS waiting targets: energy, USB loss and uncertain results"<<std::endl;
 test_waiting_targets_admission();std::cout<<"PASS waiting targets: admission, modes and final submission guards"<<std::endl;
 test_vacation_atomic_transaction();
 test_recovery_switch_runtime();
 test_logging_modes();
 for(bool aqua:{false,true}) {fixture_aqua=aqua;
 test_acquisition_admission_messages();
 test_manual_acquisition_retries();
 test_acquisition_stabilization_priority();
 test_legacy_return_journal();test_return_stability_window();test_monitoring_unlimited();test_monitoring_interruptions_and_energy();
 test_passive_k1_restoration_watch();
 test_requested_monitoring();test_one_shot_secondary_safety();}
 fixture_aqua=false;
 test_raw_report_sensors(); test_installation_id();test_data_policy_and_limits();test_startup_and_feedback();test_individual_off();test_individual_mode_compatibility();test_spontaneous_navigation_and_expiry();test_indoor_fan_speed();test_compressor_frequencies();test_shared_probe_sensors();test_aquaair_valves_and_pressure();test_unknown_83();test_unknown_86();test_unknown_words();test_heating_setback();test_new_diagnostic_sensors();test_developer_write_serialization();test_schedule_entities();test_optimistic_controls();test_optimistic_rollback();
 test_fast_write_partial_timeout();
 test_fast_successive_writes_and_status();
 test_diagnostic_classification_and_age_cadence();

 test_secondary_and_periodic_energy();
 test_write_limits_and_secondary_availability();
 test_ack_event_order_and_cancellation();
 test_framing_after_confirmed_usb_delivery();
 test_captured_write_readbacks();
 test_manual_pong();
 test_direct23_and_ack();

 test_rx_clock_races();test_zone_temperature_steps();test_fractional_target_rejection();test_no_fan_modes();test_report21_entities();test_native_functional_retention();test_ecs_level();test_rejections();
 clean();{
  Fixture f;assert(std::isnan(f.climate.target_temperature) && !f.climate.has_state());stable(f.gateway);
  assert(f.climate.target_temperature==22 && f.available.state && f.status.state=="ready");
  assert(!f.candidate.has_state() && std::isnan(f.climate.current_temperature));
  time_at(102000);f.gateway.loop();assert(f.climate.target_temperature==22 && f.climate.has_state() && !f.available.state);
 }
 clean();{
  Fixture f;auto reading=frame();reading.bytes[53]=0x33;reading.bytes[54]=0x06;seal(reading.bytes.data(),reading.size);
  receive(f.gateway,reading,100);assert(f.candidate.has_state() && std::abs(f.candidate.state-15.87f)<0.01f);
  assert(std::abs(f.climate.current_temperature-15.87f)<0.01f);
  esphome::sensor::Sensor external;external.publish_state(21.5f);f.gateway.set_zone_temperature_sensor(0,&external);
  time_at(1200);f.gateway.loop();assert(f.climate.current_temperature==21.5f);
  assert(std::abs(f.candidate.state-15.87f)<0.01f);
  f.gateway.set_zone_temperature_sensor(0,nullptr);auto missing=frame();receive(f.gateway,missing,2200);
  assert(f.candidate.has_state() && std::abs(f.candidate.state-15.87f)<0.01f && f.climate.current_temperature==21.5f);
 }

 clean();{
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);assert(fake_deferred && in_count()==0);

  deferred();assert(fake_transfers.back().size==88 && fake_transfers.back().buffer[13]==0x60);
  assert(f.climate.target_temperature==24);driver->xfer_cb(0,0x81,0,88);time_at(41200);f.gateway.loop();
  assert(f.last_command.state=="awaiting_readback");receive(f.gateway,frame(0x21,2400),60100);
  assert(f.climate.target_temperature==24 && f.last_command.state=="confirmed_by_readback");
  f.gateway.request_setpoint(0,23);deferred();const auto before=in_count();const auto stopped=fake_uninstalls;
  fake_suspended=true;time_at(60200);f.gateway.loop();assert(fake_uninstalls==stopped+1 && !usb::running());
  assert(f.climate.target_temperature==24);fake_suspended=false;time_at(91200);f.gateway.loop();open_interfaces();
  assert(in_count()==before && fake_deferred==nullptr && f.last_command.state=="delivery_unknown_no_retry");
 }
 clean();{
  Fixture f(true);receive(f.gateway,frame(0x20),100);
  assert(fake_deferred && !fake_nvs_durable.count("budget"));
  deferred();assert(fake_transfers.back().size==8 && fake_transfers.back().buffer[4]==0x40);
  driver->xfer_cb(0,0x81,0,8);time_at(200);f.gateway.loop();receive(f.gateway,frame(0x20),1000);
  assert(!fake_deferred && in_count()==1);
 }
 // A new gateway recovers from newly observed pages without a persistent reservation.
 fake_transfers.clear();time_at(0);{
  Fixture f(true);receive(f.gateway,frame(0x25),100);assert(fake_deferred && in_count()==0);
 }
 clean();{
  Fixture f(true);fake_nvs_commit_ok=false;receive(f.gateway,frame(0x20),100);
  assert(fake_deferred && in_count()==0 && f.gateway.session().recovery_attempts==1);
 }
 clean();{
  Fixture f;stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
  auto corrupt=frame();corrupt.bytes[30]^=1;receive(f.gateway,corrupt,40200);
  assert(!usb::running() && f.climate.target_temperature==22);
 }
 clean();{
  fake_nvs_durable["budget"]={0xFF,0xFF,0xFF};Fixture f(true);stable(f.gateway);
  assert(f.status.state=="ready");f.gateway.request_setpoint(0,24);assert(fake_deferred);
 }
 clean();{
  Fixture f;uint32_t base=100;const auto installs=fake_installs;
  for(unsigned i=0;i<4;i++){
   receive(f.gateway,frame(),base);receive(f.gateway,frame(),base+20000);receive(f.gateway,frame(),base+40000);
   f.gateway.request_setpoint(0,24);deferred();const auto before=in_count();
   time_at(base+130000);f.gateway.loop();assert(!usb::running());
   time_at(base+160000);f.gateway.loop();assert(in_count()==before && !fake_deferred);
   if(i<3){assert(usb::running());open_interfaces();}else{assert(!usb::running() && f.status.state=="usb_restart_budget_exhausted");}
   base+=160100;
  }
  assert(fake_installs==installs+3);
  // Exhausted budget and automatic restart waiting.
  time_at(3599999);f.gateway.loop();assert(!usb::running() && fake_installs==installs+3);
  time_at(3600000);f.gateway.loop();assert(usb::running() && fake_installs==installs+4);
  assert(!fake_nvs_durable.count("budget"));
  assert(!fake_deferred); // restart does not replay a setting
 }
 clean();
 std::cout<<"PASS: actual component, busy/restart refusal, passive boot, readback, suspend abort, RAM recovery, legacy budget isolation, return-journal NVS, timeouts/budgets\n";
}
