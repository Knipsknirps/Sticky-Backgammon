#pragma once
#include "esp_wifi.h"
#include <cstddef>
struct esp_now_peer_info_t {
  uint8_t peer_addr[6];
  uint8_t channel;
  int ifidx;
  bool encrypt;
};
inline int esp_now_init() { return ESP_OK; }
inline int esp_now_deinit() { return ESP_OK; }
inline int esp_now_add_peer(const esp_now_peer_info_t*) { return ESP_OK; }
inline bool esp_now_is_peer_exist(const uint8_t*) { return true; }
inline int esp_now_register_recv_cb(void (*)(const uint8_t*, const uint8_t*, int)) { return ESP_OK; }
inline int esp_now_unregister_recv_cb() { return ESP_OK; }
inline int esp_now_send(const uint8_t*, const uint8_t*, size_t) { return ESP_OK; }
