#pragma once
constexpr int WIFI_STA = 1, WIFI_OFF = 0;
struct WiFiStub {
  void persistent(bool) {}
  void mode(int) {}
  void setAutoReconnect(bool) {}
  void disconnect(bool, bool) {}
};
inline WiFiStub WiFi;
