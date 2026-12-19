#pragma once
#include <nvs.h>
#include <stdint.h>

// SH1107 contrast changes the segment current. The lowest step stays visible.
// Keep the controller's default of 0x80 on a fresh console.
class DisplayPrefs {
  unsigned level=3;
  bool loaded=false, unsaved=false;
 public:
  unsigned get() {
    if (!loaded) {
      loaded=true;
      nvs_handle_t h;
      auto result=nvs_open("arcade",NVS_READONLY,&h);
      if (result==ESP_OK) {
        uint8_t value=3;
        result=nvs_get_u8(h,"light",&value);
        if (result==ESP_OK && value<5) level=value;
        nvs_close(h);
      }
      unsaved=result!=ESP_OK && result!=ESP_ERR_NVS_NOT_FOUND;
    }
    return level;
  }
  uint8_t contrast() {
    static constexpr uint8_t steps[]={10,26,60,128,192};
    return steps[get()];
  }
  bool saveFailed() const { return unsaved; }
  void set(unsigned next) {
    if (next>=5 || (next==get() && !unsaved)) return;
    level=next;
    unsaved=true;
    nvs_handle_t h;
    if (nvs_open("arcade",NVS_READWRITE,&h)!=ESP_OK) return;
    unsaved=nvs_set_u8(h,"light",uint8_t(level))!=ESP_OK || nvs_commit(h)!=ESP_OK;
    nvs_close(h);
  }
};
inline DisplayPrefs displayPrefs;
