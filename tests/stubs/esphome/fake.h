#pragma once
#include "esp_timer.h"
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#define USE_CONTROLLER_REGISTRY 1
#define YESNO(x) ((x) ? "yes" : "no")
template<typename... T> inline void fake_log(T &&...) {}
#define ESP_LOGW(...) fake_log(__VA_ARGS__)
#define ESP_LOGE(...) fake_log(__VA_ARGS__)
#define ESP_LOGI(...) fake_log(__VA_ARGS__)
#define ESP_LOGD(...) fake_log(__VA_ARGS__)
#define ESP_LOGCONFIG(...) fake_log(__VA_ARGS__)
namespace esphome {
inline uint32_t millis() { return uint32_t(fake_time/1000); }
namespace setup_priority { constexpr float BUS=1000; }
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
 public: bool has_state()const{return has_;}void set_has_state(bool b){has_=b;}
 protected: bool has_{false};
};
class ControllerRegistry {
 public:
  template<typename T>static void notify_climate_update(T*){}
  template<typename T>static void notify_number_update(T*){}
  template<typename T>static void notify_select_update(T*){}
  template<typename T>static void notify_sensor_update(T*){}
  template<typename T>static void notify_text_sensor_update(T*){}
};
namespace climate {
enum ClimateMode {CLIMATE_MODE_OFF,CLIMATE_MODE_HEAT,CLIMATE_MODE_COOL};
constexpr unsigned CLIMATE_SUPPORTS_CURRENT_TEMPERATURE=1;
class ClimateTraits {
 public:
  void set_supported_modes(std::initializer_list<ClimateMode>){}
  void add_feature_flags(unsigned){};void set_visual_min_temperature(float){};void set_visual_max_temperature(float){};void set_visual_temperature_step(float){}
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
  float current_temperature{NAN},target_temperature{NAN};ClimateMode mode{CLIMATE_MODE_OFF};
  void publish_state(){set_has_state(true);state_callback_.call(*this);}
 protected:
  virtual ClimateTraits traits()=0;virtual void control(const ClimateCall &)=0;
  LazyCallbackManager<void(Climate &)> state_callback_;
};
}
namespace number {
class Number : public EntityBase {
 public: float state{NAN};void publish_state(float v){state=v;set_has_state(true);state_callback_.call(v);}
 protected:virtual void control(float)=0;LazyCallbackManager<void(float)>state_callback_;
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
namespace sensor {
class Sensor : public EntityBase {
 public:float state{NAN};void publish_state(float f){state=f;set_has_state(true);callback_.call(f);}
 protected:LazyCallbackManager<void(float)>callback_;
};
}
namespace text_sensor {
class TextSensor : public EntityBase {
 public:std::string state;void publish_state(const std::string &s){state=s;set_has_state(true);callback_.call(state);}
 protected:LazyCallbackManager<void(const std::string &)>callback_;
};
}
namespace binary_sensor {
class BinarySensor : public EntityBase {public:bool state{false};void publish_state(bool b){state=b;set_has_state(true);}};
}
namespace button {class Button : public EntityBase {protected:virtual void press_action()=0;};}
}
