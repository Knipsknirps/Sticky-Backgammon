#pragma once
#include <cstdint>
constexpr int ESP_OK = 0, WIFI_SECOND_CHAN_NONE = 0, WIFI_IF_STA = 0;
inline int esp_wifi_set_channel(int, int) { return ESP_OK; }
inline int esp_wifi_get_mac(int, uint8_t* mac) {
  for (int i = 0; i < 6; ++i) mac[i] = static_cast<uint8_t>(i);
  return ESP_OK;
}
