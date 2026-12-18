#pragma once
#include "Wire.h"

using gpio_num_t = int;
constexpr int ESP_OK = 0, GPIO_NUM_1 = 1, GPIO_NUM_22 = 22, GPIO_NUM_23 = 23;
constexpr int GPIO_MODE_DISABLE = 0, GPIO_PULLUP_DISABLE = 0,
              GPIO_PULLDOWN_DISABLE = 0, GPIO_INTR_DISABLE = 0;
constexpr uint32_t busPins = (1u << D4) | (1u << D5);
struct gpio_config_t {
  uint64_t pin_bit_mask;
  int mode, pull_up_en, pull_down_en, intr_type;
};
inline int gpio_config(const gpio_config_t* cfg) {
  assert(!Wire.running && cfg->pin_bit_mask == busPins);
  assert(cfg->mode == GPIO_MODE_DISABLE && cfg->intr_type == GPIO_INTR_DISABLE);
  assert(cfg->pull_up_en == GPIO_PULLUP_DISABLE && cfg->pull_down_en == GPIO_PULLDOWN_DISABLE);
  board.isolated = true;
  return ESP_OK;
}
inline int gpio_hold_en(int pin) {
  assert(board.isolated);
  board.holds |= 1u << pin;
  return ESP_OK;
}
inline int gpio_hold_dis(int pin) {
  assert(board.isolated);
  board.holds &= ~(1u << pin);
  return ESP_OK;
}
