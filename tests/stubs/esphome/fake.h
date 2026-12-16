#pragma once
#include "esp_timer.h"
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <map>
#include <cstring>
#define USE_CONTROLLER_REGISTRY 1
#define YESNO(x) ((x) ? "yes" : "no")
inline std::vector<std::string> fake_logs;
inline std::function<void()> fake_log_hook;
template<typename... T> inline void fake_log(const char *, const char *format, T... args) {
  char line[1024];
  if constexpr(sizeof...(T)==0) std::snprintf(line,sizeof(line),"%s",format);
  else std::snprintf(line,sizeof(line),format,args...);
  fake_logs.emplace_back(line);
  if(fake_log_hook) {auto hook=std::move(fake_log_hook);fake_log_hook=nullptr;hook();}
}
#define ESP_LOGW(...) fake_log(__VA_ARGS__)
#define ESP_LOGE(...) fake_log(__VA_ARGS__)
#define ESP_LOGI(...) fake_log(__VA_ARGS__)
#define ESP_LOGD(...) fake_log(__VA_ARGS__)
#define ESP_LOGCONFIG(...) fake_log(__VA_ARGS__)
namespace esphome {
inline std::map<uint32_t,std::vector<uint8_t>> fake_preferences;
inline bool fake_preference_save_ok=true;
class ESPPreferenceObject {
 public:
  explicit ESPPreferenceObject(uint32_t key=0): key_(key) {}
  template<typename T> bool save(const T *value) {
    if (!fake_preference_save_ok) return false;
    const auto *p=reinterpret_cast<const uint8_t *>(value);fake_preferences[key_]={p,p+sizeof(T)};return true;
  }
  template<typename T> bool load(T *value) {
    const auto it=fake_preferences.find(key_);if(it==fake_preferences.end()||it->second.size()!=sizeof(T))return false;
    std::memcpy(value,it->second.data(),sizeof(T));return true;
  }
 private:uint32_t key_;
};
inline uint32_t millis() { return uint32_t(esp_timer_get_time()/1000)+uint32_t(fake_millis_bias); }
namespace setup_priority { constexpr float BUS=1000, DATA=600, AFTER_WIFI=200; }
class Component {
 public:
  virtual ~Component()=default;
  virtual void setup(){};virtual void loop(){};virtual void dump_config(){};virtual void on_shutdown(){};
  virtual float get_setup_priority()const{return 0;}
  void mark_failed(){failed=true;}bool failed{false};
};
template<typename> class LazyCallbackManager;
template<typename... T> class LazyCallbackManager<void(T...)> {
 public:
  void call(T... t){for(auto &f:callbacks)f(t...);}
  template<typename F>void add(F &&f){callbacks.emplace_back(std::forward<F>(f));}
  std::vector<std::function<void(T...)>> callbacks;
};
class EntityBase {
 public: unsigned publications{0}; bool has_state()const{return has_;}void set_has_state(bool b){has_=b;}
  void set_fake_id(uint32_t id){fake_id_=id;}
  template<typename T> ESPPreferenceObject make_entity_preference(uint32_t version) {return ESPPreferenceObject(fake_id_^version);}
 protected: bool has_{false};
  uint32_t fake_id_{0};
};
class ControllerRegistry {
 public:
  template<typename T>static void notify_datetime_update(T*){}
  template<typename T>static void notify_climate_update(T*){}
  template<typename T>static void notify_select_update(T*){}
  template<typename T>static void notify_sensor_update(T*){}
  template<typename T>static void notify_number_update(T*){}
  template<typename T>static void notify_text_sensor_update(T*){}
};
namespace climate {
enum ClimateMode {CLIMATE_MODE_OFF,CLIMATE_MODE_HEAT,CLIMATE_MODE_COOL};
enum ClimateFanMode {CLIMATE_FAN_ON};
constexpr unsigned CLIMATE_SUPPORTS_CURRENT_TEMPERATURE=1;
class ClimateTraits {
 public:
  void set_supported_modes(std::initializer_list<ClimateMode> modes){modes_=modes;}
  bool supports_mode(ClimateMode mode) const {for(auto m:modes_)if(m==mode)return true;return false;}
  void set_supported_fan_modes(std::initializer_list<ClimateFanMode> modes){supports_fan_=modes.size()!=0;}
  bool get_supports_fan_modes()const{return supports_fan_;}
 private: bool supports_fan_{false};std::vector<ClimateMode> modes_;
 public:
  void add_feature_flags(unsigned){};void set_visual_min_temperature(float){};void set_visual_max_temperature(float){}
  float get_visual_target_temperature_step()const{return target_step_;}
  float get_visual_current_temperature_step()const{return current_step_;}
  void set_visual_target_temperature_step(float step){target_step_=step;}
  void set_visual_current_temperature_step(float step){current_step_=step;}
  void set_visual_temperature_step(float step){target_step_=current_step_=step;}
 private: float target_step_{0.1f},current_step_{0.1f};
};
class ClimateCall {
 public:
  std::optional<ClimateMode> get_mode()const{return mode;}
  std::optional<int> get_preset()const{return {};}
  std::string get_custom_preset()const{return {};}
  std::optional<float> get_target_temperature()const{return target;}
  std::optional<ClimateMode> mode;std::optional<float> target;
};
class Climate : public EntityBase {
 public:
  std::optional<ClimateFanMode> fan_mode;
  bool has_custom_fan_mode() const {return custom_fan_;}
  float current_temperature{NAN},target_temperature{NAN};ClimateMode mode{CLIMATE_MODE_OFF};
  void publish_state(){publications++;set_has_state(true);state_callback_.call(*this);}
 protected:
  bool custom_fan_{false};void clear_custom_fan_mode_(){custom_fan_=false;}
  virtual ClimateTraits traits()=0;virtual void control(const ClimateCall &)=0;
  LazyCallbackManager<void(Climate &)> state_callback_;
};
}
namespace select {
class Select : public EntityBase {
 public:
  std::vector<std::string> options;
  std::optional<size_t> index_of(const std::string &s){for(size_t i=0;i<options.size();i++)if(options[i]==s)return i;return {};}
  void publish_state(size_t i){active_index_=i;set_has_state(true);state_callback_.call(i);}
 protected:virtual void control(const std::string &)=0;size_t active_index_{0};LazyCallbackManager<void(size_t)>state_callback_;
};
}
namespace number {
class Number : public EntityBase {
 public: float state{NAN};
  void publish_state(float value){publications++;state=value;set_has_state(true);state_callback_.call(value);}
 protected: virtual void control(float)=0;LazyCallbackManager<void(float)>state_callback_;
};
}
namespace sensor {
class Sensor : public EntityBase {
 public:float state{NAN};void publish_state(float f){publications++;state=f;set_has_state(true);callback_.call(f);}
 protected:LazyCallbackManager<void(float)>callback_;
};
}
namespace text_sensor {
class TextSensor : public EntityBase {
 public:std::string state;void publish_state(const std::string &s){publications++;state=s;set_has_state(true);callback_.call(state);}
 protected:LazyCallbackManager<void(const std::string &)>callback_;
};
}
namespace binary_sensor {
class BinarySensor : public EntityBase {public:bool state{false};void publish_state(bool b){publications++;state=b;set_has_state(true);}void invalidate_state(){set_has_state(false);}};
}
namespace button {class Button : public EntityBase {protected:virtual void press_action()=0;};}
}
