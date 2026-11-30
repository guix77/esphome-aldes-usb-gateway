// SPDX-License-Identifier: Apache-2.0
// Actual ESPHome adapter, state machine and USB driver with fake platform I/O.
#include "aldes_usb.h"
#define USE_ALDES_USB_WEB_UPDATE
#include "guarded_update.h"
#include "fixtures/write_readbacks.h"
#include "fixtures/secondary_captures.h"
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
 fake_nvs_commit_hook=nullptr;fake_nvs_open_ok=fake_nvs_commit_ok=true;fake_disconnect_ok=fake_connect_ok=true;time_at(0);
}
struct TestZoneClimate : ZoneClimate { using ZoneClimate::control; using ZoneClimate::traits; };
struct Fixture {
 struct Gateway : AldesUSB {const Session &session() const {return session_;}
  uint8_t acquisition() const {return acquisition_phase_;}
  uint8_t journal() const {return return_journal_.phase;}
  bool suspended() const {return acquisition_suspended_;}
  void pending_return_for_test(bool pending) {return_journal_.phase=pending?1:0;}
  bool reload_limits() {return load_limits_();}} gateway;
 ObservedSensor candidate;TestZoneClimate climate;
 esphome::text_sensor::TextSensor status,last_command,last_message;esphome::binary_sensor::BinarySensor available;
 Fixture(bool writes=false,bool recovery=false,bool developer=true,bool raw=false){
  gateway.enable_zone(0);gateway.set_zone_climate(0,&climate);climate.set_parent(&gateway,0);
  climate.set_fake_id(101);
  gateway.set_zone_report_temperature(0,&candidate);
  gateway.set_diagnostic_text(0,&status);gateway.set_diagnostic_text(2,&last_command);gateway.set_diagnostic_binary(1,&available);
  gateway.set_last_message(&last_message);
  gateway.set_developer_mode(developer);gateway.set_raw_logging(raw);gateway.set_allow_writes(writes);gateway.set_automatic_recovery(recovery);
  gateway.setup();assert(!gateway.failed);open_interfaces();
 }
 ~Fixture(){for(unsigned i=0;i<27;i++)gateway.set_secondary_sensor(i,nullptr);gateway.on_shutdown();}
};
static void test_startup_and_feedback() {
 clean(); {
  Fixture f(true);driver->reset(0);open_interfaces();receive(f.gateway,frame(),100);
  assert(f.gateway.session().write_ready(100));
  tinyusb_event_t attached{};attached.id=TINYUSB_EVENT_ATTACHED;fake_config.event_cb(&attached,nullptr);
  driver->reset(0);open_interfaces();receive(f.gateway,frame(),200);assert(!f.gateway.session().write_ready(200));
  receive(f.gateway,frame(),300);assert(!f.gateway.session().write_ready(300));
  receive(f.gateway,frame(),400);assert(f.gateway.session().write_ready(400));
 }
 clean(); {
  Fixture f(true);assert(f.last_message.state=="Starting. Waiting for connection.");
  receive(f.gateway,frame(),100);assert(f.gateway.session().write_ready(100));
  assert(f.last_message.state=="Connected. Ready.");
  f.gateway.request_setpoint(0,50);assert(f.last_message.state=="Thermostat K1: Not sent. Choose a valid temperature.");
  receive(f.gateway,frame(),200);assert(f.last_message.state=="Thermostat K1: Not sent. Choose a valid temperature.");
  f.gateway.request_setpoint(0,24);assert(f.last_message.state=="Thermostat K1: Request accepted. Waiting for delivery.");
  f.gateway.request_setpoint(0,23);assert(f.last_message.state=="Thermostat K1: Not sent. Another operation is in progress; try again.");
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
  Fixture f(true);receive(f.gateway,frame(),100);f.gateway.request_setpoint(0,24);deferred();
  time_at(200);driver->xfer_cb(0,0x81,0,88);f.gateway.loop();time_at(60200);f.gateway.loop();
  assert(f.last_message.state=="Thermostat K1: Sent but not confirmed. Check settings before retrying.");
 }
 clean(); {
  Fixture f(true);receive(f.gateway,frame(),100);f.gateway.request_setpoint(0,24);deferred();
  time_at(200);driver->xfer_cb(0,0x81,1,0);f.gateway.loop();
  assert(f.last_message.state=="Thermostat K1: Delivery uncertain. Check settings before retrying.");
 }
}
struct TestModeSelect : ModeSelect {
 using ModeSelect::control;
 size_t index() const {assert(has_state());return active_index_;}
};
static void test_individual_off() {
 esphome::fake_preferences.clear();clean(); {
  Fixture f(true,false);stable(f.gateway);assert(f.climate.remembered()==2200);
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
  esphome::climate::ClimateCall target;target.target=23;f.climate.control(target);assert(!fake_deferred);
  call.mode=esphome::climate::CLIMATE_MODE_COOL;f.climate.control(call);assert(!fake_deferred);
  call.mode=esphome::climate::CLIMATE_MODE_HEAT;call.target=23;f.climate.control(call);assert(!fake_deferred);
  call.target.reset();f.climate.control(call);assert(fake_deferred && f.climate.mode==esphome::climate::CLIMATE_MODE_HEAT);
  deferred();driver->xfer_cb(0,0x81,0,88);time_at(40500);f.gateway.loop();
  receive(f.gateway,frame(0x21,2200),40600);assert(f.gateway.session().status==CommandStatus::CONFIRMED);
  receive(f.gateway,frame(0x21,2350),41000);assert(f.climate.remembered()==2350);
  receive(f.gateway,frame(0x21,0),42000);assert(f.climate.mode==esphome::climate::CLIMATE_MODE_OFF && f.climate.target_temperature==23.5f);
  auto global=frame(0x21,0);global.bytes[81]=5;seal(global.bytes.data(),global.size);
  receive(f.gateway,global,42100);assert(f.climate.mode==esphome::climate::CLIMATE_MODE_OFF && !fake_deferred);
  global.bytes[81]=0;seal(global.bytes.data(),global.size);receive(f.gateway,global,42200);
  call.mode=esphome::climate::CLIMATE_MODE_HEAT;f.climate.control(call);assert(!fake_deferred);
  auto invalid=frame(0x21,0xFFFF);receive(f.gateway,invalid,42300);time_at(43400);f.gateway.loop();assert(!f.climate.has_state() && f.climate.remembered()==2350);
 }
 clean(); {
  Fixture f(true,false);assert(f.climate.remembered()==2350);
  receive(f.gateway,frame(0x21,0),100);receive(f.gateway,frame(0x21,0),20100);receive(f.gateway,frame(0x21,0),40100);
  assert(f.climate.mode==esphome::climate::CLIMATE_MODE_OFF && f.climate.target_temperature==23.5f && !fake_deferred);
  esphome::climate::ClimateCall call;call.mode=esphome::climate::CLIMATE_MODE_HEAT;f.climate.control(call);assert(fake_deferred);
 }
 esphome::fake_preferences.clear();clean(); {
  Fixture f(true,false);receive(f.gateway,frame(0x21,0),100);receive(f.gateway,frame(0x21,0),20100);receive(f.gateway,frame(0x21,0),40100);
  esphome::climate::ClimateCall call;call.mode=esphome::climate::CLIMATE_MODE_HEAT;f.climate.control(call);assert(!fake_deferred && std::isnan(f.climate.target_temperature));
 }
 clean(); {
  Fixture f(false);stable(f.gateway);assert(f.climate.traits().supports_mode(esphome::climate::CLIMATE_MODE_OFF));
  esphome::climate::ClimateCall call;call.mode=esphome::climate::CLIMATE_MODE_OFF;f.climate.control(call);assert(!fake_deferred);
 }
 esphome::fake_preferences.clear();clean(); {
  Fixture f(true,false);stable(f.gateway);esphome::climate::ClimateCall call;call.mode=esphome::climate::CLIMATE_MODE_OFF;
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
   Fixture f(true);stable(f.gateway);assert(f.climate.remembered()==2200);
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
   Fixture f(true);ZoneClimate extra;ZoneClimate *climate=zone==0?&f.climate:&extra;
   f.gateway.enable_zone(zone);f.gateway.set_zone_climate(zone,climate);climate->set_parent(&f.gateway,zone);
   auto initial=frame();initial.bytes[13+2*zone]=0x98;initial.bytes[14+2*zone]=0x08;seal(initial.bytes.data(),initial.size);
   receive(f.gateway,initial,100);receive(f.gateway,initial,20100);receive(f.gateway,initial,40100);f.gateway.request_setpoint(zone,24);
   assert(climate->target_temperature==24 && f.gateway.session().status==CommandStatus::USB_PENDING);
   assert(f.gateway.session().report.setpoints[zone]==2200);
   deferred();auto early=frame();early.bytes[13+2*zone]=0x60;early.bytes[14+2*zone]=0x09;
   seal(early.bytes.data(),early.size);receive(f.gateway,early,42000);
   assert(climate->target_temperature==24 && f.gateway.session().status==CommandStatus::USB_PENDING);
   f.gateway.request_setpoint(zone,23);f.gateway.request_setpoint(zone,50);
   assert(climate->target_temperature==24 && !fake_deferred);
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
   Fixture f(true);TestModeSelect air,water;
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
 // actual value for rollback. Ordinary unavailability resumes on the next poll.
 for(unsigned failure=0;failure<8;failure++) {
  clean(); {
   Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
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
   if(failure!=4) {time_at(uint32_t(fake_time/1000)+1000);f.gateway.loop();assert(!f.climate.has_state());}
  }
 }
 for(bool ecs : {false,true}) {
  clean(); {
   Fixture f(true);TestModeSelect select;select.set_parent(&f.gateway,ecs);
   f.gateway.set_model_aqua(true);if(ecs)f.gateway.set_ecs_mode(&select);else f.gateway.set_air_mode(&select);
   stable(f.gateway);f.gateway.request_mode(ecs,ecs?2:5);assert(select.index()==(ecs?2:5));deferred();
   auto real=frame();real.bytes[ecs?82:81]=0;seal(real.bytes.data(),real.size);receive(f.gateway,real,42000);
   fake_suspended=true;time_at(42100);f.gateway.loop();fake_suspended=false;
   assert(select.index()==0 && !f.gateway.session().available(42100));
   if(!ecs)assert(f.climate.mode==esphome::climate::CLIMATE_MODE_OFF);
   time_at(43100);f.gateway.loop();assert(!select.has_state());
  }
 }
 clean(); {
  Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);assert(f.climate.target_temperature==24);
  fake_claim=false;deferred();fake_claim=true;time_at(40200);f.gateway.loop();
  assert(f.climate.target_temperature==22 && f.gateway.session().status==CommandStatus::DELIVERY_UNKNOWN);
 }
 clean(); {
  esphome::sensor::Sensor external;external.publish_state(19);
  Fixture f(true);f.gateway.set_zone_temperature_sensor(0,&external);stable(f.gateway);
  f.gateway.request_setpoint(0,24);deferred();
  external.publish_state(20);time_at(100101);f.gateway.loop(); // observations stale, USB still pending
  assert(f.climate.target_temperature==24 && f.climate.current_temperature==20);
  assert(!f.gateway.session().available(100101) && f.gateway.session().status==CommandStatus::USB_PENDING);
  f.gateway.on_shutdown();assert(f.climate.target_temperature==22);
 }
}
static void mount_event(){
 tinyusb_event_t event{};event.id=TINYUSB_EVENT_ATTACHED;fake_config.event_cb(&event,nullptr);
}
static void test_full_reset(){
 clean();{
  Fixture f;stable(f.gateway);const auto transfers=in_count();const auto installs=fake_installs,uninstalls=fake_uninstalls;
  fake_uninstall_delay_ms=37;
  assert(f.gateway.request_usb_reset());assert(f.status.state=="usb_resetting");
  assert(!f.available.state && std::isnan(f.climate.target_temperature) && !f.climate.has_state());
  assert(fake_installs==installs && fake_uninstalls==uninstalls); // button only queues teardown
  assert(!f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
  time_at(40500);f.gateway.loop();assert(!usb::running() && fake_uninstalls==uninstalls+1);
  assert(fake_uninstall_done_at==40537 && fake_installs==installs);
  time_at(41536);f.gateway.loop();assert(fake_installs==installs);
  time_at(41537);f.gateway.loop();assert(usb::running() && fake_installs==installs+1);
  assert(fake_install_at-fake_uninstall_done_at==1000 && !fake_deferred && in_count()==transfers);
  assert(f.status.state=="usb_not_mounted" && fake_mounted && !usb::mounted()); // reject stale configured state
  assert(fake_config.descriptor.full_speed_config==usb::CONFIG_DESCRIPTOR);
  mount_event();open_interfaces();receive(f.gateway,frame(),41600);
  time_at(42600);f.gateway.loop(); // normal diagnostic publication interval
  assert(f.climate.target_temperature==22 && f.status.state=="waiting_three_reports" && in_count()==transfers);
  fake_uninstall_delay_ms=0;
  // Manual cooldown is measured from acceptance; rejected presses do not extend it.
  assert(!f.gateway.request_usb_reset());time_at(45099);assert(!f.gateway.request_usb_reset());
  time_at(45100);assert(f.gateway.request_usb_reset());f.gateway.loop();
  time_at(46100);f.gateway.loop();mount_event();assert(!f.gateway.request_usb_reset());
  time_at(50100);assert(f.gateway.request_usb_reset());f.gateway.loop();
  time_at(51100);f.gateway.loop();assert(fake_installs==installs+3 && in_count()==transfers);
 }
 // An exhausted automatic budget does not block manual resets while USB is running.
 clean();{
  struct BudgetSeed {uint32_t version;uint16_t used;uint8_t attempts,restarts;} seed{1,0,0,3};
  const auto *p=reinterpret_cast<const uint8_t *>(&seed);fake_nvs_durable["budget"]={p,p+sizeof(seed)};
  Fixture f;auto original=fake_nvs_durable.at("budget");const auto commits=fake_nvs_commits;
  assert(f.gateway.request_usb_reset());f.gateway.loop();time_at(1000);f.gateway.loop();
  assert(fake_nvs_commits==commits && fake_nvs_durable.at("budget")==original);
  time_at(5000);assert(f.gateway.request_usb_reset());
 }
 clean();{
  Fixture f;time_at(UINT32_MAX-400);assert(f.gateway.request_usb_reset());f.gateway.loop();
  const auto installs=fake_installs;
  time_at(598);f.gateway.loop();assert(fake_installs==installs);
  time_at(599);f.gateway.loop();assert(fake_installs==installs+1);
  time_at(4598);assert(!f.gateway.request_usb_reset());
  time_at(4599);assert(f.gateway.request_usb_reset()); // five seconds across wrap
 }
 clean();{
  Fixture f;assert(f.gateway.request_usb_reconnect());assert(!f.gateway.request_usb_reset());
 }
 clean();{
  Fixture f;assert(f.gateway.request_usb_reset());f.gateway.loop();const auto installs=fake_installs;
  f.gateway.on_shutdown();time_at(5000);f.gateway.loop();assert(fake_installs==installs);
 }
 clean();{
  Fixture f;fake_nvs_commit_ok=false;const auto uninstalls=fake_uninstalls,commits=fake_nvs_commits;
  assert(f.gateway.request_usb_reset());f.gateway.loop();
  assert(fake_uninstalls==uninstalls+1 && fake_nvs_commits==commits);
 }
 clean();{
  Fixture f;fake_uninstall_result=-1;assert(f.gateway.request_usb_reset());f.gateway.loop();
  assert(f.gateway.failed && f.status.state=="usb_reset_failed");const auto installs=fake_installs,uninstalls=fake_uninstalls;
  time_at(5000);f.gateway.loop();assert(fake_installs==installs && fake_uninstalls==uninstalls);
  assert(!f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
  fake_uninstall_result=ESP_OK;
 }
 clean();{
  Fixture f;assert(f.gateway.request_usb_reset());f.gateway.loop();fake_install_result=-1;
  time_at(1000);f.gateway.loop();assert(f.gateway.failed && f.status.state=="usb_reset_failed");
  const auto installs=fake_installs;time_at(90000);f.gateway.loop();assert(fake_installs==installs);
  fake_install_result=ESP_OK;
 }
 clean();{
  Fixture f;assert(f.gateway.request_usb_reset());f.gateway.loop();fake_mount_during_install=true;
  time_at(1000);f.gateway.loop();assert(usb::mounted()); // preserve a genuine early mount callback
 }
 clean();{
  Fixture f;uint8_t data[8]{};assert(usb::submit(data,8));
  assert(!f.gateway.request_usb_reset()); // transport owns TX even if Session has no transaction
 }
 clean();{
  fake_nvs_durable["budget"]={0xFF};Fixture f;assert(!f.gateway.request_usb_reset());
 }
 clean();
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
  Fixture f;ObservedTextSensor clock,departure,return_date;ObservedSensor level;ModeSelect ecs;esphome::time::RealTimeClock source;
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
  assert(clock.state=="2026-11-26T12:34:56Z" && level.state==24 && ecs.has_state());
  const auto clock_count=clock.publications,climate_count=f.climate.publications,departure_count=departure.publications;
  receive(f.gateway,report,2200);assert(clock.publications==clock_count && f.climate.publications==climate_count && departure.publications==departure_count);
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);tzset();receive(f.gateway,report,3300);
  assert(clock.state=="2026-11-26T11:34:56Z");
  assert(departure.state=="2026-07-10T10:00:00Z" && return_date.state=="2026-11-26T11:00:00Z");
  stamp=fat(2026,7,1,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);receive(f.gateway,report,4400);assert(clock.state=="2026-07-01T10:00:00Z");
  stamp=fat(2026,3,29,2,30,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);receive(f.gateway,report,5500);assert(!clock.has_state());
  const auto invalid_date=fat(2025,2,29,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[5+i]=invalid_date>>(8*i);
  report.bytes[82]=3;report.bytes[73]=101;for(unsigned i=77;i<81;i++)report.bytes[i]=0;
  seal(report.bytes.data(),report.size);receive(f.gateway,report,6600);
  assert(!clock.has_state() && !ecs.has_state() && !level.has_state() && !departure.has_state() && return_date.has_state() && f.available.state);
  for(unsigned i=5;i<13;i++)report.bytes[i]=0;seal(report.bytes.data(),report.size);
  receive(f.gateway,report,7700);assert(!departure.has_state() && !return_date.has_state());
  time_at(69000);f.gateway.loop();assert(!clock.has_state() && !departure.has_state() && !return_date.has_state() && !f.available.state);
  setenv("TZ","UTC0",1);tzset();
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
 climate.observed(nullptr,NAN);assert(!climate.fan_mode.has_value() && !climate.has_state());
}
static void enqueue_fragment(const Frame &packet,size_t offset,size_t count){
 auto it=std::find_if(fake_transfers.rbegin(),fake_transfers.rend(),[](const FakeTransfer &t){return t.ep==1;});
 assert(it!=fake_transfers.rend());std::memcpy(it->buffer,packet.bytes.data()+offset,count);driver->xfer_cb(0,1,0,count);
}
static void test_rx_clock_races(){
 for(uint32_t at:{uint32_t(1000),UINT32_MAX-1}){
  clean();{
   Fixture f;esphome::sensor::Sensor age;f.gateway.set_diagnostic_sensor(0,&age);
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
  Fixture f(false,true); stable(f.gateway);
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
  Fixture f(false,true); assert(!f.gateway.request_ack(0x4A));
  auto ping=frame(0x4A); ping.size=7; ping.bytes[2]=7; ping.bytes[5]=0xFE; seal(ping.bytes.data(),7);
  receive(f.gateway,ping,100); time_at(60101); assert(!f.gateway.request_ack(0x4A));
  receive(f.gateway,ping,60200); assert(f.gateway.request_ack(0x4A)); assert(!f.gateway.request_ack(0x4A));
  deferred(); const uint8_t expected[]={0xFD,0xFA,0x07,0xFF,0x13,0xFE,0xF2};
  assert(fake_transfers.back().size==7 && std::memcmp(fake_transfers.back().buffer,expected,7)==0);
  driver->xfer_cb(0,0x81,0,7); time_at(60300); f.gateway.loop(); receive(f.gateway,ping,60400);
  assert(!f.gateway.request_ack(0x4A)); time_at(65200); assert(f.gateway.request_ack(0x4A));
 }
 clean(); {
  Fixture f(false,true); auto other=frame(0x4A); receive(f.gateway,other,100); assert(!f.gateway.request_ack(0x4A));
 }
}
static void test_developer_write_serialization() {
 for (bool developer : {false,true}) for (bool writes : {false,true}) {
  clean(); {
   Fixture f(writes);f.gateway.set_developer_mode(developer);stable(f.gateway);
   if (developer) {
    assert(f.gateway.request_ack(0x23));
    f.gateway.request_setpoint(0,24);assert(f.climate.target_temperature==22);
    deferred();driver->xfer_cb(0,0x81,0,8);time_at(40200);f.gateway.loop();
    receive(f.gateway,frame(0x25),40250);
    f.gateway.request_setpoint(0,24);assert(!fake_deferred);
    receive(f.gateway,frame(),40300);
    f.gateway.request_setpoint(0,24);assert(bool(fake_deferred)==writes);
    if(writes) { assert(!f.gateway.request_ack(0x23));deferred();driver->xfer_cb(0,0x81,0,88);time_at(40400);f.gateway.loop();
      assert(!f.gateway.request_ack(0x23));receive(f.gateway,frame(0x21,2400),40500); }
   } else {
    assert(!f.gateway.request_ack(0x23));
    assert(!f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
    f.gateway.request_setpoint(0,24);assert(bool(fake_deferred)==writes);
   }
  }
 }
 clean(); {
  Fixture f(true);stable(f.gateway);f.gateway.set_energy_poll_interval(1000);
  f.gateway.request_setpoint(0,24);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();assert(!fake_deferred);
  time_at(41000);f.gateway.loop();assert(!fake_deferred); // Awaiting readback blocks periodic navigation.
  receive(f.gateway,frame(0x21,2400),42000);
 }
 clean(); {
  Fixture f(true);stable(f.gateway);f.gateway.set_energy_poll_interval(1000);
  time_at(41100);f.gateway.loop();assert(fake_deferred);
  assert(!f.gateway.request_ack(0x23));
  assert(!f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
  f.gateway.request_setpoint(0,24);assert(f.climate.target_temperature==22);
  deferred();driver->xfer_cb(0,0x81,0,8);time_at(41200);f.gateway.loop();
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  time_at(41250);enqueue_fragment(frame(),0,64);f.gateway.loop();
  receive(f.gateway,energy,41300);
  assert(!f.gateway.request_ack(0x23));
  assert(!f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
  time_at(46100);f.gateway.loop();assert(fake_deferred);deferred();driver->xfer_cb(0,0x81,0,8);time_at(46200);f.gateway.loop();
  time_at(46250);enqueue_fragment(energy,0,64);f.gateway.loop();
  receive(f.gateway,frame(),46300);
  assert(f.gateway.session().write_ready(46300) && !f.gateway.session().ready(46300));
  assert(!f.gateway.request_ack(0x23));f.gateway.request_setpoint(0,24);assert(fake_deferred);
 }
}
static void test_spontaneous_navigation_and_expiry() {
 clean(); {
  Fixture f(true);stable(f.gateway);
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
  Fixture f(false,true); ObservedSensor heating,total;f.gateway.set_secondary_sensor(14,&heating);f.gateway.set_secondary_sensor(15,&total);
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
  Fixture f(true); auto limits=report22(); limits.bytes[9]=0x40;limits.bytes[10]=6;limits.bytes[11]=0x60;limits.bytes[12]=9;seal(limits.bytes.data(),limits.size);
  receive(f.gateway,limits,50);stable(f.gateway);f.gateway.request_setpoint(0,25);assert(!fake_deferred);
  f.gateway.request_setpoint(0,24);assert(fake_deferred);deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();assert(f.last_command.state!="confirmed_by_readback");
  receive(f.gateway,frame(0x21,2400),40300);time_at(41300);f.gateway.loop();assert(f.climate.target_temperature==24);
  receive(f.gateway,report22(),41400);time_at(42500);f.gateway.loop();assert(f.available.state);
  f.gateway.request_setpoint(0,23);assert(!fake_deferred);
 }
}
static void test_ack_event_order_and_cancellation() {
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_ack(0x23)); deferred();
  receive(f.gateway,frame(),40200); // A report before TX_DONE cannot complete the transaction.
  assert(!f.gateway.request_ack(0x24));
  driver->xfer_cb(0,0x81,0,8); time_at(40300);f.gateway.loop();
  time_at(45100);assert(!f.gateway.request_ack(0x24));
  receive(f.gateway,frame(),45200);assert(f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(false,true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  time_at(130100);f.gateway.loop();assert(!f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(false,true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  driver->xfer_cb(0,0x81,0,8);time_at(40200);f.gateway.loop();
  time_at(220100);f.gateway.loop();assert(!f.gateway.request_ack(0x24));
  receive(f.gateway,frame(),220200);assert(f.gateway.request_ack(0x24));
 }
 clean(); {
  Fixture f(false,true);stable(f.gateway);assert(f.gateway.request_ack(0x23));deferred();
  fake_suspended=true;time_at(40200);f.gateway.loop();assert(!f.gateway.request_ack(0x24));fake_suspended=false;
 }
}
static void test_framing_after_confirmed_usb_delivery() {
 for(bool deliver : {false,true}) {
  clean(); {
   Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
   if(deliver){driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();}
   const auto stops=fake_uninstalls;auto damaged=frame();damaged.bytes[89]^=1;
   receive(f.gateway,damaged,40211);
   if(deliver) {
    assert(fake_uninstalls==stops && usb::running());const auto count=in_count();
    f.gateway.request_setpoint(0,23);assert(!fake_deferred && in_count()==count);
    time_at(41211);f.gateway.loop();assert(f.last_command.state=="awaiting_readback");
    receive(f.gateway,frame(0x21,2400),42000);time_at(43000);f.gateway.loop();
    assert(f.last_command.state=="confirmed_by_readback" && fake_uninstalls==stops);
   } else assert(fake_uninstalls==stops+1 && !usb::running());
  }
 }
 clean(); {
  Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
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
   Fixture f(true);f.gateway.enable_zone(zone);
   auto initial=frame();initial.bytes[13+2*zone]=0x98;initial.bytes[14+2*zone]=0x08;seal(initial.bytes.data(),initial.size);
   receive(f.gateway,initial,100);receive(f.gateway,initial,20100);receive(f.gateway,initial,40100);
   f.gateway.request_setpoint(zone,expected[zone]/100.0f);deferred();
   driver->xfer_cb(0,0x81,0,88);time_at(40200);f.gateway.loop();const auto stops=fake_uninstalls;
   Frame rejected{},readback{};rejected.size=readback.size=90;
   std::copy(bad[zone],bad[zone]+90,rejected.bytes.begin());std::copy(good[zone],good[zone]+90,readback.bytes.begin());
   assert(!valid_frame(rejected.bytes.data(),90) && valid_frame(readback.bytes.data(),90));
   for(unsigned i=0;i<90;i++)if(rejected.bytes[i]!=readback.bytes[i])assert(i==13+zone*2 || i==14+zone*2);
   assert(rejected.bytes[89]==readback.bytes[89] && readback.bytes[86]==10);
   receive(f.gateway,rejected,40211);assert(usb::running() && fake_uninstalls==stops);
   receive(f.gateway,readback,40349);time_at(41400);f.gateway.loop();
   assert(f.last_command.state=="confirmed_by_readback" && fake_uninstalls==stops);
   assert(!fake_deferred); // No replay after rejection/readback.
  }
 }
}
static void test_fast_successive_writes_and_status() {
 clean(); {
  Fixture f(true);esphome::binary_sensor::BinarySensor writes;
  f.gateway.set_diagnostic_binary(4,&writes);stable(f.gateway);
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
  f.gateway.request_setpoint(0,23);assert(fake_deferred);
 }
}
static void test_fast_write_partial_timeout() {
 clean(); {
  Fixture f(true);esphome::binary_sensor::BinarySensor writes;
  f.gateway.set_diagnostic_binary(4,&writes);stable(f.gateway);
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
  Fixture f;esphome::sensor::Sensor legacy,interruptions,errors;
  f.gateway.set_diagnostic_sensor(3,&legacy);f.gateway.set_diagnostic_sensor(17,&interruptions);f.gateway.set_diagnostic_sensor(18,&errors);
  for(const uint8_t *bytes:{write_0_rejected,write_1_rejected,write_2_rejected}) {
   Frame bad{};bad.size=90;std::copy(bytes,bytes+90,bad.bytes.begin());receive(f.gateway,bad,100);
  }
  Frame energy{};energy.size=175;std::copy(energy_current_capture,energy_current_capture+175,energy.bytes.begin());
  time_at(200);enqueue_fragment(frame(),0,64);f.gateway.loop();receive(f.gateway,energy,201);
  time_at(300);enqueue_fragment(energy,0,64);f.gateway.loop();receive(f.gateway,frame(),301);
  time_at(1301);f.gateway.loop();
  assert(legacy.state==5 && interruptions.state==2 && errors.state==3);
 }
 for(uint32_t start:{10000U,UINT32_MAX-5000}) {
  clean(); {
   Fixture f;esphome::sensor::Sensor age,last;
   f.gateway.set_diagnostic_sensor(0,&age);f.gateway.set_diagnostic_sensor(16,&last);
   receive(f.gateway,frame(),start);assert(age.state==0 && last.state==0);
   auto count=age.publications, other=last.publications;
   for(uint32_t dt=1000;dt<10000;dt+=1000) {
    time_at(start+dt);f.gateway.loop();
    assert(age.publications==count && last.publications==other);
   }
   time_at(start+10000);f.gateway.loop();assert(age.state==10 && last.state==10);
   assert(age.publications==count+1 && last.publications==other+1);
   // Internal freshness is checked every loop, independent of age publication.
   time_at(start+60000);f.gateway.loop();assert(f.available.state);
   time_at(start+60001);f.gateway.loop();
   assert(age.state==60 && last.state==60); // next age sample not due yet
   // Binary diagnostics retain their usual one-second cadence.
   time_at(start+61001);f.gateway.loop();assert(!f.available.state);
  }
 }
}
static void test_schedule_entities() {
 clean(); {
  Fixture f;ObservedTextSensor display,raw;
  f.gateway.set_program_schedule(0,&display);f.gateway.set_secondary_text(0,&raw);
  assert(!display.has_state() && !raw.has_state());
  Frame page{};page.size=sizeof(capture_23);std::copy(capture_23,capture_23+page.size,page.bytes.begin());
  receive(f.gateway,page,100);
  assert(display.state=="Mon-Fri 07:00-09:00, 17:00-22:00; Sat-Sun 08:00-23:00");
  assert(raw.state=="3E0180 3E0180 3E0180 3E0180 3E0180 7FFF00 7FFF00");
  assert(display.publications==1 && raw.publications==1);
  receive(f.gateway,page,1100);assert(display.publications==1 && raw.publications==1);
  page.bytes[118]^=1;receive(f.gateway,page,2100);assert(display.publications==1);
 }
}
static Frame report24(uint16_t k1=1850) {
 Frame f{};f.size=sizeof(capture_24);std::copy(capture_24,capture_24+f.size,f.bytes.begin());
 f.bytes[5]=k1&255;f.bytes[6]=k1>>8;seal(f.bytes.data(),f.size);return f;
}
static void test_data_policy_and_limits() {
 auto captured_limits=[](){Frame f{};f.size=sizeof(capture_22);std::copy(capture_22,capture_22+f.size,f.bytes.begin());return f;};
 for(bool aqua : {false,true}) {
  clean();Fixture f;f.gateway.set_model_aqua(aqua);
  std::array<ObservedSensor,27> sensors;
  for(unsigned i=0;i<sensors.size();i++)f.gateway.set_secondary_sensor(i,&sensors[i]);
  auto r=report24(1600);receive(f.gateway,r,100);
  assert(sensors[6].has_state() && sensors[22].has_state());
  receive(f.gateway,frame(),200);
  for(unsigned i=6;i<sensors.size();i++)if(i<=11 || i>=22)assert(!sensors[i].has_state() && std::isnan(sensors[i].state));
  receive(f.gateway,r,300);assert(sensors[6].has_state());
  time_at(60301);f.gateway.loop();assert(!sensors[6].has_state());
  receive(f.gateway,r,60400);assert(sensors[6].has_state());
  fake_suspended=true;time_at(60500);f.gateway.loop();assert(!sensors[6].has_state());
  assert(!fake_nvs_durable.count("limits") && !fake_nvs_durable.count("return"));
 }
 clean();{
  Fixture f;ObservedSensor tariff,energy;f.gateway.set_secondary_sensor(20,&tariff);f.gateway.set_secondary_sensor(14,&energy);
  receive(f.gateway,captured_limits(),100);
  Frame r{};r.size=sizeof(capture_26);std::copy(capture_26,capture_26+r.size,r.bytes.begin());receive(f.gateway,r,200);
  receive(f.gateway,frame(),300);time_at(86401000);f.gateway.loop();assert(tariff.has_state() && energy.has_state());
 }
 clean();{
  Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24.5f);assert(!fake_deferred);
  auto r=frame();r.bytes[81]=5;seal(r.bytes.data(),r.size);receive(f.gateway,r,41000);
  f.gateway.request_setpoint(0,31);assert(fake_deferred);
 }
 clean();{
  Fixture f;f.gateway.set_pac_identity("test-unit");f.gateway.set_fallback_limits(17,23,23,30);assert(f.gateway.reload_limits());
  assert(f.gateway.temperature_limits()[0]==17);
  receive(f.gateway,captured_limits(),100);assert(f.gateway.temperature_limits()[0]==16);
  assert(fake_nvs_durable.count("limits"));const auto commits=fake_nvs_commits;
  receive(f.gateway,captured_limits(),200);assert(fake_nvs_commits==commits);
  auto invalid=captured_limits();invalid.bytes[9]=0xff;invalid.bytes[10]=0xff;seal(invalid.bytes.data(),invalid.size);
  receive(f.gateway,invalid,300);assert(f.gateway.temperature_limits()[0]==16 && fake_nvs_commits==commits);
 }
 fake_transfers.clear();fake_deferred=nullptr;time_at(0);
 {Fixture f;f.gateway.set_pac_identity("test-unit");assert(f.gateway.reload_limits());assert(f.gateway.temperature_limits()[0]==16);}
 fake_transfers.clear();fake_deferred=nullptr;time_at(0);
 {Fixture f;f.gateway.set_pac_identity("different-unit");f.gateway.set_fallback_limits(18,23,23,30);assert(f.gateway.reload_limits());assert(f.gateway.temperature_limits()[0]==18);}
}
static void complete_poll_tx(Fixture &f,uint32_t at,unsigned size=8) {
 deferred();driver->xfer_cb(0,0x81,0,size);time_at(at);f.gateway.loop();
}
static void test_acquisition_admission_messages() {
 // Personal configuration: no secondary report has been received. The explicit
 // authorization is the only failing prerequisite for a 16 C heating target.
 for (uint8_t page : {uint8_t(0x20),uint8_t(0x22),uint8_t(0x23),uint8_t(0x24)}) {
  clean();Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,false);
  receive(f.gateway,frame(0x21,1600),100);receive(f.gateway,frame(0x21,1600),20100);receive(f.gateway,frame(0x21,1600),40100);
  assert(f.gateway.temperature_limits()[0]==16 && f.gateway.temperature_limits()[1]==24);
  assert(!f.gateway.request_acquisition(page) && !fake_deferred);
  assert(f.last_message.state=="Acquisition not started: temporary K1 return is not authorized (secondary_polling.allow_temporary_setpoint_return).");
  f.gateway.set_secondary_polling(false,900000,21600000,true);
  assert(f.gateway.request_acquisition(page) && fake_deferred);
 }
 clean();{Fixture f(false);stable(f.gateway);assert(!f.gateway.request_acquisition(0x20));
  assert(f.last_message.state=="Acquisition not started: settings writes are disabled.");}
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);f.gateway.set_model_aqua(true);stable(f.gateway);
  assert(!f.gateway.request_acquisition(0x20));assert(f.last_message.state=="Acquisition not started: temporary K1 return is not supported for AquaAIR.");}
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);
  auto r=frame(0x21,0);receive(f.gateway,r,100);receive(f.gateway,r,20100);receive(f.gateway,r,40100);
  assert(!f.gateway.request_acquisition(0x20));assert(f.last_message.state=="Acquisition not started: K1 is off or has no active setpoint.");}
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);
  assert(!f.gateway.request_acquisition(0x20));assert(f.last_message.state=="Acquisition not started: PAC report 0x21 is not ready or stabilized.");}
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);
  receive(f.gateway,frame(0x21,2500),100);receive(f.gateway,frame(0x21,2500),20100);receive(f.gateway,frame(0x21,2500),40100);
  assert(!f.gateway.request_acquisition(0x20));assert(f.last_message.state=="Acquisition not started: K1 setpoint is outside the effective temperature limits.");}
}
static void test_manual_acquisition_retries() {
 // Each target can pass through 0x20 then return to 0x21 without success.
 for(uint8_t target : {uint8_t(0x20),uint8_t(0x22),uint8_t(0x23),uint8_t(0x24)}) {
  clean();Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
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
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);
  receive(f.gateway,frame(0x20),40300);receive(f.gateway,frame(),40400);receive(f.gateway,frame(),60400);receive(f.gateway,frame(),80400);
  assert(fake_deferred);complete_poll_tx(f,80500);receive(f.gateway,report22(),80600);receive(f.gateway,frame(),80700);
  receive(f.gateway,frame(),100700);receive(f.gateway,frame(),120700);assert(fake_deferred);complete_poll_tx(f,120800);
  Frame p{};p.size=sizeof(capture_23);std::copy(capture_23,capture_23+p.size,p.bytes.begin());receive(f.gateway,p,120900);
  receive(f.gateway,frame(),121000);assert(!fake_deferred && !f.gateway.acquisition());
  assert(f.last_message.state=="Acquisition complete. Normal operation restored.");
 }
 // At most six controls in one acquisition, despite repeated 0x21 returns.
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));uint32_t now=40100;
  for(unsigned attempt=0;attempt<6;attempt++) {
   complete_poll_tx(f,now+100);if(attempt<5)receive(f.gateway,frame(0x20),now+200);receive(f.gateway,frame(),now+300);
   if(attempt<5) {receive(f.gateway,frame(),now+20300);receive(f.gateway,frame(),now+40300);assert(fake_deferred);now+=40300;}
  }
  assert(!fake_deferred && !f.gateway.acquisition());
  assert(f.last_message.state=="Partial acquisition. Normal operation restored; requested report not received.");
 }
 // The six-minute deadline is shared across attempts and stabilization.
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);
  receive(f.gateway,frame(0x20),40300);receive(f.gateway,frame(),40400);
  time_at(400100);f.gateway.loop();assert(!fake_deferred && !f.gateway.acquisition());
 }
 // A user command cancels a retry while normal 0x21 is available.
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);receive(f.gateway,frame(0x20),40300);receive(f.gateway,frame(),40400);
  f.gateway.request_setpoint(0,23);assert(!f.gateway.acquisition() && fake_deferred);
  deferred();assert(fake_transfers.back().size==88 && fake_transfers.back().buffer[4]==0x10);
 }
 // Explicit normal operation cancels pending retries.
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);receive(f.gateway,frame(0x20),40300);
  assert(f.gateway.request_acquisition(0x21));receive(f.gateway,frame(),40400);assert(!fake_deferred && !f.gateway.acquisition());
 }
 // A control whose USB delivery timed out is never automatically replayed.
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));deferred();time_at(130100);f.gateway.loop();
  assert(!fake_deferred && !f.gateway.journal());
 }
}
static void test_acquisition_stabilization_priority() {
 // Fast write readiness after a valid 0x21 permits user control during retry wait.
 clean();{Fixture f(true);esphome::binary_sensor::BinarySensor writes;f.gateway.set_diagnostic_binary(4,&writes);
  f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
  assert(f.gateway.request_acquisition(0x23));complete_poll_tx(f,40200);
  receive(f.gateway,frame(0x20),40300);assert(!writes.state);receive(f.gateway,frame(),40400);
  assert(f.gateway.acquisition() && f.gateway.session().write_ready(40400) && writes.state);
  f.gateway.request_setpoint(0,23);assert(!f.gateway.acquisition() && fake_deferred);
 }
 // A new manual acquisition can wait for three reports; all targets are supported.
 for(uint8_t page : {uint8_t(0x20),uint8_t(0x22),uint8_t(0x23),uint8_t(0x24)}) {
  clean();Fixture f(true);esphome::binary_sensor::BinarySensor writes;f.gateway.set_diagnostic_binary(4,&writes);
  f.gateway.set_secondary_polling(false,900000,21600000,true);receive(f.gateway,frame(),100);
  assert(f.gateway.session().write_ready(100) && !f.gateway.session().ready(100));
  assert(f.gateway.request_acquisition(page) && !fake_deferred);
  assert(f.last_message.state=="Acquisition queued. Waiting for report 0x21 to stabilize.");
  time_at(1100);f.gateway.loop();assert(writes.state);
  receive(f.gateway,frame(),20100);assert(!fake_deferred);
  receive(f.gateway,frame(),40100);assert(fake_deferred);
  deferred();assert(fake_transfers.back().buffer[4]==0x41);
 }
 // A user write preempts a queued request and no navigation is replayed.
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);receive(f.gateway,frame(),100);
  assert(f.gateway.request_acquisition(0x23));f.gateway.request_setpoint(0,23);
  assert(!f.gateway.acquisition() && fake_deferred);deferred();assert(fake_transfers.back().size==88);
 }
 // Resume cancels the queue, and invalid prerequisites never enter it.
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);receive(f.gateway,frame(),100);
  assert(f.gateway.request_acquisition(0x23));assert(f.gateway.request_acquisition(0x21));assert(!f.gateway.acquisition() && !fake_deferred);
 }
 clean();{Fixture f(true);receive(f.gateway,frame(),100);assert(!f.gateway.request_acquisition(0x23) && !f.gateway.acquisition());}
 // Loss, restart, and expiry do not start a queued request later.
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);receive(f.gateway,frame(),100);
  assert(f.gateway.request_acquisition(0x23));driver->reset(0);open_interfaces();time_at(200);f.gateway.loop();
  assert(!f.gateway.acquisition() && !fake_deferred);
 }
 clean();{Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);receive(f.gateway,frame(),100);
  assert(f.gateway.request_acquisition(0x23));time_at(360100);f.gateway.loop();assert(!f.gateway.acquisition() && !fake_deferred);
 }
}
static void test_monitoring_ten_minute_budget() {
 clean();Fixture f(true);f.gateway.set_secondary_polling(false,900000,21600000,true);stable(f.gateway);
 assert(f.gateway.request_acquisition(0x24));complete_poll_tx(f,40200);
 // Start the clock on first valid 0x24, not on the request or navigation.
 const uint32_t first=60300;receive(f.gateway,report24(1600),first);
 for(uint32_t offset=20000;offset<600000;offset+=20000) {
  receive(f.gateway,report24(1600),first+offset);assert(!fake_deferred);
 }
 time_at(first+599999);f.gateway.loop();assert(!fake_deferred);
 receive(f.gateway,report24(1600),first+600000);assert(fake_deferred && f.gateway.session().command().value==1650);
 complete_poll_tx(f,first+600100,88);receive(f.gateway,frame(0x21,1650),first+600200);
 receive(f.gateway,frame(0x21,1650),first+620200);receive(f.gateway,frame(0x21,1650),first+640200);
 assert(fake_deferred && f.gateway.session().command().value==1600);
 complete_poll_tx(f,first+640300,88);receive(f.gateway,frame(0x21,1600),first+640400);assert(!f.gateway.journal());
}
static void test_requested_monitoring() {
 for(bool developer : {false,true}) for(bool raw : {false,true}) for(bool explicit_stop : {false,true}) {
  clean();Fixture f(true,false,developer,raw);f.gateway.set_secondary_polling(false,900000,21600000,true);
  f.gateway.set_monitoring_duration(60000);ObservedSensor fan;f.gateway.set_secondary_sensor(22,&fan);
  stable(f.gateway);assert(f.gateway.request_acquisition(0x24));complete_poll_tx(f,40200);
  receive(f.gateway,report24(1600),40300);assert(fan.has_state());
  receive(f.gateway,report24(1600),60300);assert(!fake_deferred);
  if(explicit_stop) {assert(f.gateway.request_acquisition(0x21));assert(!fan.has_state());time_at(60301);f.gateway.loop();}
  else receive(f.gateway,report24(1600),100300);
  assert(fake_deferred && f.gateway.session().command().value==1650);
  complete_poll_tx(f,100400,88);receive(f.gateway,frame(0x21,1650),100500);
  receive(f.gateway,frame(0x21,1650),120500);receive(f.gateway,frame(0x21,1650),140500);
  assert(f.gateway.session().command().value==1600);complete_poll_tx(f,140600,88);
  receive(f.gateway,frame(0x21,1600),140700);assert(!f.gateway.journal());
  assert(f.last_message.state=="Acquisition complete. Normal operation restored.");
 }
}
static void test_automatic_secondary() {
 // Entry requires an active, admissible K1 and explicit permission.
 for(unsigned guard=0;guard<4;guard++) {
  clean();Fixture f(guard!=0);f.gateway.set_secondary_polling(true,900000,21600000,guard!=1);
  auto r=frame(0x21,guard==2?0:guard==3?2450:2200);
  receive(f.gateway,r,100);receive(f.gateway,r,20100);receive(f.gateway,r,60100);
  assert(!fake_deferred);
 }
 for(bool external : {false,true}) {
  clean();Fixture f(true);f.gateway.set_secondary_polling(true,900000,21600000,true);
  stable(f.gateway);receive(f.gateway,frame(),60100);assert(fake_deferred && f.gateway.acquisition()==10);
  complete_poll_tx(f,60200);
  // Direct jump to 24, fresh K1 differs from departure: restoration must use 23, not 22.
  receive(f.gateway,report24(2300),60300);
  time_at(80300);f.gateway.loop();assert(fake_deferred && f.gateway.journal()==1);
  assert(f.gateway.session().command().value==2250);
  complete_poll_tx(f,80400,88);
  receive(f.gateway,frame(0x21,external?2350:2250),80500);
  if(external) {
   time_at(140500);f.gateway.loop();receive(f.gateway,frame(0x21,2350),140600);
   assert(!fake_deferred && !f.gateway.journal());
  }
  else {
   // Three fresh reports restore normal write aptitude after departure from 24.
   receive(f.gateway,frame(0x21,2250),100500);receive(f.gateway,frame(0x21,2250),120500);
   assert(fake_deferred && f.gateway.journal()==2);
   assert(f.gateway.session().command().value==2300);
   complete_poll_tx(f,120600,88);receive(f.gateway,frame(0x21,2300),120700);
   assert(!f.gateway.journal() && !f.gateway.acquisition());
  }
  // Missing reports must be retried, but never immediately.
  receive(f.gateway,frame(),180700);receive(f.gateway,frame(),200700);receive(f.gateway,frame(),220700);
  assert(!fake_deferred);
  receive(f.gateway,frame(),960100);receive(f.gateway,frame(),980100);receive(f.gateway,frame(),1000100);
  assert(fake_deferred && f.gateway.acquisition()==10);
 }
 // Follow observed 22/23 pages, then accept spontaneous 21 before any nudge.
 clean();{
  Fixture f(true);f.gateway.set_secondary_polling(true,900000,21600000,true);
  stable(f.gateway);receive(f.gateway,frame(),60100);complete_poll_tx(f,60200);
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
  Fixture f(true);f.gateway.set_secondary_polling(true,900000,21600000,true);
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
  Fixture f(true);f.gateway.set_secondary_polling(true,900000,21600000,true);
  stable(f.gateway);receive(f.gateway,frame(0x21,1600),60100);complete_poll_tx(f,60200);
  receive(f.gateway,report24(1600),60300);
  fake_nvs_commit_hook=[](){fake_nvs_commit_hook=nullptr;auto r=report24(1600);enqueue_fragment(r,0,64);enqueue_fragment(r,64,23);};
  time_at(80300);f.gateway.loop();assert(!fake_deferred && !f.gateway.suspended());
  time_at(80400);f.gateway.loop();assert(fake_deferred && f.gateway.session().command().value==1650);
 }
 // Durable journal survives a reboot; an already-submitted restore is never replayed.
 for(bool restore_sent : {false,true}) {
  clean();{
   Fixture f(true);f.gateway.set_secondary_polling(true,900000,21600000,true);
   stable(f.gateway);receive(f.gateway,frame(),60100);complete_poll_tx(f,60200);
   receive(f.gateway,report24(2200),60300);time_at(80300);f.gateway.loop();
   if(restore_sent) {
    complete_poll_tx(f,80400,88);receive(f.gateway,frame(0x21,2150),80500);
    receive(f.gateway,frame(0x21,2150),100500);receive(f.gateway,frame(0x21,2150),120500);
    assert(f.gateway.journal()==2);
   }
  }
  fake_deferred=nullptr;fake_transfers.clear();time_at(0);
  {Fixture f(true);receive(f.gateway,frame(0x21,2150),100);
   if(restore_sent) {assert(!fake_deferred && f.gateway.suspended());}
   else {
    assert(fake_deferred && f.gateway.journal()==2);
    complete_poll_tx(f,200,88);receive(f.gateway,frame(0x21,2200),300);
    assert(!f.gateway.journal());
   }
  }
 }
 // Failed journal persistence must prevent the temporary write.
 clean();{
  Fixture f(true);f.gateway.set_secondary_polling(true,900000,21600000,true);
  stable(f.gateway);receive(f.gateway,frame(),60100);complete_poll_tx(f,60200);
  receive(f.gateway,report24(2200),60300);fake_nvs_commit_ok=false;
  time_at(80300);f.gateway.loop();assert(!fake_deferred && f.gateway.suspended());
 }
 // The 20+21 batch must not trigger another ACK20 from the frame callback.
 clean();{
  Fixture f(true);f.gateway.set_secondary_polling(true,900000,21600000,true);
  stable(f.gateway);receive(f.gateway,frame(),60100);complete_poll_tx(f,60200);
  receive(f.gateway,frame(0x20),60300);time_at(61300);f.gateway.loop();assert(!fake_deferred); // cooldown
  receive(f.gateway,frame(),61310);assert(!fake_deferred && !f.gateway.acquisition());
 }
 // 80 second report20 interval remains available, while writes remain unavailable.
 clean();{Fixture f;receive(f.gateway,frame(0x20),100);time_at(80100);f.gateway.loop();assert(f.available.state);}
}
static void test_indoor_fan_speed() {
 for(bool aqua : {false,true}) {
  clean(); {Fixture f;f.gateway.set_developer_mode(false);f.gateway.set_model_aqua(aqua);
   ObservedSensor fan;f.gateway.set_secondary_sensor(22,&fan);
   auto report=report24();report.bytes[39]=0xf8;report.bytes[40]=0x0c;seal(report.bytes.data(),report.size);
   receive(f.gateway,report,1100);assert(fan.has_state() && std::fabs(fan.state-332.0f)<0.001f);
   report.bytes[39]=0;report.bytes[40]=0;seal(report.bytes.data(),report.size);
   receive(f.gateway,report,2200);assert(fan.has_state() && fan.state==0);
   report.bytes[39]=100;receive(f.gateway,report,3300);assert(std::isnan(fan.state) && !fan.has_state());
  }
 }
}
static void test_air_probe_sensors() {
 for(bool aqua : {false,true}) {
  clean(); {Fixture f; f.gateway.set_developer_mode(false); f.gateway.set_model_aqua(aqua);
   ObservedSensor th5,th6,th3,thor; ObservedSensor *sensors[]={&th5,&th6,&th3,&thor};
   for(unsigned i=0;i<4;i++) f.gateway.set_secondary_sensor(23+i,sensors[i]);
   auto report=report24(); const unsigned offsets[]={51,53,59,67}; const int16_t values[]={4664,4576,4731,-10};
   for(unsigned i=0;i<4;i++){report.bytes[offsets[i]]=uint16_t(values[i])&255;report.bytes[offsets[i]+1]=uint16_t(values[i])>>8;}
   seal(report.bytes.data(),report.size);receive(f.gateway,report,1100);
   for(unsigned i=0;i<4;i++) {if(aqua) assert(!sensors[i]->has_state()); else assert(sensors[i]->has_state() && std::fabs(sensors[i]->state-values[i]/100.0f)<0.001f);}
   if(!aqua){report.bytes[51]=0x60;report.bytes[52]=0xf0;seal(report.bytes.data(),report.size);receive(f.gateway,report,2200);assert(!th5.has_state());}
  }
 }
}
static void test_valve_routing() {
 clean(); {Fixture f(true);f.gateway.set_developer_mode(false);ObservedTextSensor routing;
  f.gateway.set_valve_routing(&routing);
  const char *expected[]={"Initialization","Domestic hot water","Air","Standby","Safety standby","Switching","Unknown (6)","Unknown (255)"};
  const uint8_t values[]={0,1,2,3,4,5,6,255};
  for(unsigned i=0;i<8;i++) {
   auto r=frame();r.bytes[83]=values[i];seal(r.bytes.data(),r.size);receive(f.gateway,r,1100+i*1100);
   assert(routing.state==expected[i]);
  }
  auto bad=frame();bad.bytes[83]=2;receive(f.gateway,bad,10000); // checksum not repaired
  assert(routing.state!="Air");
  receive(f.gateway,frame(0x20),11100);assert(!routing.has_state() || routing.state.empty());
 }
}
static void test_new_diagnostic_sensors() {
 clean(); {Fixture f;f.gateway.set_developer_mode(false);
  ObservedSensor setback,peak,offpeak;f.gateway.set_active_temperature_setback(&setback);
  f.gateway.set_secondary_sensor(20,&peak);f.gateway.set_secondary_sensor(21,&offpeak);
  auto report=frame();report.bytes[75]=0xC8;report.bytes[76]=0;seal(report.bytes.data(),report.size);
  receive(f.gateway,report,1100);assert(setback.has_state() && std::fabs(setback.state-2.0f)<0.0001f);
  report.bytes[75]=0;seal(report.bytes.data(),report.size);receive(f.gateway,report,2200);
  assert(std::fabs(setback.state)<0.0001f); // mode unchanged: publish the report, not a mode-derived value
  Frame tariff{};tariff.size=sizeof(capture_22);std::copy(capture_22,capture_22+tariff.size,tariff.bytes.begin());
  receive(f.gateway,tariff,3300);assert(std::fabs(peak.state-0.270f)<0.0001f && std::fabs(offpeak.state-0.207f)<0.0001f);
  tariff.bytes[87]=0x0f;seal(tariff.bytes.data(),tariff.size);receive(f.gateway,tariff,4400);
  assert(std::fabs(peak.state-0.271f)<0.0001f && std::fabs(offpeak.state-0.207f)<0.0001f);
  tariff.bytes[87]=0x10;receive(f.gateway,tariff,5500);assert(std::fabs(peak.state-0.271f)<0.0001f);
 }
}
static void test_debug_k1() {
 for (bool from24 : {false,true}) for (bool increase : {false,true}) for (bool cool : {false,true}) {
  clean();Fixture f(true);
  auto initial=frame(0x21,cool?2500:1800);initial.bytes[81]=cool?5:1;seal(initial.bytes.data(),initial.size);
  receive(f.gateway,initial,100);
  if(from24)receive(f.gateway,report24(cool?2500:1800),200);
  f.gateway.request_debug_k1(increase);assert(fake_deferred);
  f.gateway.request_debug_k1(!increase);assert(!f.gateway.request_ack(0x23));
  const auto value=uint16_t((cool?2500:1800)+(increase?50:-50));
  deferred();Command expected;assert(setpoint_command(0,value/100.0f,expected,cool?22:16,cool?31:24));
  assert(fake_transfers.back().size==88 && std::equal(expected.frame.bytes.begin(),expected.frame.bytes.begin()+88,fake_transfers.back().buffer));
  auto answer=initial;answer.bytes[13]=value&255;answer.bytes[14]=value>>8;seal(answer.bytes.data(),answer.size);
  receive(f.gateway,answer,300);assert(f.gateway.session().status==CommandStatus::USB_PENDING);
  driver->xfer_cb(0,0x81,0,88);time_at(400);f.gateway.loop();
  assert(f.gateway.session().status==CommandStatus::AWAITING_READBACK);
  receive(f.gateway,answer,500);assert(f.gateway.session().status==CommandStatus::CONFIRMED && in_count()==1);
 }
 // Permissions, current evidence, active mode, bounds and transport are independent guards.
 for(unsigned guard=0;guard<10;guard++) {
  clean();Fixture f(guard!=0,false,guard!=1);
  auto initial=frame(0x21,guard==4?2400:guard==5?0:guard==6?1801:1800);
  initial.bytes[81]=guard==7?0:guard==8?0xFF:1;seal(initial.bytes.data(),initial.size);
  if(guard!=2)receive(f.gateway,initial,100);
  if(guard==2)receive(f.gateway,report24(1800),200); // fresh setting without a known mode
  if(guard==3) {time_at(60101);f.gateway.loop();}
  if(guard==9)fake_nvs_commit_ok=false; // exercise persistence failure via budget save
  if(guard==9) {time_at(3600000);f.gateway.loop();receive(f.gateway,initial,3600100);}
  f.gateway.request_debug_k1(true);assert(!fake_deferred && in_count()==0);
 }
 // A fresh 0x24 K1 is usable even when the last normal 0x21 setting is old.
 clean();{Fixture f(true);receive(f.gateway,frame(0x21,1800),100);
  receive(f.gateway,report24(1850),120300);f.gateway.request_debug_k1(true);assert(fake_deferred);
  deferred();assert(fake_transfers.back().buffer[13]==0x6C && fake_transfers.back().buffer[14]==0x07);
 }
 // A fresh unrelated report must not revive an old K1 observation.
 for(uint8_t page : {uint8_t(0x20),uint8_t(0x22),uint8_t(0x23),uint8_t(0x26),uint8_t(0x4A)}) {
  clean();Fixture f(true);receive(f.gateway,frame(),100);receive(f.gateway,report24(1800),200);
  receive(f.gateway,frame(page),120300);f.gateway.request_debug_k1(true);assert(!fake_deferred);
 }
 // Old-generation evidence and a framing fault must not authorize manual writes.
 for(bool fresh24 : {false,true}) {
  clean();Fixture f(true);receive(f.gateway,frame(0x21,1800),100);
  driver->reset(0);open_interfaces();time_at(200);f.gateway.loop();
  receive(f.gateway,fresh24?report24(1800):frame(0x20),300);
  f.gateway.request_debug_k1(true);assert(!fake_deferred);
 }
 clean();{Fixture f(true);receive(f.gateway,frame(0x21,1800),100);
  auto bad=frame();bad.bytes[89]^=1;receive(f.gateway,bad,200);
  f.gateway.request_debug_k1(true);assert(!fake_deferred);
 }
 // Effective local limits, including a different cooling range, govern the debug primitive.
 for(bool cool : {false,true}) for(bool increase : {false,true}) {
  clean();Fixture f(true);f.gateway.set_fallback_limits(17,23,24,28);assert(f.gateway.reload_limits());
  auto r=frame(0x21,uint16_t((cool?(increase?28:24):(increase?23:17))*100));
  r.bytes[81]=cool?5:1;seal(r.bytes.data(),r.size);receive(f.gateway,r,100);
  f.gateway.request_debug_k1(increase);assert(!fake_deferred);
 }
 // A valid PAC 0x22 supersedes the local fallback limits.
 clean();{Fixture f(true);f.gateway.set_fallback_limits(18,22,24,28);assert(f.gateway.reload_limits());
  Frame limits{};limits.size=sizeof(capture_22);std::copy(capture_22,capture_22+limits.size,limits.bytes.begin());
  receive(f.gateway,limits,100);receive(f.gateway,frame(0x21,2200),200);f.gateway.request_debug_k1(true);
  assert(fake_deferred);
 }
 // Millisecond rollover preserves the same 60-second evidence lifetime.
 clean();{Fixture f(true);receive(f.gateway,frame(0x21,1800),UINT32_MAX-400);
  time_at(599);f.gateway.request_debug_k1(true);assert(fake_deferred);
 }
}
static void matrix_irq(void *) {}
static void test_logging_modes() {
 for(bool developer : {false,true}) for(bool raw : {false,true}) {
  clean();Fixture f(true,false,developer,raw);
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
 // A blocking debug log must not allow a setting to age past the write guard.
 clean();{Fixture f(true);receive(f.gateway,frame(0x21,1800),100);
  fake_log_hook=[](){time_at(60101);};f.gateway.request_debug_k1(true);
  assert(!fake_deferred && !f.gateway.session().pending());
 }
}
static void test_web_update_admission(){
 clean();{
  Fixture f(true);esphome::http_request::HttpRequestUpdate native;esphome::http_request::OtaHttpRequestComponent ota;
  GuardedUpdate update;update.set_gateway(&f.gateway);update.set_updater(&native);update.set_ota(&ota);update.setup();
  update.perform(true);assert(native.installs==0); // no manifest, even force
  native.available();f.gateway.pending_return_for_test(true);
  update.perform(false);assert(native.installs==0); // inherited durable return
  f.gateway.pending_return_for_test(false);
  update.check();assert(native.checks==1);
  native.available();assert(update.update_info.latest_version=="test");
  receive(f.gateway,frame(),100);receive(f.gateway,frame(),1100);
  f.gateway.request_setpoint(0,24.0f);assert(fake_deferred);
  update.perform(false);assert(native.installs==0); // USB/command ownership
 }
 clean();{
  Fixture f(true);esphome::http_request::HttpRequestUpdate native;esphome::http_request::OtaHttpRequestComponent ota;
  GuardedUpdate update;update.set_gateway(&f.gateway);update.set_updater(&native);update.set_ota(&ota);update.setup();native.available();
  receive(f.gateway,frame(),100);receive(f.gateway,frame(),1100);
  update.perform(false);assert(native.installs==1 && update.state==esphome::update::UPDATE_STATE_INSTALLING);
  const auto before=in_count();f.gateway.request_setpoint(0,24.0f);
  assert(!fake_deferred && in_count()==before && !f.gateway.request_acquisition(0x24));
  assert(!f.gateway.request_ack(0x21) && !f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
  f.gateway.request_debug_k1(true);assert(!fake_deferred && in_count()==before);
  assert(!f.gateway.begin_firmware_update());
  update.on_ota_state(esphome::ota::OTA_ERROR,0,1);native.available();
  f.gateway.request_setpoint(0,24.0f);assert(fake_deferred); // failure releases lock
 }
 clean();
}
static void test_recovery_switch_runtime() {
 clean(); {
  Fixture f(true, true);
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
int main(){
 uint8_t n;driver=usbd_app_driver_get_cb(&n);
 test_recovery_switch_runtime();
 test_logging_modes();
 test_acquisition_admission_messages();
 test_manual_acquisition_retries();
 test_acquisition_stabilization_priority();
 test_monitoring_ten_minute_budget();
 test_requested_monitoring();test_data_policy_and_limits();test_automatic_secondary();test_startup_and_feedback();test_individual_off();test_individual_mode_compatibility();test_spontaneous_navigation_and_expiry();test_indoor_fan_speed();test_air_probe_sensors();test_valve_routing();test_new_diagnostic_sensors();test_debug_k1();test_developer_write_serialization();test_schedule_entities();test_optimistic_controls();test_optimistic_rollback();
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

 test_web_update_admission();test_rx_clock_races();test_no_fan_modes();test_full_reset();test_report21_entities();test_rejections();
 clean();{
  Fixture f;assert(std::isnan(f.climate.target_temperature) && !f.climate.has_state());stable(f.gateway);
  assert(f.climate.target_temperature==22 && f.available.state && f.status.state=="ready_read_only");
  assert(!f.candidate.has_state() && std::isnan(f.climate.current_temperature));
  f.gateway.request_setpoint(0,24);assert(fake_deferred==nullptr && in_count()==0 && f.climate.target_temperature==22);
  time_at(102000);f.gateway.loop();assert(std::isnan(f.climate.target_temperature) && !f.climate.has_state() && !f.available.state);
 }
 clean();{
  Fixture f;auto reading=frame();reading.bytes[53]=0x33;reading.bytes[54]=0x06;seal(reading.bytes.data(),reading.size);
  receive(f.gateway,reading,100);assert(f.candidate.has_state() && std::abs(f.candidate.state-15.87f)<0.01f);
  assert(std::abs(f.climate.current_temperature-15.87f)<0.01f);
  esphome::sensor::Sensor external;external.publish_state(21.5f);f.gateway.set_zone_temperature_sensor(0,&external);
  time_at(1200);f.gateway.loop();assert(f.climate.current_temperature==21.5f);
  assert(std::abs(f.candidate.state-15.87f)<0.01f);
  f.gateway.set_zone_temperature_sensor(0,nullptr);auto missing=frame();receive(f.gateway,missing,2200);
  assert(!f.candidate.has_state() && std::isnan(f.climate.current_temperature));
 }
 clean();{
  Fixture f;stable(f.gateway);const auto commits=fake_nvs_commits,connects=fake_connects,disconnects=fake_disconnects;
  const auto transfers=in_count();const auto installs=fake_installs,uninstalls=fake_uninstalls;
  assert(f.gateway.request_usb_reconnect());
  assert(!f.available.state && std::isnan(f.climate.target_temperature) && !f.climate.has_state());
  assert(f.status.state=="usb_reconnecting" && !f.gateway.request_usb_reconnect());
  assert(fake_disconnects==disconnects);time_at(40500);deferred();
  time_at(41499);f.gateway.loop();assert(!fake_deferred && fake_connects==connects);
  time_at(41500);f.gateway.loop();assert(fake_deferred);deferred();
  assert(fake_disconnects==disconnects+1 && fake_connects==connects+1);
  // A cached configured state must not turn this into a successful mount.
  assert(fake_mounted && !usb::mounted());time_at(42500);f.gateway.loop();assert(f.status.state=="usb_not_mounted");
  tinyusb_event_t mounted{};mounted.id=TINYUSB_EVENT_ATTACHED;fake_config.event_cb(&mounted,nullptr);
  receive(f.gateway,frame(),42600);assert(f.climate.target_temperature==22);
  assert(in_count()==transfers && fake_installs==installs && fake_uninstalls==uninstalls && fake_nvs_commits==commits);
 }
 clean();{
  Fixture f(false,true);receive(f.gateway,frame(0x20),100);assert(fake_deferred);
  const auto before=fake_disconnects;
  assert(!f.gateway.request_usb_reconnect());assert(!f.gateway.request_usb_reset()); // pending recovery: do not cancel/replay
  deferred();driver->xfer_cb(0,0x81,0,8);time_at(110);f.gateway.loop();
  const auto budget=fake_nvs_durable.at("budget");
  assert(f.gateway.request_usb_reconnect());deferred();time_at(1110);f.gateway.loop();deferred();
  assert(fake_disconnects==before+1 && fake_nvs_durable.at("budget")==budget && in_count()==1);
 }
 clean();{
  Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);assert(fake_deferred && in_count()==0);
  assert(!f.gateway.request_usb_reconnect());assert(!f.gateway.request_usb_reset());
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
  Fixture f(false,true);receive(f.gateway,frame(0x20),100);
  assert(fake_deferred && fake_nvs_durable.count("budget") && fake_nvs_commits>0);
  deferred();assert(fake_transfers.back().size==8 && fake_transfers.back().buffer[4]==0x40);
  driver->xfer_cb(0,0x81,0,8);time_at(200);f.gateway.loop();receive(f.gateway,frame(0x20),1000);
  assert(!fake_deferred && in_count()==1);
 }
 // Preserve NVS across a gateway restart; an unfinished recovery is not replayed or extended.
 fake_transfers.clear();time_at(0);{
  Fixture f(false,true);receive(f.gateway,frame(0x25),100);assert(!fake_deferred && in_count()==0);
  time_at(1100);f.gateway.loop();assert(f.status.state=="recovery_blocked");
 }
 clean();{
  Fixture f(false,true);fake_nvs_commit_ok=false;receive(f.gateway,frame(0x20),100);
  assert(!fake_deferred && in_count()==0);time_at(1100);f.gateway.loop();
  assert(f.status.state=="persistence_error_tx_disabled");
 }
 clean();{
  Fixture f(true);stable(f.gateway);f.gateway.request_setpoint(0,24);deferred();
  auto corrupt=frame();corrupt.bytes[30]^=1;receive(f.gateway,corrupt,40200);
  assert(!usb::running() && f.climate.target_temperature==22);
 }
 clean();{
  fake_nvs_durable["budget"]={0xFF,0xFF,0xFF};Fixture f(true,true);stable(f.gateway);
  assert(f.status.state=="persistence_error_tx_disabled");f.gateway.request_setpoint(0,24);assert(!fake_deferred);
 }
 clean();{
  Fixture f(true);uint32_t base=100;const auto installs=fake_installs;
  for(unsigned i=0;i<4;i++){
   receive(f.gateway,frame(),base);receive(f.gateway,frame(),base+20000);receive(f.gateway,frame(),base+40000);
   f.gateway.request_setpoint(0,24);deferred();const auto before=in_count();
   time_at(base+130000);f.gateway.loop();assert(!usb::running());assert(!f.gateway.request_usb_reconnect());assert(!f.gateway.request_usb_reset());
   time_at(base+160000);f.gateway.loop();assert(in_count()==before && !fake_deferred);
   if(i<3){assert(usb::running());open_interfaces();}else{assert(!usb::running() && f.status.state=="usb_restart_budget_exhausted");}
   base+=160100;
  }
  assert(fake_installs==installs+3);
  assert(!f.gateway.request_usb_reset()); // exhausted and automatic restart waiting
  time_at(3599999);f.gateway.loop();assert(!usb::running() && fake_installs==installs+3);
  time_at(3600000);f.gateway.loop();assert(!usb::running()); // renewal persisted at end of loop
  time_at(3600001);f.gateway.loop();assert(usb::running() && fake_installs==installs+4);
  const auto &budget=fake_nvs_durable.at("budget");assert(budget.size()==8 && budget[7]==1);
  assert(!fake_deferred); // restart does not replay a setting
 }
 clean();
 std::cout<<"PASS: actual component, full-stack reset/durable cap/failures/rollover/shutdown/fresh mount/no TX, diagnostic reconnect/invalidation/no TX/no NVS change, busy/restart refusal, passive boot, readback, suspend abort, durable recovery, corrupt/failed NVS, timeouts/budgets\n";
}
