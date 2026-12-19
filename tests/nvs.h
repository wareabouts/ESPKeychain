#pragma once
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>
using nvs_handle_t = unsigned;
constexpr int ESP_ERR_NVS_NOT_FOUND=11, NVS_READONLY=1, NVS_READWRITE=2;
#include "driver/gpio.h"
struct nvs_stats_t { unsigned used_entries, total_entries; };

namespace fakeNvs {
inline std::map<std::string,std::vector<uint8_t>> flash;
inline std::vector<std::string> erased;
inline bool failRead, failWrite, failOpen;
inline int writes;
inline std::string key, prefix;
inline std::vector<uint8_t> blob;
inline nvs_stats_t stats{37,630};
inline bool statsFail;
}
inline int nvs_get_stats(const char* partition,nvs_stats_t* stats) {
  assert(!partition);
  *stats=fakeNvs::stats;
  return fakeNvs::statsFail ? -1 : ESP_OK;
}
inline int nvs_open(const char* name, int mode,nvs_handle_t* h) {
  assert(!strcmp(name,"arcade") || !strcmp(name,"progress") || !strcmp(name,"wifiSaved"));
  fakeNvs::erased.clear();
  fakeNvs::prefix=!strcmp(name,"progress") ? "progress/" : !strcmp(name,"wifiSaved") ? "wifiSaved/" : "";
  if (fakeNvs::failOpen) return -1;
  *h=mode;
  return ESP_OK;
}
inline void nvs_close(nvs_handle_t) {}
inline int nvs_get_blob(nvs_handle_t h,const char* key,void* data,size_t* n) {
  assert(h==NVS_READONLY);
  if (fakeNvs::failRead) return -1;
  if (!fakeNvs::flash.count(fakeNvs::prefix+key)) return ESP_ERR_NVS_NOT_FOUND;
  const auto& v=fakeNvs::flash[fakeNvs::prefix+key];
  if (v.size()>*n) return -1;
  *n=v.size();
  memcpy(data,v.data(),*n);
  return ESP_OK;
}
inline int nvs_set_blob(nvs_handle_t h,const char* key,const void* data,size_t n) {
  assert(h==NVS_READWRITE);
  fakeNvs::key=fakeNvs::prefix+key;
  auto p=static_cast<const uint8_t*>(data);
  fakeNvs::blob.assign(p,p+n);
  return ESP_OK;
}
inline int nvs_erase_key(nvs_handle_t h,const char* key) {
  assert(h==NVS_READWRITE);
  fakeNvs::erased.push_back(fakeNvs::prefix+key);
  return fakeNvs::flash.count(fakeNvs::erased.back()) ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}
inline int nvs_commit(nvs_handle_t h) {
  assert(h==NVS_READWRITE);
  if (fakeNvs::failWrite) return -1;
  if (fakeNvs::erased.empty()) fakeNvs::flash[fakeNvs::key]=fakeNvs::blob;
  else for (auto& key:fakeNvs::erased) fakeNvs::flash.erase(key);
  ++fakeNvs::writes;
  return ESP_OK;
}
inline int nvs_get_u8(nvs_handle_t h,const char* key,uint8_t* value) {
  size_t n=1;
  return nvs_get_blob(h,key,value,&n);
}
inline int nvs_set_u8(nvs_handle_t h,const char* key,uint8_t value) {
  return nvs_set_blob(h,key,&value,1);
}
