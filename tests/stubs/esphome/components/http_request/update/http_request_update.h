#pragma once
#include "esphome/fake.h"
namespace esphome {
namespace ota {
enum OTAState { OTA_IN_PROGRESS, OTA_ERROR, OTA_ABORT, OTA_COMPLETED };
class OTAStateListener {public: virtual void on_ota_state(OTAState,float,uint8_t)=0;};
}
namespace update {
enum UpdateState {UPDATE_STATE_UNKNOWN,UPDATE_STATE_NO_UPDATE,UPDATE_STATE_AVAILABLE,UPDATE_STATE_INSTALLING};
struct UpdateInfo {std::string latest_version,firmware_url;};
class UpdateEntity {
 public:
 const UpdateInfo &update_info=update_info_;
 const UpdateState &state=state_;
 virtual void perform(bool)=0;virtual void check()=0;
 void publish_state(){callbacks.call();}
 template<typename F>void add_on_state_callback(F &&f){callbacks.add(std::forward<F>(f));}
 protected: UpdateState state_{UPDATE_STATE_UNKNOWN};UpdateInfo update_info_;LazyCallbackManager<void()> callbacks;
};
}
namespace http_request {
class HttpRequestUpdate : public update::UpdateEntity {
 public: int installs{},checks{};
 void check()override{checks++;}
 void perform(bool)override{installs++;state_=update::UPDATE_STATE_INSTALLING;publish_state();}
 void available(){state_=update::UPDATE_STATE_AVAILABLE;update_info_.latest_version="test";publish_state();}
};
class OtaHttpRequestComponent {public:void add_state_listener(ota::OTAStateListener*){}};
}
}
