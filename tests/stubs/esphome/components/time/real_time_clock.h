#pragma once
#include <ctime>
#include <cstdint>
namespace esphome {
struct ESPTime {
 uint16_t year{};uint8_t month{},day_of_month{},hour{},minute{},second{};time_t timestamp{};
 bool is_valid() const { return year >= 2019; }
 void recalc_timestamp_local(){std::tm t{};t.tm_year=year-1900;t.tm_mon=month-1;t.tm_mday=day_of_month;t.tm_hour=hour;t.tm_min=minute;t.tm_sec=second;t.tm_isdst=-1;timestamp=std::mktime(&t);}
 static ESPTime from_epoch_local(time_t t){auto tm=*std::localtime(&t);ESPTime r;r.timestamp=t;r.year=tm.tm_year+1900;r.month=tm.tm_mon+1;r.day_of_month=tm.tm_mday;r.hour=tm.tm_hour;r.minute=tm.tm_min;r.second=tm.tm_sec;return r;}
 static ESPTime from_epoch_utc(time_t t){ESPTime r;r.timestamp=t;return r;}
 size_t strftime(char *b,size_t n,const char *f){auto t=*std::gmtime(&timestamp);return std::strftime(b,n,f,&t);}
};
namespace time {class RealTimeClock { public: bool valid{true}; time_t timestamp{0}; ESPTime now() { ESPTime t; t.year=valid?2026:1970; t.timestamp=timestamp; return t; } };}
}
