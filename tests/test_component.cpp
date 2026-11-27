// SPDX-License-Identifier: Apache-2.0
// Actual ESPHome adapter, state machine and USB driver with fake platform I/O.
#include "aldes_usb.h"
#include "fixtures/write_readbacks.h"
#include "fixtures/secondary_captures.h"
#include "usb_descriptors.h"
#include "tinyusb.h"
#include "nvs.h"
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
 fake_install_result=fake_uninstall_result=ESP_OK;fake_uninstall_delay_ms=0;fake_mount_during_install=false;
 usb::stop();fake_transfers.clear();fake_deferred=nullptr;fake_mounted=true;fake_suspended=false;fake_nvs_durable.clear();fake_nvs_staged.clear();
 fake_nvs_open_ok=fake_nvs_commit_ok=true;fake_disconnect_ok=fake_connect_ok=true;time_at(0);
}
struct TestZoneClimate : ZoneClimate { using ZoneClimate::control; using ZoneClimate::traits; };
struct Fixture {
 struct Gateway : AldesUSB {const Session &session() const {return session_;}} gateway;
 ObservedSensor candidate;TestZoneClimate climate;
 esphome::text_sensor::TextSensor status,last_command,last_message;esphome::binary_sensor::BinarySensor available;
 Fixture(bool writes=false,bool recovery=false){
  gateway.enable_zone(0);gateway.set_zone_climate(0,&climate);climate.set_parent(&gateway,0);
  climate.set_fake_id(101);
  gateway.set_zone_report_temperature(0,&candidate);
  gateway.set_diagnostic_text(0,&status);gateway.set_diagnostic_text(2,&last_command);gateway.set_diagnostic_binary(1,&available);
  gateway.set_last_message(&last_message);
  gateway.set_developer_mode(true);gateway.set_allow_writes(writes);gateway.set_automatic_recovery(recovery);
  gateway.setup();assert(!gateway.failed);open_interfaces();
 }
 ~Fixture(){gateway.on_shutdown();}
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
  setenv("TZ","UTC0",1);tzset();receive(f.gateway,report,100);
  assert(departure.state=="2026-07-10T12:00:00Z" && return_date.state=="2026-11-26T12:00:00Z");
  assert(clock.state=="2026-11-26T12:34:56Z" && level.state==24 && ecs.has_state());
  const auto clock_count=clock.publications,climate_count=f.climate.publications,departure_count=departure.publications;
  receive(f.gateway,report,1100);assert(clock.publications==clock_count && f.climate.publications==climate_count && departure.publications==departure_count);
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);tzset();receive(f.gateway,report,2200);
  assert(clock.state=="2026-11-26T11:34:56Z");
  assert(departure.state=="2026-07-10T10:00:00Z" && return_date.state=="2026-11-26T11:00:00Z");
  stamp=fat(2026,7,1,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);receive(f.gateway,report,3300);assert(clock.state=="2026-07-01T10:00:00Z");
  stamp=fat(2026,3,29,2,30,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);receive(f.gateway,report,4400);assert(!clock.has_state());
  const auto invalid_date=fat(2025,2,29,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[5+i]=invalid_date>>(8*i);
  report.bytes[82]=3;report.bytes[73]=101;for(unsigned i=77;i<81;i++)report.bytes[i]=0;
  seal(report.bytes.data(),report.size);receive(f.gateway,report,5500);
  assert(!clock.has_state() && !ecs.has_state() && !level.has_state() && !departure.has_state() && return_date.has_state() && f.available.state);
  for(unsigned i=5;i<13;i++)report.bytes[i]=0;seal(report.bytes.data(),report.size);
  receive(f.gateway,report,6600);assert(!departure.has_state() && !return_date.has_state());
  time_at(67000);f.gateway.loop();assert(!clock.has_state() && !departure.has_state() && !return_date.has_state() && !f.available.state);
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
static void test_navigation() {
 clean(); {
  Fixture f(true,true);stable(f.gateway);assert(f.gateway.request_navigation_test());deferred();
  driver->xfer_cb(0,0x81,0,8);time_at(40200);f.gateway.loop();
  receive(f.gateway,frame(0x20),40300);deferred();
  driver->xfer_cb(0,0x81,0,8);time_at(40400);f.gateway.loop();
  receive(f.gateway,frame(),40500);assert(!f.gateway.session().ready(40500));
  f.gateway.request_setpoint(0,24);assert(fake_deferred);
 }
 clean(); {
  Fixture f(false, true); stable(f.gateway);
  assert(f.gateway.request_navigation_test()); assert(!f.gateway.request_navigation_test());
  deferred(); assert(fake_transfers.back().size==8 && fake_transfers.back().buffer[4]==0x41);
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  const auto partial = frame(); enqueue_fragment(partial,0,64); time_at(40250); f.gateway.loop();
  auto hello = frame(0x20); const uint8_t prefix[] = {0xFA,0xFD,0x29,0xFF,0x20,0x34,0x81,0x08,0x00,0x03,0x00,0x02,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x25,0x00,0x00,0x00,0x01};
  std::copy(prefix,prefix+sizeof(prefix),hello.bytes.begin()); seal(hello.bytes.data(),hello.size);
  receive(f.gateway,hello,40300); deferred();
  assert(fake_transfers.back().size==8 && fake_transfers.back().buffer[4]==0x40);
  driver->xfer_cb(0,0x81,0,8); time_at(40400); f.gateway.loop();
  receive(f.gateway,frame(),40500); receive(f.gateway,frame(),60500); receive(f.gateway,frame(),80500);
  assert(f.gateway.request_navigation_test());
 }
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_navigation_test()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  auto count=in_count(); time_at(220200); f.gateway.loop();
  receive(f.gateway,frame(0x25),220300); assert(in_count()==count && !fake_deferred);
  assert(!f.gateway.request_navigation_test());
 }
}
static void test_direct_21_to_22_and_recovery_blocked_button() {
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_navigation_test()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  receive(f.gateway,report22(),40300); assert(!fake_deferred);
  assert(!f.gateway.request_navigation_test()); assert(f.gateway.request_page22());
  assert(!f.gateway.request_page22());
 }
 clean(); {
  Fixture f(false,true); receive(f.gateway,report22(),100); assert(f.gateway.request_page22()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(200); f.gateway.loop();
  auto page=frame(0x23); page.size=119; page.bytes[2]=119; page.bytes[117]=0xFE; seal(page.bytes.data(),page.size);
  receive(f.gateway,page,300); assert(f.gateway.request_page23());
 }
}
static void test_navigation_to_22() {
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_navigation_test()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
  receive(f.gateway,frame(0x20),40300); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40400); f.gateway.loop();
  receive(f.gateway,report22(),40500); assert(f.gateway.request_page22());
  assert(!f.gateway.request_page22() && !f.gateway.request_navigation_test());
  deferred(); driver->xfer_cb(0,0x81,0,8); time_at(40600); f.gateway.loop();
  receive(f.gateway,report22(),60500); assert(!f.gateway.request_page22());
  receive(f.gateway,frame(),80500); receive(f.gateway,frame(),100500); receive(f.gateway,frame(),120500);
  receive(f.gateway,report22(),140500); assert(f.gateway.request_page22());
 }
}
static Frame report22() {
 auto f=frame(0x22); f.size=112; f.bytes[2]=112; f.bytes[39]=0; f.bytes[110]=0xFE; seal(f.bytes.data(),f.size); return f;
}
static void test_page22_manual() {
 clean(); {
  Fixture f(false,true); assert(!f.gateway.request_page22());
  receive(f.gateway,report22(),100); time_at(60101); assert(!f.gateway.request_page22());
  receive(f.gateway,report22(),60200); assert(f.gateway.request_page22()); assert(!f.gateway.request_page22());
  deferred(); const uint8_t expected[]={0xFD,0xFA,0x08,0xFF,0x42,0x22,0xFE,0xA0};
  assert(fake_transfers.back().size==8 && std::memcmp(fake_transfers.back().buffer,expected,8)==0);
  driver->xfer_cb(0,0x81,0,8); time_at(60300); f.gateway.loop(); const auto count=in_count();
  receive(f.gateway,frame(0x25),60400); assert(in_count()==count && !fake_deferred);
 }
 clean(); {
  Fixture f(false,true); receive(f.gateway,report22(),100); assert(f.gateway.request_page22()); deferred();
  time_at(90100); f.gateway.loop(); assert(!f.gateway.request_page22());
 }
}
static void test_page23_manual() {
 clean(); {
  Fixture f(false,true); assert(!f.gateway.request_page23());
  auto page=frame(0x23); page.size=119; page.bytes[2]=119; page.bytes[39]=0; page.bytes[117]=0xFE; seal(page.bytes.data(),page.size);
  receive(f.gateway,page,100); time_at(60101); assert(!f.gateway.request_page23());
  receive(f.gateway,page,60200); assert(f.gateway.request_page23()); assert(!f.gateway.request_page23());
  deferred(); const uint8_t expected[]={0xFD,0xFA,0x08,0xFF,0x43,0x23,0xFE,0x9E};
  assert(fake_transfers.back().size==8 && std::memcmp(fake_transfers.back().buffer,expected,8)==0);
  driver->xfer_cb(0,0x81,0,8); time_at(60300); f.gateway.loop(); const auto count=in_count();
  receive(f.gateway,frame(0x25),60400); assert(in_count()==count && !fake_deferred);
 }
}
static void test_direct23_and_ack() {
 clean(); {
  Fixture f(false,true); stable(f.gateway); assert(f.gateway.request_navigation_test()); deferred();
  driver->xfer_cb(0,0x81,0,8); time_at(40200); f.gateway.loop();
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
    assert(!f.gateway.request_ack(0x23));assert(!f.gateway.request_navigation_test());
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
  assert(!f.gateway.request_ack(0x23));assert(!f.gateway.request_navigation_test());
  assert(!f.gateway.request_usb_reset() && !f.gateway.request_usb_reconnect());
  f.gateway.request_setpoint(0,24);assert(f.climate.target_temperature==22);
  deferred();driver->xfer_cb(0,0x81,0,8);time_at(41200);f.gateway.loop();
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  time_at(41250);enqueue_fragment(frame(),0,64);f.gateway.loop();
  receive(f.gateway,energy,41300);
  assert(!f.gateway.request_ack(0x23) && !f.gateway.request_page22() && !f.gateway.request_page23());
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
static Frame rewrite_report24(uint16_t k1=1850) {
 Frame f{};f.size=sizeof(capture_24);std::copy(capture_24,capture_24+f.size,f.bytes.begin());
 f.bytes[5]=k1&255;f.bytes[6]=k1>>8;seal(f.bytes.data(),f.size);return f;
}
static void test_rewrite24() {
 for(unsigned mode=0;mode<5;mode++) {
  clean(); { Fixture f(mode!=0);if(mode==1)f.gateway.set_developer_mode(false);
   if(mode==2)receive(f.gateway,frame(),100);else receive(f.gateway,rewrite_report24(mode==3?1851:1850),100);
   if(mode==4)time_at(60101);
   f.gateway.request_rewrite24();assert(!fake_deferred && in_count()==0);
  }
 }
 clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(),100);
  // A queued newer USB event prevents use of unprocessed 24 evidence.
  time_at(200);enqueue_fragment(rewrite_report24(1900),0,64);f.gateway.request_rewrite24();assert(!fake_deferred);
  f.gateway.loop();time_at(1701);f.gateway.loop(); // expired partial invalidates evidence
  f.gateway.request_rewrite24();assert(!fake_deferred);
 }
 clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(),100);f.gateway.request_rewrite24();
  assert(fake_deferred && f.gateway.session().status==CommandStatus::USB_PENDING);
  assert(!f.gateway.request_ack(0x23));f.gateway.request_setpoint(0,23);assert(in_count()==0);
  deferred();assert(fake_transfers.back().size==88);Command expected;assert(setpoint_command(0,18.5f,expected));
  assert(std::equal(expected.frame.bytes.begin(),expected.frame.bytes.begin()+88,fake_transfers.back().buffer));
  receive(f.gateway,frame(0x21,1850),200);assert(f.gateway.session().status==CommandStatus::USB_PENDING);
  driver->xfer_cb(0,0x81,0,88);time_at(300);f.gateway.loop();
  assert(f.gateway.session().status==CommandStatus::AWAITING_READBACK && !f.gateway.request_ack(0x23));
  receive(f.gateway,frame(0x21,1800),400);assert(f.gateway.session().pending());
  receive(f.gateway,frame(0x21,1850),500);assert(f.gateway.session().status==CommandStatus::CONFIRMED);
  assert(!fake_deferred && in_count()==1); // Three real 21 reports allow normal readiness.
 }
 clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(),100);f.gateway.request_rewrite24();deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(200);f.gateway.loop();receive(f.gateway,frame(0x21,1850),300);
  assert(f.gateway.session().status==CommandStatus::CONFIRMED && !f.gateway.session().write_ready(300));
 }
 clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(),100);f.gateway.request_rewrite24();deferred();
  driver->xfer_cb(0,0x81,0,88);time_at(200);f.gateway.loop();time_at(60200);f.gateway.loop();
  assert(f.gateway.session().status==CommandStatus::UNCONFIRMED && in_count()==1 && !fake_deferred);
 }
 clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(),100);f.gateway.request_rewrite24();deferred();
  fake_suspended=true;time_at(200);f.gateway.loop();fake_suspended=false;
  assert(f.gateway.session().status==CommandStatus::DELIVERY_UNKNOWN && !usb::running() && !fake_deferred);
 }
 clean(); {Fixture f(true);auto bad=rewrite_report24();bad.bytes[86]^=1;receive(f.gateway,bad,100);
  f.gateway.request_rewrite24();assert(!fake_deferred);
 }
}
static void test_experimental_k6() {
 for (unsigned guard=0;guard<4;guard++) {
  clean(); {Fixture f(guard!=0);if(guard==1) f.gateway.set_developer_mode(false);
   if(guard==2) f.gateway.enable_zone(5);
   receive(f.gateway,rewrite_report24(),100);if(guard==3)time_at(60101);
   f.gateway.request_experimental_k6(false);assert(!fake_deferred && in_count()==0);
  }
 }
 for(bool restore : {false,true}) {
  clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(),100);
   f.gateway.request_experimental_k6(restore);assert(fake_deferred);
   f.gateway.request_experimental_k6(!restore);assert(!f.gateway.request_ack(0x23));
   deferred();const auto expected=experimental_k6_command(restore);
   assert(std::equal(expected.frame.bytes.begin(),expected.frame.bytes.begin()+88,fake_transfers.back().buffer));
   auto reply=frame();reply.bytes[23]=expected.value&255;reply.bytes[24]=expected.value>>8;seal(reply.bytes.data(),reply.size);
   receive(f.gateway,reply,200);assert(f.gateway.session().status==CommandStatus::USB_PENDING);
   driver->xfer_cb(0,0x81,0,88);time_at(300);f.gateway.loop();
   assert(f.gateway.session().status==CommandStatus::AWAITING_READBACK);
   auto mismatch=reply;mismatch.bytes[23]=restore?0x40:0;mismatch.bytes[24]=restore?0x06:0;seal(mismatch.bytes.data(),mismatch.size);
   receive(f.gateway,mismatch,400);assert(f.gateway.session().pending());
   receive(f.gateway,reply,500);assert(f.gateway.session().status==CommandStatus::CONFIRMED && in_count()==1);
  }
 }
}
static void test_indoor_fan_speed() {
 for(bool aqua : {false,true}) {
  clean(); {Fixture f;f.gateway.set_developer_mode(false);f.gateway.set_model_aqua(aqua);
   ObservedSensor fan;f.gateway.set_secondary_sensor(22,&fan);
   auto report=rewrite_report24();report.bytes[39]=0xf8;report.bytes[40]=0x0c;seal(report.bytes.data(),report.size);
   receive(f.gateway,report,1100);assert(fan.has_state() && std::fabs(fan.state-332.0f)<0.001f);
   report.bytes[39]=0;report.bytes[40]=0;seal(report.bytes.data(),report.size);
   receive(f.gateway,report,2200);assert(fan.has_state() && fan.state==0);
   report.bytes[39]=100;receive(f.gateway,report,3300);assert(fan.state==0);
  }
 }
}
static void test_air_probe_sensors() {
 for(bool aqua : {false,true}) {
  clean(); {Fixture f; f.gateway.set_developer_mode(false); f.gateway.set_model_aqua(aqua);
   ObservedSensor th5,th6,th3,thor; ObservedSensor *sensors[]={&th5,&th6,&th3,&thor};
   for(unsigned i=0;i<4;i++) f.gateway.set_secondary_sensor(23+i,sensors[i]);
   auto report=rewrite_report24(); const unsigned offsets[]={51,53,59,67}; const int16_t values[]={4664,4576,4731,-10};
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
  const char *expected[]={"Initialization","Domestic Hot Water","Air","Standby","Safety Standby","Switching","Unknown (6)","Unknown (255)"};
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
static void test_experimental_k1() {
 auto limits=[](){Frame f{};f.size=sizeof(capture_22);std::copy(capture_22,capture_22+f.size,f.bytes.begin());return f;};
 for (bool from24 : {false,true}) for (bool increase : {false,true}) {
  clean(); {Fixture f(true);receive(f.gateway,limits(),100);receive(f.gateway,frame(0x21,1800),200);
   if(from24)receive(f.gateway,rewrite_report24(1800),300);
   f.gateway.request_experimental_k1(increase);assert(fake_deferred);
   f.gateway.request_experimental_k1(!increase);assert(!f.gateway.request_ack(0x23));
   deferred();Command expected;assert(setpoint_command(0,increase?18.5f:17.5f,expected,16,24));
   assert(std::equal(expected.frame.bytes.begin(),expected.frame.bytes.begin()+88,fake_transfers.back().buffer));
   auto answer=frame(0x21,increase?1850:1750);receive(f.gateway,answer,400);
   assert(f.gateway.session().status==CommandStatus::USB_PENDING);
   driver->xfer_cb(0,0x81,0,88);time_at(500);f.gateway.loop();
   assert(f.gateway.session().status==CommandStatus::AWAITING_READBACK);
   receive(f.gateway,frame(0x21,1800),600);assert(f.gateway.session().pending());
   receive(f.gateway,answer,700);assert(f.gateway.session().status==CommandStatus::CONFIRMED && in_count()==1);
  }
 }
 for(unsigned guard : {4U}) {
  clean(); {Fixture f(guard!=0);if(guard==1)f.gateway.set_developer_mode(false);
   if(guard!=2)receive(f.gateway,limits(),100);
   if(guard!=3)receive(f.gateway,frame(0x21,guard==4?2400:1800),200);
   if(guard!=4)receive(f.gateway,rewrite_report24(),300);
   if(guard==5)time_at(60301);
   f.gateway.request_experimental_k1(true);assert(!fake_deferred && in_count()==0);
  }
 }
 for(uint8_t page : {uint8_t(0x20),uint8_t(0x22),uint8_t(0x23),uint8_t(0x26),uint8_t(0x4a)}) {
  clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(1800),100);
   receive(f.gateway,frame(page),120300);f.gateway.request_experimental_k1(true);
   assert(fake_deferred && f.gateway.session().status==CommandStatus::USB_PENDING);
  }
 }
 clean(); {Fixture f(true);receive(f.gateway,frame(0x20),100);
  f.gateway.request_experimental_k1(true);assert(!fake_deferred && in_count()==0);
 }
 clean(); {Fixture f(false);receive(f.gateway,rewrite_report24(1800),100);receive(f.gateway,frame(0x20),200);
  f.gateway.request_experimental_k1(true);assert(fake_deferred);
 }
 clean(); {Fixture f(true);receive(f.gateway,frame(0x21,1750),100);
  receive(f.gateway,rewrite_report24(1800),200);receive(f.gateway,frame(0x20),300);
  f.gateway.request_experimental_k1(true);assert(fake_deferred);deferred();Command expected;
  assert(setpoint_command(0,18.5f,expected,16,24));
  assert(std::equal(expected.frame.bytes.begin(),expected.frame.bytes.begin()+88,fake_transfers.back().buffer));
 }
 for(bool increase : {false,true}) {
  clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(1800),100);
   assert(f.gateway.session().report_sequence==0);
   f.gateway.request_experimental_k1(increase);assert(fake_deferred);
   deferred();Command expected;assert(setpoint_command(0,increase?18.5f:17.5f,expected,16,24));
   assert(std::equal(expected.frame.bytes.begin(),expected.frame.bytes.begin()+88,fake_transfers.back().buffer));
   driver->xfer_cb(0,0x81,0,88);time_at(200);f.gateway.loop();
   assert(f.gateway.session().status==CommandStatus::AWAITING_READBACK);
   receive(f.gateway,frame(0x21,increase?1850:1750),300);
   assert(f.gateway.session().status==CommandStatus::CONFIRMED && in_count()==1);
  }
 }
 for(bool increase : {false,true}) {
  clean(); {Fixture f(true);receive(f.gateway,rewrite_report24(increase?2400:1600),100);
   f.gateway.request_experimental_k1(increase);assert(!fake_deferred && in_count()==0);
  }
 }
 clean(); {Fixture f(true);receive(f.gateway,limits(),100);receive(f.gateway,frame(0x21,1800),200);
  receive(f.gateway,rewrite_report24(1800),120300);f.gateway.request_experimental_k1(true);
  assert(fake_deferred && f.gateway.session().status==CommandStatus::USB_PENDING);
 }
}
int main(){
 uint8_t n;driver=usbd_app_driver_get_cb(&n);
 test_startup_and_feedback();test_individual_off();test_individual_mode_compatibility();test_spontaneous_navigation_and_expiry();test_indoor_fan_speed();test_air_probe_sensors();test_valve_routing();test_new_diagnostic_sensors();test_rewrite24();test_experimental_k6();test_experimental_k1();test_developer_write_serialization();test_schedule_entities();test_optimistic_controls();test_optimistic_rollback();
 test_fast_write_partial_timeout();
 test_fast_successive_writes_and_status();
 test_diagnostic_classification_and_age_cadence();
 test_direct_21_to_22_and_recovery_blocked_button();
 test_navigation_to_22();
 test_secondary_and_periodic_energy();
 test_write_limits_and_secondary_availability();
 test_ack_event_order_and_cancellation();
 test_framing_after_confirmed_usb_delivery();
 test_captured_write_readbacks();
 test_manual_pong();
 test_direct23_and_ack();
 test_page23_manual();
 test_page22_manual();
 test_navigation();
 test_rx_clock_races();test_no_fan_modes();test_full_reset();test_report21_entities();test_rejections();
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
