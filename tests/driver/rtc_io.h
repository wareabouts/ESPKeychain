#pragma once
#include "gpio.h"

inline int rtc_gpio_deinit(int pin) { assert(pin == D1); return ESP_OK; }
inline int rtc_gpio_pullup_en(int pin) {
  assert(pin == D1);
  board.pullup = true;
  return ESP_OK;
}
inline int rtc_gpio_pulldown_dis(int pin) {
  assert(pin == D1);
  board.pulldownDisabled = true;
  return ESP_OK;
}
inline int rtc_gpio_pullup_dis(int pin) {
  assert(pin == D1);
  board.pullupDisabled = true;
  return ESP_OK;
}
inline int rtc_gpio_pulldown_en(int pin) {
  assert(pin == D1);
  board.pulldown = true;
  return ESP_OK;
}
