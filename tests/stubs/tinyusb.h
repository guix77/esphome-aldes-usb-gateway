#pragma once
#include "tusb.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "device/usbd_pvt.h"
#include <functional>
constexpr int TINYUSB_PORT_FULL_SPEED_0=0;
enum {TINYUSB_EVENT_ATTACHED,TINYUSB_EVENT_DETACHED,TINYUSB_EVENT_SUSPENDED,TINYUSB_EVENT_RESUMED};
struct tinyusb_event_t {int id;uint8_t rhport;struct{bool remote_wakeup;}suspended;};
struct tinyusb_config_t {
 int port;
 struct { bool skip_setup,self_powered;int vbus_monitor_io; } phy;
 struct {size_t size;uint8_t priority;int xCoreID;} task;
 struct {const tusb_desc_device_t *device;const void *qualifier;const char **string;int string_count;
 const uint8_t *full_speed_config,*high_speed_config;} descriptor;
 void (*event_cb)(tinyusb_event_t *,void *);void *event_arg;
};
inline tinyusb_config_t fake_config{};
inline unsigned fake_installs{0},fake_uninstalls{0};
inline int fake_install_result{ESP_OK},fake_uninstall_result{ESP_OK};
inline uint32_t fake_uninstall_delay_ms{0};
inline int64_t fake_install_at{0},fake_uninstall_done_at{0};
inline bool fake_mount_during_install{false};
inline std::function<void()> fake_install_hook;
inline int tinyusb_driver_install(const tinyusb_config_t *c) {
 fake_config=*c;fake_installs++;fake_install_at=esp_timer_get_time()/1000;
 if(fake_install_result!=ESP_OK)return fake_install_result;
 uint8_t n;usbd_app_driver_get_cb(&n)->init();
 if(fake_mount_during_install){tinyusb_event_t event{};event.id=TINYUSB_EVENT_ATTACHED;c->event_cb(&event,c->event_arg);}
 if(fake_install_hook){auto hook=std::move(fake_install_hook);fake_install_hook=nullptr;hook();}
 return ESP_OK;
}
inline int tinyusb_driver_uninstall() {
 fake_uninstalls++;fake_time+=int64_t(fake_uninstall_delay_ms)*1000;fake_uninstall_done_at=esp_timer_get_time()/1000;
 if(fake_uninstall_result!=ESP_OK)return fake_uninstall_result;
 uint8_t n;usbd_app_driver_get_cb(&n)->deinit();fake_deferred=nullptr;return ESP_OK;
}
