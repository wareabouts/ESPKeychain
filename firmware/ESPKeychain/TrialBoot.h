#pragma once

#include <Arduino.h>
#include <esp_ota_ops.h>

namespace ota {

// The bootloader reverts an unconfirmed trial on reset. Also handle failures
// that leave this sketch alive at the D8 retry screen indefinitely.
class TrialBoot {
  static constexpr uint32_t timeoutMs=12000;
  uint32_t since=0;
  bool pending=false;
  const char* problem=nullptr;

  bool isTrial() {
    const auto* running=esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (!running || esp_ota_get_state_partition(running,&state)!=ESP_OK) {
      problem="Boot record unavailable. Retry RESET, then use a full USB upload with erase-all disabled.";
      status();
      return false;
    }
    return state==ESP_OTA_IMG_PENDING_VERIFY;
  }

 public:
  void begin(uint32_t now) {
    since=now;
    problem=nullptr;
    pending=isTrial();
  }

  void status() const {
    if (problem) Serial.println(problem);
    else if (pending) Serial.println("Testing update. Leave slide ON for the OLED and motion check.");
  }

  void poll(uint32_t now) {
    if (!pending || now-since<timeoutMs) return;
    pending=false;
    Serial.println("Update startup failed. Restoring previous build. Check OLED and IMU before retrying.");
    // Never invalidate an ordinary USB image, even if a confirmation write
    // returned an error after changing the boot record.
    if (isTrial() && esp_ota_mark_app_invalid_rollback_and_reboot()==ESP_OK) return;
    problem="Rollback failed. Flash the full sketch over USB with erase-all disabled.";
    status();
  }

  void frameShown(uint32_t now) {
    if (!pending || problem) return;
    poll(now);
    if (!pending) return;
    if (esp_ota_mark_app_valid_cancel_rollback()==ESP_OK) {
      pending=false;
      Serial.println("Update confirmed. OLED and motion check passed.");
    } else {
      // Keep the original timeout. Never hammer the boot record every frame.
      problem="Update confirmation failed. Leave slide ON for rollback, then retry over USB.";
      status();
    }
  }
};
} // namespace ota
