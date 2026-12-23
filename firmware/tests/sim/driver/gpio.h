#pragma once
#include "Arduino.h"
using gpio_num_t = int;
constexpr int GPIO_MODE_OUTPUT = 1;
constexpr int ESP_OK = 0;
inline int gpio_hold_dis(gpio_num_t) { return ESP_OK; }
inline int gpio_hold_en(gpio_num_t) { return ESP_OK; }
inline void gpio_deep_sleep_hold_dis() {}
inline void gpio_deep_sleep_hold_en() {}
inline int gpio_set_direction(gpio_num_t, int) { return ESP_OK; }
inline int gpio_set_level(gpio_num_t pin, int level) { digitalWrite(pin, level); return ESP_OK; }
