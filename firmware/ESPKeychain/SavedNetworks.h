#pragma once
#include <nvs.h>
#include "WifiQr.h"

// Explicit, local opt-in only. Each name and passphrase share a single NVS
// record, isolated from games, settings and the Wi-Fi driver's own storage.
// The name list never keeps a copy of the passwords.
class SavedNetworks {
  static constexpr const char* space="wifiSaved";
  static constexpr const char* keys[]={"net1","net2","net3"};
  struct Record { char name[33], key[64]; };
  static_assert(sizeof(Record)==97);

  template<size_t N>
  static bool valid(const char (&value)[N],size_t minLength) {
    for (size_t i=0;i<N;++i) {
      if (!value[i]) return i>=minLength;
      if (value[i]<' ' || value[i]>'~') return false;
    }
    return false;
  }

  static bool write(unsigned slot,const Record* record) {
    nvs_handle_t h;
    if (slot>=count || nvs_open(space,NVS_READWRITE,&h)!=ESP_OK) return false;
    auto result=record ? nvs_set_blob(h,keys[slot],record,sizeof *record) : nvs_erase_key(h,keys[slot]);
    if (result==ESP_OK) result=nvs_commit(h);
    nvs_close(h);
    return result==ESP_OK || (!record && result==ESP_ERR_NVS_NOT_FOUND);
  }

 public:
  static constexpr unsigned count=sizeof keys / sizeof *keys;
  struct Slot {
    char name[33]{};
    bool failed=false;
    bool empty() const { return !*name && !failed; }
  } slots[count];

  void clear() { for (auto& slot:slots) slot={}; }

  // Only the selected network is passed to the radio. Reading the menu or
  // powering up never starts a connection.
  void read(unsigned index,char (*selectedKey)[64]=nullptr) {
    if (selectedKey) wifiqr::erase(*selectedKey,sizeof *selectedKey);
    if (index>=count) return;
    Slot& slot=slots[index];
    slot={};
    Record record{};
    size_t bytes=sizeof record;
    nvs_handle_t h;
    auto result=nvs_open(space,NVS_READONLY,&h);
    if (result==ESP_OK) {
      result=nvs_get_blob(h,keys[index],&record,&bytes);
      nvs_close(h);
    }
    if (result==ESP_OK && bytes==sizeof record && valid(record.name,1) && valid(record.key,8)) {
      strcpy(slot.name,record.name);
      if (selectedKey) strcpy(*selectedKey,record.key);
    } else slot.failed=result!=ESP_ERR_NVS_NOT_FOUND;
    wifiqr::erase(&record,sizeof record);
  }

  bool refresh() {
    bool any=false;
    for (unsigned i=0;i<count;++i) {
      read(i);
      if (!slots[i].empty()) any=true;
    }
    return any;
  }

  // Prefer updating the same network, then a vacant slot. Never silently
  // overwrite another network, including an unreadable record.
  unsigned destination(const char* name) const {
    unsigned empty=count;
    for (unsigned i=0;i<count;++i) {
      if (!strcmp(name,slots[i].name)) return i;
      if (slots[i].empty() && empty==count) empty=i;
    }
    return empty;
  }

  static bool save(unsigned index,const char (&name)[33],const char (&key)[64]) {
    if (!valid(name,1) || !valid(key,8)) return false;
    Record record{};
    strcpy(record.name,name);
    strcpy(record.key,key);
    const bool ok=write(index,&record);
    wifiqr::erase(&record,sizeof record);
    return ok;
  }

  static bool forget(unsigned index) { return write(index,nullptr); }
};
