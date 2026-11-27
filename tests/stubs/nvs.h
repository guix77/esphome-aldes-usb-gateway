#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "esp_err.h"
using nvs_handle_t=unsigned;
constexpr int NVS_READWRITE=1,ESP_ERR_NVS_NOT_FOUND=2;
inline bool fake_nvs_open_ok{true},fake_nvs_commit_ok{true};
inline std::map<std::string,std::vector<uint8_t>> fake_nvs_durable{},fake_nvs_staged{};
inline unsigned fake_nvs_commits{0};
inline void (*fake_nvs_commit_hook)(){nullptr};
inline esp_err_t nvs_open(const char *,int,nvs_handle_t *h){*h=1;return fake_nvs_open_ok?0:1;}
inline void nvs_close(nvs_handle_t){}
inline esp_err_t nvs_get_blob(nvs_handle_t,const char *key,void *p,size_t *size){
 auto it=fake_nvs_durable.find(key);if(it==fake_nvs_durable.end())return ESP_ERR_NVS_NOT_FOUND;
 if(*size<it->second.size())return 1;*size=it->second.size();std::memcpy(p,it->second.data(),*size);return 0;
}
inline esp_err_t nvs_set_blob(nvs_handle_t,const char *key,const void *p,size_t size){
 const auto *b=static_cast<const uint8_t *>(p);fake_nvs_staged[key]=std::vector<uint8_t>(b,b+size);return 0;
}
inline esp_err_t nvs_commit(nvs_handle_t){
 if(!fake_nvs_commit_ok)return 1;fake_nvs_durable=fake_nvs_staged;fake_nvs_commits++;if(fake_nvs_commit_hook)fake_nvs_commit_hook();return 0;
}
