#pragma once
#include "protocol.h"
#include "esphome/core/time.h"
namespace esphome::aldes_usb {
inline bool vacation_local_epoch(const protocol::FatDateTime &d, time_t &epoch) {
  ESPTime local{};local.year=d.year;local.month=d.month;local.day_of_month=d.day;
  local.hour=d.hour;local.minute=d.minute;local.second=d.second;
  local.recalc_timestamp_local();
  auto same=[&](time_t candidate) {
    const auto t=ESPTime::from_epoch_local(candidate);
    return t.year==d.year && t.month==d.month && t.day_of_month==d.day &&
      t.hour==d.hour && t.minute==d.minute && t.second==d.second;
  };
  if(!same(local.timestamp)) return false;
  for(int delta=60;delta<=10800;delta+=60)
    if(same(local.timestamp-delta) || same(local.timestamp+delta)) return false;
  epoch=local.timestamp;return true;
}
}
