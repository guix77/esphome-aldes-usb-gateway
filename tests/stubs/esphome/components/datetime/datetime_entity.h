#pragma once
#include "esphome/components/time/real_time_clock.h"
#include <optional>
namespace esphome::datetime {
class DateTimeCall {public:
 ESPTime value{};
 DateTimeCall()=default;
 DateTimeCall(uint16_t y,uint8_t m,uint8_t d,uint8_t h,uint8_t n,uint8_t sec){value.year=y;value.month=m;value.day_of_month=d;value.hour=h;value.minute=n;value.second=sec;}
 std::optional<uint16_t> get_year() const{return value.year;}
 std::optional<uint8_t> get_month() const{return value.month;}
 std::optional<uint8_t> get_day() const{return value.day_of_month;}
 std::optional<uint8_t> get_hour() const{return value.hour;}
 std::optional<uint8_t> get_minute() const{return value.minute;}
 std::optional<uint8_t> get_second() const{return value.second;}
};
class DateTimeEntity {protected:
 uint16_t year_{};uint8_t month_{},day_{},hour_{},minute_{},second_{};
 virtual void control(const DateTimeCall &)=0;
 public:
 const uint16_t &year=year_;const uint8_t &month=month_,&day=day_,&hour=hour_,&minute=minute_,&second=second_;
 unsigned publications{};bool has_state()const{return year_&&month_&&day_;}
 void publish_state(){publications++;}
};
}
