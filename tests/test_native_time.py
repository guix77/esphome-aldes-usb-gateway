"""Exercise the installed ESPHome time implementation, not libc-based test doubles."""
from pathlib import Path
import os
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SOURCE = Path(os.environ.get('ESPHOME_SOURCE', '/esphome/esphome'))
OUT = ROOT/'build/native-time'
for name in ('core/time.cpp','core/time.h','components/time/posix_tz.cpp','components/time/posix_tz.h'):
    target = OUT/'esphome'/name
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(SOURCE/name,target)
# time.cpp's helpers include is unused by its conversion routines. No platform I/O.
(OUT/'esphome/core/helpers.h').write_text('#pragma once\n')
(OUT/'esphome/core/defines.h').write_text('#define USE_TIME_TIMEZONE\n')
test=OUT/'test.cpp'
test.write_text(r'''
#include "esphome/core/time.h"
#include "vacation_time.h"
#include "esphome/components/time/posix_tz.h"
#include <cassert>
#include <iostream>
using namespace esphome;
ESPTime calendar(int month,int day,int hour,int minute=0) {
 ESPTime t{};t.year=2026;t.month=month;t.day_of_month=day;t.hour=hour;t.minute=minute;
 t.recalc_timestamp_local();return t;
}
int main(){
 time::ParsedTimezone utc{};time::set_global_tz(utc);
 auto t=calendar(7,10,12);assert(ESPTime::from_epoch_utc(t.timestamp).hour==12);
 time::ParsedTimezone paris{};paris.std_offset_seconds=-3600;paris.dst_offset_seconds=-7200;
 paris.dst_start={7200,0,time::DSTRuleType::MONTH_WEEK_DAY,3,5,0};
 paris.dst_end={10800,0,time::DSTRuleType::MONTH_WEEK_DAY,10,5,0};
 time::set_global_tz(paris);
 t=calendar(7,10,12);assert(ESPTime::from_epoch_utc(t.timestamp).hour==10);
 t=calendar(11,26,12);assert(ESPTime::from_epoch_utc(t.timestamp).hour==11);
 t=calendar(3,29,2,30);auto roundtrip=ESPTime::from_epoch_local(t.timestamp);
 assert(roundtrip.hour!=2); // adapter rejects the nonexistent local time
 t=calendar(10,25,2,30);assert(ESPTime::from_epoch_utc(t.timestamp).hour==1); // standard time
 t=calendar(3,29,1,30);assert(ESPTime::from_epoch_utc(t.timestamp).hour==0);
 t=calendar(3,29,3,30);assert(ESPTime::from_epoch_utc(t.timestamp).hour==1);
 time_t instant{};
 assert(aldes_usb::vacation_local_epoch({2026,12,26,10,0,0},instant));
 assert(ESPTime::from_epoch_utc(instant).hour==9);
 assert(aldes_usb::vacation_local_epoch({2026,12,29,10,0,0},instant));
 assert(ESPTime::from_epoch_utc(instant).hour==9);
 assert(!aldes_usb::vacation_local_epoch({2026,3,29,2,30,0},instant));
 assert(!aldes_usb::vacation_local_epoch({2026,10,25,2,30,0},instant));
 time::set_global_tz(utc);t=calendar(11,26,12);
 assert(ESPTime::from_epoch_utc(t.timestamp).hour==12); // subsequent HA timezone sync
 std::cout<<"PASS: actual ESPHome calendar conversion, UTC, winter/summer, DST gap/fold, runtime timezone replacement\n";
}
''')
subprocess.run([os.environ.get('CXX','c++'),'-std=c++20','-I',str(OUT),'-I',str(ROOT/'components/aldes_usb'),str(test),str(OUT/'esphome/core/time.cpp'),str(OUT/'esphome/components/time/posix_tz.cpp'),'-o',str(OUT/'test')],check=True)
subprocess.run([str(OUT/'test')],check=True)
# Native HA timezone override must remain conditional on omitting the YAML timezone.
assert 'if CONF_TIMEZONE not in config' in (SOURCE/'components/homeassistant/time/__init__.py').read_text()
connection=(SOURCE/'components/api/api_connection.cpp').read_text()
assert 'USE_HOMEASSISTANT_TIMEZONE' in connection and 'time::set_global_tz(tz)' in connection
print('PASS: native dynamic/explicit timezone integration guards')
