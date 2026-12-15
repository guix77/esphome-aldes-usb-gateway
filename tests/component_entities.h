// SPDX-License-Identifier: Apache-2.0
// Existing entity regressions retained on the UART fixture.
static uint32_t fat(unsigned y,unsigned m,unsigned d,unsigned h,unsigned min,unsigned sec){return ((y-1980)<<25)|(m<<21)|(d<<16)|(h<<11)|(min<<5)|(sec/2);}

static Frame report22() {
 auto f=frame(0x22); f.size=112; f.bytes[2]=112; f.bytes[39]=0; f.bytes[110]=0xFE; seal(f.bytes.data(),f.size); return f;
}

static Frame report24(uint16_t k1=1850) {
 Frame f{};f.size=sizeof(capture_24);std::copy(capture_24,capture_24+f.size,f.bytes.begin());
 f.bytes[5]=k1&255;f.bytes[6]=k1>>8;seal(f.bytes.data(),f.size);return f;
}

static void test_report21_entities(){
 reset_storage();{
  Fixture f;ObservedTextSensor clock,departure,return_date;esphome::sensor::Sensor level;ModeSelect ecs;esphome::time::RealTimeClock source;
  ecs.options={"Off","On","Boost"};f.g.set_ecs_mode(&ecs);f.g.set_ecs_level(&level);
  f.g.set_vacation_departure(&departure);f.g.set_vacation_return(&return_date);f.g.set_time_source(&source);f.g.set_pac_clock(&clock);
  auto report=frame();auto stamp=fat(2026,11,26,12,34,56);
  for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  auto depart=fat(2026,7,10,12,0,0),ret=fat(2026,11,26,12,0,0);
  for(unsigned i=0;i<4;i++){report.bytes[5+i]=depart>>(8*i);report.bytes[9+i]=ret>>(8*i);}
  report.bytes[82]=2;report.bytes[73]=24;seal(report.bytes.data(),report.size);
  source.valid=false;f.rx(report,50);
  assert(!clock.has_state() && !departure.has_state() && !return_date.has_state());
  source.valid=true;
  setenv("TZ","UTC0",1);tzset();f.rx(report,1100);
  assert(departure.state=="2026-07-10T12:00:00Z" && return_date.state=="2026-11-26T12:00:00Z");
  assert(clock.state=="2026-11-26T12:34:56Z" && level.state==1 && ecs.has_state());
  const auto clock_count=clock.publications,climate_count=f.zone.publications,departure_count=departure.publications;
  f.rx(report,2200);assert(clock.publications==clock_count && f.zone.publications==climate_count && departure.publications==departure_count);
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);tzset();f.rx(report,3300);
  assert(clock.state=="2026-11-26T11:34:56Z");
  assert(departure.state=="2026-07-10T10:00:00Z" && return_date.state=="2026-11-26T11:00:00Z");
  stamp=fat(2026,7,1,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);f.rx(report,4400);assert(clock.state=="2026-07-01T10:00:00Z");
  stamp=fat(2026,3,29,2,30,0);for(unsigned i=0;i<4;i++)report.bytes[77+i]=stamp>>(8*i);
  seal(report.bytes.data(),report.size);f.rx(report,5500);assert(clock.has_state() && clock.state=="2026-07-01T10:00:00Z");
  const auto invalid_date=fat(2025,2,29,12,0,0);for(unsigned i=0;i<4;i++)report.bytes[5+i]=invalid_date>>(8*i);
  report.bytes[82]=3;report.bytes[73]=101;for(unsigned i=77;i<81;i++)report.bytes[i]=0;
  seal(report.bytes.data(),report.size);f.rx(report,6600);
  assert(clock.has_state() && ecs.has_state() && level.has_state() && departure.has_state() && return_date.has_state() && f.available.state);
  for(unsigned i=5;i<13;i++)report.bytes[i]=0;seal(report.bytes.data(),report.size);
  f.rx(report,7700);assert(!departure.has_state() && !return_date.has_state());
  time_at(69000);f.g.loop();assert(clock.has_state() && !departure.has_state() && !return_date.has_state() && !f.available.state);
  setenv("TZ","UTC0",1);tzset();
 }
 reset_storage();
}

static void test_ecs_level() {
 reset_storage(); {
  Fixture f;esphome::sensor::Sensor level;f.g.set_model_aqua(true);f.g.set_ecs_level(&level);
  auto report=frame();
  auto observe=[&](uint8_t raw) {
   report.bytes[73]=raw;seal(report.bytes.data(),report.size);
   f.rx(report,uint32_t(fake_time/1000)+1100);
   assert(f.g.session().report.ecs_level==raw); // Protocol observations stay raw.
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
  f.rx(frame(0x20),uint32_t(fake_time/1000)+1100);
  time_at(uint32_t(fake_time/1000)+100001);f.g.loop();
  assert(level.has_state() && level.state==1 && level.publications==count+1 && !f.available.state);
 }
}

static void test_zone_temperature_steps(){
 for(bool aqua:{false,true}) for(bool developer:{false,true}) {
  reset_storage();Fixture f(false,developer);f.g.set_model_aqua(aqua);
  for(uint8_t zone=0;zone<6;zone++) {
   Zone climate;climate.set_parent(&f.g,zone);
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
 reset_storage();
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

static void test_raw_report_sensors() {
 for(bool aqua:{false,true}) {
  reset_storage();Fixture f;f.g.set_model_aqua(aqua);
  esphome::sensor::Sensor system,parameter,byte,word,tail,technical;
  f.g.set_raw_sensor(0,0x20,7,2,&system);
  f.g.set_secondary_sensor(42,&parameter);
  f.g.set_raw_sensor(2,0x21,74,1,&byte);
  f.g.set_raw_sensor(3,0x21,84,2,&word);
  f.g.set_raw_sensor(4,0x21,87,1,&tail);
  f.g.set_raw_sensor(5,0x24,65,2,&technical);
  auto info=frame(0x20);info.bytes[7]=0xFF;info.bytes[8]=0xFF;seal(info.bytes.data(),info.size);
  f.rx(info,1100);assert(system.has_state() && system.state==65535);
  auto limits=report22();limits.bytes[39]=200;limits.bytes[40]=0;seal(limits.bytes.data(),limits.size);
  f.rx(limits,2200);assert(parameter.has_state() && parameter.state==200 && system.state==65535);
  auto normal=frame();normal.bytes[74]=255;normal.bytes[75]=0x5A;normal.bytes[84]=0xFF;normal.bytes[85]=0xFF;
  normal.bytes[86]=12;normal.bytes[87]=0;seal(normal.bytes.data(),normal.size);
  f.rx(normal,3300);
  assert(byte.has_state() && byte.state==255 && word.state==65535 && tail.has_state() && tail.state==0);
  auto probes=report24();probes.bytes[65]=0x60;probes.bytes[66]=0xF0;seal(probes.bytes.data(),probes.size);
  f.rx(probes,4400);
  assert(technical.has_state() && technical.state==61536); // Raw marker is not a physical -40 C.
  assert(byte.has_state() && word.has_state() && tail.has_state());
  assert(system.has_state() && parameter.has_state());
  time_at(64401);f.g.loop();assert(technical.has_state());
  f.rx(probes,65000);assert(technical.has_state());
  auto corrupt=normal;corrupt.bytes[87]=99; // Invalid checksum must not publish the new byte.
  f.rx(corrupt,66000);assert(tail.has_state() && technical.has_state());
  f.rx(normal,67100);assert(tail.has_state() && tail.state==0 && technical.has_state());
  normal.bytes[0]=0xFA;normal.bytes[87]=42;seal(normal.bytes.data(),normal.size);
  f.rx(normal,68200);assert(tail.has_state()); // Wrong report-21 signature.
  assert(system.has_state() && parameter.has_state() && f.port.writes.empty() && f.port.writes.size()==0);
 }
}

static void test_indoor_fan_speed() {
 for(bool aqua : {false,true}) {
  reset_storage(); {Fixture f;f.g.set_developer_mode(false);f.g.set_model_aqua(aqua);
   esphome::sensor::Sensor fan;f.g.set_secondary_sensor(22,&fan);
   auto report=report24();report.bytes[39]=0xf8;report.bytes[40]=0x0c;seal(report.bytes.data(),report.size);
   f.rx(report,1100);assert(fan.has_state() && std::fabs(fan.state-332.0f)<0.001f);
   report.bytes[39]=0;report.bytes[40]=0;seal(report.bytes.data(),report.size);
   f.rx(report,2200);assert(fan.has_state() && fan.state==0);
   report.bytes[39]=100;f.rx(report,3300);assert(fan.state==0 && fan.has_state());
  }
 }
}

static void test_compressor_frequencies() {
 for(bool aqua : {false,true}) {
  reset_storage(); {Fixture f;f.g.set_model_aqua(aqua);
   esphome::sensor::Sensor target,actual,top,bottom,fan;
   f.g.set_secondary_sensor(27,&target);f.g.set_secondary_sensor(28,&actual);
   f.g.set_secondary_sensor(7,&top);f.g.set_secondary_sensor(8,&bottom);
   f.g.set_secondary_sensor(22,&fan);
   // Nonzero full-width values from the AquaAIR 7 December capture.
   auto r=report24();const unsigned offsets[]={39,41,43,47,49};const uint16_t values[]={4422,538,402,4329,1673};
   for(unsigned i=0;i<5;i++){r.bytes[offsets[i]]=values[i]&255;r.bytes[offsets[i]+1]=values[i]>>8;}
   seal(r.bytes.data(),r.size);f.rx(r,1100);
   assert(target.has_state() && std::fabs(target.state-53.8f)<0.001f);
   assert(actual.has_state() && std::fabs(actual.state-40.2f)<0.001f);
   assert(fan.has_state() && std::fabs(fan.state-442.2f)<0.001f);
   if(aqua){assert(std::fabs(top.state-43.29f)<0.001f && std::fabs(bottom.state-16.73f)<0.001f);}
   else assert(!top.has_state() && !bottom.has_state());
   r.bytes[41]=r.bytes[42]=r.bytes[43]=r.bytes[44]=0;seal(r.bytes.data(),r.size);
   f.rx(r,2200);assert(target.has_state() && target.state==0 && actual.has_state() && actual.state==0);
   r.bytes[41]=1;f.rx(r,3300);assert(target.has_state() && actual.has_state());
   seal(r.bytes.data(),r.size);f.rx(r,4400);assert(target.has_state() && actual.has_state());
   time_at(64401);f.g.loop();assert(target.has_state() && actual.has_state());
   f.rx(r,65000);f.rx(frame(),66100);assert(target.has_state() && actual.has_state());
  }
 }
}

static void test_shared_probe_sensors() {
 for(bool aqua : {false,true}) {
  reset_storage(); {Fixture f; f.g.set_developer_mode(false); f.g.set_model_aqua(aqua);
   esphome::sensor::Sensor th5,th6,th3,thor,th4,hp,pressure,raw75; esphome::sensor::Sensor *sensors[]={&th5,&th6,&th3,&thor};
   f.g.set_secondary_sensor(29,&th4);f.g.set_secondary_sensor(11,&hp);f.g.set_secondary_sensor(30,&pressure);
   f.g.set_raw_sensor(32,0x24,75,2,&raw75);
   for(unsigned i=0;i<4;i++) f.g.set_secondary_sensor(23+i,sensors[i]);
   auto report=report24(); const unsigned offsets[]={51,53,59,67}; const int16_t values[]={4664,4576,4731,-10};
   for(unsigned i=0;i<4;i++){report.bytes[offsets[i]]=uint16_t(values[i])&255;report.bytes[offsets[i]+1]=uint16_t(values[i])>>8;}
   // Synthetic distinct values verify signed temperature/pressure and unsigned raw 75.
   const unsigned extra_offsets[]={57,61,63,75};const uint16_t extra_values[]={2791,uint16_t(-2705),40000,61536};
   for(unsigned i=0;i<4;i++){report.bytes[extra_offsets[i]]=extra_values[i]&255;report.bytes[extra_offsets[i]+1]=extra_values[i]>>8;}
   seal(report.bytes.data(),report.size);f.rx(report,1100);
   for(unsigned i=0;i<4;i++) assert(sensors[i]->has_state() && std::fabs(sensors[i]->state-values[i]/100.0f)<0.001f);
   assert(raw75.has_state() && raw75.state==61536);
   if(aqua) assert(std::fabs(th4.state-27.91f)<0.001f && std::fabs(hp.state+27.05f)<0.001f && std::fabs(pressure.state+255.36f)<0.001f);
   else assert(!th4.has_state() && !hp.has_state() && !pressure.has_state());
   report.bytes[51]=0x60;report.bytes[52]=0xf0;seal(report.bytes.data(),report.size);f.rx(report,2200);assert(th5.has_state() && std::fabs(th5.state-46.64f)<0.001f);
  }
 }
}

static void test_aquaair_valves_and_pressure() {
 const float pressures[]={-0.76f,-0.22f,0.28f,1.58f,9.66f,10.02f};
 const unsigned angles[][4]={{90,45,90,45},{90,45,90,45},{90,45,90,45},{90,90,90,53},{0,0,69,69},{0,0,0,0}};
 for(bool aqua : {false,true}) {
  reset_storage(); {esphome::sensor::Sensor valves[4],raw[4],pressure,raw_pressure;
   Fixture f;f.g.set_model_aqua(aqua);
   for(unsigned i=0;i<4;i++) {
    f.g.set_secondary_sensor(81+i,&valves[i]);
    if(!aqua)f.g.set_raw_sensor(i,0x24,29+2*i,2,&raw[i]);
   }
   f.g.set_secondary_sensor(30,&pressure);
   if(!aqua)f.g.set_raw_sensor(4,0x24,63,2,&raw_pressure);
   Frame r{};r.size=87;
   for(unsigned n=0;n<6;n++) {
    std::copy_n(aquaair_ecs_captures[n],87,r.bytes.begin());f.rx(r,1100+n*1100);
    for(unsigned i=0;i<4;i++) {
     assert(valves[i].has_state()==aqua);
     if(aqua)assert(valves[i].state==angles[n][i]);
     else assert(raw[i].has_state() && raw[i].state==angles[n][i]);
    }
    if(aqua)assert(pressure.has_state() && std::fabs(pressure.state-pressures[n])<0.001f);
    else assert(!pressure.has_state() && raw_pressure.state==le16(r.bytes.data()+63));
   }
   const auto publications=valves[0].publications;
   f.rx(r,7700);assert(valves[0].publications==publications);
   time_at(67701);f.g.loop();
   for(unsigned i=0;i<4;i++)assert(valves[i].has_state()==aqua && raw[i].has_state()!=aqua);
   assert(pressure.has_state()==aqua);
   f.rx(r,69000);f.rx(frame(),70100);
   for(unsigned i=0;i<4;i++)assert(valves[i].has_state()==aqua && raw[i].has_state()!=aqua);
   f.rx(r,71200);r.bytes[86]^=1;f.rx(r,72300);
   for(unsigned i=0;i<4;i++)assert(valves[i].has_state()==aqua && raw[i].has_state()!=aqua);
   assert(pressure.has_state()==aqua && f.port.writes.empty() && f.port.writes.size()==0);
  }
 }
}

static void test_dhw_heating() {
 for(bool aqua : {false,true}) {
  reset_storage();Fixture f;f.g.set_model_aqua(aqua);
  esphome::binary_sensor::BinarySensor heating;f.g.set_dhw_heating(&heating);
  Frame r{};r.size=87;std::copy_n(aquaair_ecs_captures[0],87,r.bytes.begin());
  uint32_t at=100;
  auto sample=[&](uint16_t code,uint16_t hz,uint16_t actual1,uint16_t actual2) {
   const unsigned offsets[]={27,43,33,35};const uint16_t values[]={code,hz,actual1,actual2};
   for(unsigned i=0;i<4;i++){r.bytes[offsets[i]]=values[i]&255;r.bytes[offsets[i]+1]=values[i]>>8;}
   seal(r.bytes.data(),r.size);f.rx(r,at+=100);
  };
  assert(!heating.has_state());
  sample(5,1,90,90);assert(heating.has_state()==aqua);if(aqua)assert(heating.state);
  // Code alone, compressor target and valve targets must not establish heating.
  for(const auto &v : std::array<std::array<uint16_t,4>,6>{{
      {{5,0,90,90}},{{0,450,90,90}},{{6,450,90,90}},{{7,450,90,90}},
      {{5,450,89,90}},{{5,450,90,89}}}}) {
   sample(v[0],v[1],v[2],v[3]);assert(heating.has_state()==aqua);if(aqua)assert(!heating.state);
  }
  // Successive incomplete conditions cannot combine into a positive observation.
  sample(5,0,90,90);sample(0,450,90,90);if(aqua)assert(!heating.state);
  sample(5,450,90,90);if(aqua)assert(heating.state);
  r.bytes[27]=0;r.bytes[86]^=1;f.rx(r,at+=100);if(aqua)assert(heating.state); // Bad checksum ignored.
  time_at(at+FRESH_MS+1);f.g.loop();assert(!heating.has_state());
  at+=FRESH_MS+100;sample(5,450,90,90);assert(heating.has_state()==aqua);
  f.rx(frame(),at+=100);assert(!heating.has_state());
  sample(5,450,90,90);assert(heating.has_state()==aqua);
  f.g.set_link_available(false);f.g.loop();assert(!heating.has_state());
  f.g.set_link_available(true);f.g.loop();assert(!heating.has_state());
  sample(5,450,90,90);assert(heating.has_state()==aqua);
  f.g.seed_return(2200,2300);sample(5,450,90,90);assert(!heating.has_state());
 }
}

static void test_household_composition() {
 reset_storage(); {
  Fixture f;f.g.set_model_aqua(true);esphome::text_sensor::TextSensor household;
  f.g.set_household_composition(&household);
  // Verbatim second sequence from research/captures/household-composition-2026-12-15.json.
  const uint8_t captures[][90]={
   {0xFF,0xFD,0x5A,0xFF,0x21,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xD0,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x6C,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xC3,0x07,0x85,0x07,0xEF,0x06,0x6C,0x07,0x85,0x07,0x85,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x32,0x00,0x00,0x00,0x55,0x36,0x8F,0x5D,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0xFE,0xC2},
   {0xFF,0xFD,0x5A,0xFF,0x21,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xD0,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x6C,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xC3,0x07,0x85,0x07,0xEF,0x06,0x6C,0x07,0x85,0x07,0x85,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x32,0x00,0x00,0x00,0x61,0x36,0x8F,0x5D,0x01,0x00,0x01,0x00,0x00,0x00,0x00,0xFE,0xB5},
   {0xFF,0xFD,0x5A,0xFF,0x21,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xD0,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x6C,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xC3,0x07,0x85,0x07,0xEF,0x06,0x6C,0x07,0x85,0x07,0x85,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x32,0x00,0x00,0x00,0x6B,0x36,0x8F,0x5D,0x01,0x00,0x02,0x00,0x00,0x00,0x00,0xFE,0xAA},
   {0xFF,0xFD,0x5A,0xFF,0x21,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xD0,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x6C,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xC3,0x07,0x85,0x07,0xEF,0x06,0x6C,0x07,0x85,0x07,0x85,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x32,0x00,0x00,0x00,0x75,0x36,0x8F,0x5D,0x01,0x00,0x03,0x00,0x00,0x00,0x00,0xFE,0x9F},
   {0xFF,0xFD,0x5A,0xFF,0x21,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xD0,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x6C,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xC3,0x07,0x85,0x07,0xEF,0x06,0x6C,0x07,0x85,0x07,0x85,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x32,0x00,0x00,0x00,0x81,0x36,0x8F,0x5D,0x01,0x00,0x04,0x00,0x00,0x00,0x00,0xFE,0x92},
   {0xFF,0xFD,0x5A,0xFF,0x21,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xD0,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x6C,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xC3,0x07,0x85,0x07,0xEF,0x06,0x6C,0x07,0x85,0x07,0x85,0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x32,0x00,0x00,0x00,0x8B,0x36,0x8F,0x5D,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0xFE,0x8C},
  };
  const char *expected[]={"2","3","4","5","5+","2"};
  for(unsigned i=0;i<6;i++) {
   Frame r{};r.size=90;std::copy_n(captures[i],90,r.bytes.begin());
   f.rx(r,1100+i*1100);assert(household.state==expected[i]);
  }
 }
 for(bool aqua : {false,true}) {
  reset_storage();Fixture f;f.g.set_developer_mode(false);f.g.set_model_aqua(aqua);
  esphome::text_sensor::TextSensor household;f.g.set_household_composition(&household);
  assert(!household.has_state());
  const char *labels[]={"2","3","4","5","5+"};
  for(unsigned i=0;i<5;i++) {
   auto r=frame();r.bytes[83]=i;seal(r.bytes.data(),r.size);f.rx(r,1100+i*1100);
   assert(aqua ? household.state==labels[i] : !household.has_state());
  }
  auto count=household.publications;
  for(unsigned value : {4,5,255}) {
   auto r=frame();r.bytes[83]=value;seal(r.bytes.data(),r.size);f.rx(r,6600+value*100);
  }
  auto bad=frame();bad.bytes[83]=0;bad.bytes[89]^=1;f.rx(bad,33000);
  f.rx(frame(0x20),35000);f.g.set_link_available(false);time_at(100101);f.g.loop();
  assert(household.publications==count);
  assert(aqua ? household.state=="5+" : !household.has_state());
 }
}

static void test_unknown_86() {
 reset_storage(); {
  esphome::sensor::Sensor raw;Fixture f;f.g.set_unknown_86(&raw);assert(!raw.has_state());
  const uint8_t values[]={0,9,10,11,128,255};
  for(unsigned i=0;i<6;i++) {
   auto r=frame();r.bytes[85]=0xA5;r.bytes[86]=values[i];r.bytes[87]=0x5A;seal(r.bytes.data(),r.size);
   f.rx(r,1100+i*1100);
   assert(raw.has_state() && raw.state==values[i] && f.g.session().report.unknown_86==values[i]);
  }
  const auto count=raw.publications;
  auto r=frame(0x21,2350);r.bytes[81]=2;r.bytes[86]=255;seal(r.bytes.data(),r.size);f.rx(r,7700);
  assert(raw.state==255 && raw.publications==count); // No interpretation from mode/target changes.
 }
 for(unsigned loss=0;loss<4;loss++) {
  reset_storage();esphome::sensor::Sensor raw;Fixture f;f.g.set_unknown_86(&raw);f.stable();assert(raw.has_state());
  if(loss==0)f.rx(frame(0x20),41200);
  else if(loss==1){time_at(100101);f.g.loop();}
  else if(loss==2){f.g.set_link_available(false);time_at(41200);f.g.loop();}
  else {auto bad=frame();bad.bytes[89]^=1;f.rx(bad,41200);}
  assert(raw.has_state());
 }
 reset_storage(); {
  esphome::sensor::Sensor raw;Fixture f;f.g.set_unknown_86(&raw);f.stable();
  f.g.set_energy_poll_interval(3600000);time_at(41100);f.g.loop();complete_poll_tx(f,44000);
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  f.rx(energy,44500);assert(f.zone.has_state() && raw.has_state()); // Native measurement retention.
 }
}

static void test_unknown_words() {
 reset_storage(); {Fixture f; esphome::sensor::Sensor sensors[8];
  for (unsigned i=0;i<8;i++) f.g.set_unknown_word(i,&sensors[i]);
  auto r=frame(); const unsigned offsets[]={25,27,29,31,65,67,69,71};
  const uint16_t words[]={0,65535,32768,4660,1,65280,255,43981};
  for (unsigned i=0;i<8;i++) {r.bytes[offsets[i]]=words[i]&255;r.bytes[offsets[i]+1]=words[i]>>8;}
  seal(r.bytes.data(),r.size);f.rx(r,1100);
  for (unsigned i=0;i<8;i++) assert(sensors[i].has_state() && sensors[i].state==words[i]);
  auto bad=r;bad.bytes[25]^=1;f.rx(bad,2200);
  for (unsigned i=0;i<8;i++) assert(sensors[i].has_state() && sensors[i].state==words[i]);
 }
}

static void test_heating_setback() {
 reset_storage(); {
  esphome::sensor::Sensor setback;Fixture f;f.g.set_developer_mode(false);f.g.set_heating_setback(&setback);
  auto r=frame();f.rx(r,1100);assert(setback.has_state() && setback.state==0);
  r.bytes[81]=2;seal(r.bytes.data(),r.size);f.rx(r,2200);
  assert(setback.state==0); // Eco alone must not synthesize the setback.
  r.bytes[75]=0xC8;seal(r.bytes.data(),r.size);f.rx(r,3300);
  assert(setback.state==2 && f.zone.target_temperature==22 && f.g.session().report.setpoints[0]==2200);
  r.bytes[81]=1;seal(r.bytes.data(),r.size);f.rx(r,4400);
  assert(setback.state==2 && f.zone.target_temperature==22); // One-report lag back to Comfort.
  r.bytes[75]=0;seal(r.bytes.data(),r.size);f.rx(r,5500);assert(setback.state==0);
  for(uint16_t raw:{uint16_t(0x1234),uint16_t(0xFFFF)}) {
   r.bytes[75]=raw&255;r.bytes[76]=raw>>8;seal(r.bytes.data(),r.size);f.rx(r,uint32_t(fake_time/1000)+1100);
   assert(f.g.session().report.heating_setback==raw);
   assert(std::fabs(setback.state-raw/100.0f)<0.0001f); // Unsigned LE16, no guessed sentinel/clamp.
   assert(f.zone.target_temperature==22);
  }
 }
 for(unsigned loss=0;loss<4;loss++) {
  reset_storage();esphome::sensor::Sensor setback;Fixture f;f.g.set_heating_setback(&setback);f.stable();assert(setback.has_state());
  if(loss==0)f.rx(frame(0x20),41200);
  else if(loss==1){time_at(100101);f.g.loop();}
  else if(loss==2){f.g.set_link_available(false);time_at(41200);f.g.loop();}
  else {auto bad=frame();bad.bytes[89]^=1;f.rx(bad,41200);}
  assert(setback.has_state());
 }
 // A healthy energy cycle also retains this real P21 measurement.
 reset_storage(); {
  esphome::sensor::Sensor setback;Fixture f;f.g.set_heating_setback(&setback);f.stable();
  f.g.set_energy_poll_interval(3600000);time_at(41100);f.g.loop();complete_poll_tx(f,44000);
  Frame energy{};energy.size=sizeof(capture_26);std::copy(capture_26,capture_26+energy.size,energy.bytes.begin());
  f.rx(energy,44500);assert(f.zone.has_state() && setback.has_state());
 }
}

static void test_installation_id() {
 for(bool aqua:{false,true}) {
  reset_storage();Fixture f;esphome::text_sensor::TextSensor identity;
  f.g.set_model_aqua(aqua);f.g.set_installation_id(&identity);
  assert(!identity.has_state());
  auto p22=report22();
  auto assign=[&](uint32_t value) {
   for(unsigned i=0;i<4;i++)p22.bytes[5+i]=uint8_t(value>>(8*i));
   seal(p22.bytes.data(),p22.size);
  };
  // Synthetic identifiers verify all 32 bits without retaining a real installation ID.
  for(uint32_t value:{0U,0x01000001U,0x12345678U,UINT32_MAX}) {
   assign(value);f.rx(p22,uint32_t(fake_time/1000)+1100);
   assert(identity.has_state() && identity.state==std::to_string(value));
   const auto count=identity.publications;
   f.rx(p22,uint32_t(fake_time/1000)+1100);assert(identity.publications==count);
  }
  const auto count=identity.publications;
  assign(42);p22.bytes[111]^=1;f.rx(p22,uint32_t(fake_time/1000)+1100);
  assert(identity.state=="4294967295" && identity.publications==count);
  auto short_frame=p22;short_frame.size--;seal(short_frame.bytes.data(),short_frame.size);
  f.rx(short_frame,uint32_t(fake_time/1000)+1100);
  f.rx(frame(),uint32_t(fake_time/1000)+1100);
  time_at(uint32_t(fake_time/1000)+61001);f.g.loop();
  f.g.on_shutdown();
  assert(identity.has_state() && identity.state=="4294967295" && identity.publications==count);
  assert(f.port.writes.empty() && f.port.writes.size()==0 && !fake_nvs_durable.count("installation_id"));
 }
}
