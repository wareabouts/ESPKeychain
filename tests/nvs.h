#pragma once
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>
using nvs_handle_t = unsigned;
constexpr int ESP_ERR_NVS_NOT_FOUND=11, NVS_READONLY=1, NVS_READWRITE=2;
#include "driver/gpio.h"

namespace fakeNvs {
inline std::map<std::string,std::vector<uint8_t>> flash;
inline bool failRead, failWrite, failOpen;
inline int writes;
inline std::string key;
inline std::vector<uint8_t> blob;
}
inline int nvs_open(const char* name, int mode,nvs_handle_t* h) {
  assert(!strcmp(name,"arcade"));
  if (fakeNvs::failOpen) return -1;
  *h=mode;
  return ESP_OK;
}
inline void nvs_close(nvs_handle_t) {}
inline int nvs_get_blob(nvs_handle_t h,const char* key,void* data,size_t* n) {
  assert(h==NVS_READONLY);
  if (fakeNvs::failRead) return -1;
  if (!fakeNvs::flash.count(key)) return ESP_ERR_NVS_NOT_FOUND;
  const auto& v=fakeNvs::flash[key];
  if (v.size()>*n) return -1;
  *n=v.size();
  memcpy(data,v.data(),*n);
  return ESP_OK;
}
inline int nvs_set_blob(nvs_handle_t h,const char* key,const void* data,size_t n) {
  assert(h==NVS_READWRITE);
  fakeNvs::key=key;
  auto p=static_cast<const uint8_t*>(data);
  fakeNvs::blob.assign(p,p+n);
  return ESP_OK;
}
inline int nvs_commit(nvs_handle_t h) {
  assert(h==NVS_READWRITE);
  if (fakeNvs::failWrite) return -1;
  fakeNvs::flash[fakeNvs::key]=fakeNvs::blob;
  ++fakeNvs::writes;
  return ESP_OK;
}
