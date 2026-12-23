#pragma once
#include "Arduino.h"
constexpr int ESP_SLEEP_WAKEUP_EXT1 = 3;
constexpr int ESP_EXT1_WAKEUP_ALL_LOW = 0;
struct SimDeepSleep {};
inline int esp_sleep_get_wakeup_cause() { return sim::wakeCause; }
inline uint64_t esp_sleep_get_ext1_wakeup_status() { return 1ULL << 4; }
inline int esp_sleep_enable_ext1_wakeup(uint64_t, int) { return sim::sleepFailure ? 1 : 0; }
inline int esp_sleep_disable_wakeup_source(int) { return 0; }
inline void esp_deep_sleep_start() { sim::deepSleep = true; throw SimDeepSleep{}; }
