#pragma once
#include "driver/gpio.h"

constexpr int ESP_SLEEP_WAKEUP_EXT1 = 2, ESP_EXT1_WAKEUP_ANY_LOW = 1;
constexpr int ESP_EXT1_WAKEUP_ANY_HIGH = 2;
inline int esp_sleep_get_wakeup_cause() { return board.wake ? ESP_SLEEP_WAKEUP_EXT1 : 0; }
inline int esp_sleep_enable_ext1_wakeup_io(uint64_t mask, int mode) {
  assert(mask == (1ULL << D1) && board.isolated);
  if (KEYCHAIN_LEGACY_WIRING) {
    assert(mode == ESP_EXT1_WAKEUP_ANY_LOW && board.pullup && board.pulldownDisabled);
    assert(!board.pulldown && !board.pullupDisabled);
  } else {
    assert(mode == ESP_EXT1_WAKEUP_ANY_HIGH && board.pulldown && board.pullupDisabled);
    assert(!board.pullup && !board.pulldownDisabled);
  }
  if (board.armFails) return -1;
  board.armed = true;
  return ESP_OK;
}
inline void esp_deep_sleep_start() {
  assert(board.armed && board.holds == busPins && board.isolated);
  assert(digitalRead(D1) == slideOff && !Wire.running);
  board.sleeping = true;
}
