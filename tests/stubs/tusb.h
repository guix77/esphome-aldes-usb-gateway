#pragma once
#include <cstdint>
#include "esp_timer.h"
#define CFG_TUD_CDC 0
constexpr uint8_t TUSB_CLASS_CDC=2, TUSB_CLASS_CDC_DATA=10, TUSB_XFER_BULK=2;
constexpr uint8_t TUSB_REQ_TYPE_CLASS=1, CONTROL_STAGE_SETUP=0, CONTROL_STAGE_DATA=1, CONTROL_STAGE_ACK=2;
constexpr uint8_t TUSB_REQ_GET_DESCRIPTOR=6,TUSB_DESC_DEVICE=1,TUSB_DESC_CONFIGURATION=2,TUSB_DESC_STRING=3;
using xfer_result_t = uint8_t;
constexpr xfer_result_t XFER_RESULT_SUCCESS=0;
#pragma pack(push,1)
struct tusb_desc_interface_t { uint8_t bLength,bDescriptorType,bInterfaceNumber,bAlternateSetting,bNumEndpoints,bInterfaceClass,bInterfaceSubClass,bInterfaceProtocol,iInterface; };
struct tusb_desc_endpoint_t { uint8_t bLength,bDescriptorType,bEndpointAddress,bmAttributes; uint16_t wMaxPacketSize; uint8_t bInterval; };
struct tusb_desc_device_t { uint8_t bytes[18]; };
struct tusb_control_request_t {
  union { uint8_t bmRequestType; struct {uint8_t recipient:5,type:2,direction:1;} bmRequestType_bit; };
  uint8_t bRequest; uint16_t wValue,wIndex,wLength;
};
#pragma pack(pop)
inline bool fake_mounted{true}, fake_suspended{false};
inline bool fake_disconnect_ok{true},fake_connect_ok{true};
inline unsigned fake_disconnects{0},fake_connects{0};
inline uint32_t fake_disconnect_at{0},fake_connect_at{0};
inline bool tud_disconnect(){fake_disconnects++;fake_disconnect_at=uint32_t(fake_time/1000);return fake_disconnect_ok;}
inline bool tud_connect(){fake_connects++;fake_connect_at=uint32_t(fake_time/1000);return fake_connect_ok;}
inline uint8_t *fake_control_buffer{nullptr};
inline uint16_t fake_control_size{0};
inline bool tud_mounted() { return fake_mounted; }
inline bool tud_suspended() { return fake_suspended; }
inline bool tud_control_xfer(uint8_t, const tusb_control_request_t *,void *p,uint16_t size) {
  fake_control_buffer=static_cast<uint8_t *>(p);fake_control_size=size;return true;
}
inline bool tud_control_status(uint8_t,const tusb_control_request_t *) {fake_control_size=0;return true;}
