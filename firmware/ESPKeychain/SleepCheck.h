#pragma once
#include <Arduino.h>
#include "Keychain.h"

// USB-only diagnostics. Leave the LiPo disconnected. No OLED or IMU required.
class SleepCheck final : public keychain::Game {
  uint32_t lastReport = 0;
 public:
  bool needsModules() const override { return false; }

  void update(const keychain::Frame& frame, keychain::Screen&) override {
    keychain::led((frame.nowMs / (frame.held ? 100 : 500)) & 1);
    if (frame.nowMs - lastReport >= 1000) {
      lastReport = frame.nowMs;
      Serial.print(frame.wokeFromSlide ? "Awake via D1" : "Awake after boot or reset");
      Serial.println(frame.held ? " | D8 pressed" : " | D8 released");
    }
  }
};
