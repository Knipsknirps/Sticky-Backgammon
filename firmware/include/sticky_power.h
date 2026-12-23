#pragma once

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

namespace sticky {

constexpr int kPowerButton = 4;
constexpr uint32_t kWakeHoldMs = 1200;

inline bool releasePowerHolds() {
  gpio_deep_sleep_hold_dis();
  const int pins[] = {45, 46, 47, 42, 41, 38, 10, 48};
  bool ok = true;
  for (int pin : pins) {
    if (gpio_hold_dis(static_cast<gpio_num_t>(pin)) != ESP_OK) ok = false;
  }
  if (rtc_gpio_deinit(static_cast<gpio_num_t>(kPowerButton)) != ESP_OK) ok = false;
  return ok;
}

inline void powerLatchOn() {
  pinMode(45, OUTPUT); digitalWrite(45, HIGH);
  pinMode(46, OUTPUT); digitalWrite(46, HIGH);
}

inline bool enterDeepSleep() {
  while (digitalRead(kPowerButton) == LOW) delay(20);
  delay(60);
  const int pins[] = {45, 46, 47, 42, 41, 38, 10, 48};
  const int levels[] = {HIGH, HIGH, HIGH, LOW, LOW, LOW, LOW, LOW};
  bool ok = true;
  for (unsigned i = 0; i < sizeof(pins) / sizeof(pins[0]); ++i) {
    const auto pin = static_cast<gpio_num_t>(pins[i]);
    if (gpio_hold_dis(pin) != ESP_OK ||
        gpio_set_direction(pin, GPIO_MODE_OUTPUT) != ESP_OK ||
        gpio_set_level(pin, levels[i]) != ESP_OK ||
        gpio_hold_en(pin) != ESP_OK) {
      ok = false;
      break;
    }
  }
  if (ok && rtc_gpio_pullup_en(static_cast<gpio_num_t>(kPowerButton)) != ESP_OK) ok = false;
  if (ok && rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(kPowerButton)) != ESP_OK) ok = false;
  if (ok && esp_sleep_enable_ext1_wakeup(1ULL << kPowerButton, ESP_EXT1_WAKEUP_ALL_LOW) != ESP_OK)
    ok = false;
  if (ok) {
    gpio_deep_sleep_hold_en();
    esp_deep_sleep_start();
  }
  releasePowerHolds();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_EXT1);
  powerLatchOn();
  Serial.println("Could not enter deep sleep");
  return false;
}

inline bool confirmWake() {
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT1 ||
      !(esp_sleep_get_ext1_wakeup_status() & (1ULL << kPowerButton))) return true;
  const uint32_t started = millis();
  while (millis() - started < kWakeHoldMs) {
    if (digitalRead(kPowerButton) != LOW) return false;
    delay(20);
  }
  while (digitalRead(kPowerButton) == LOW) delay(20);
  delay(60);
  return true;
}

class PowerButton {
 public:
  bool released() {
    const bool down = digitalRead(kPowerButton) == LOW;
    const uint32_t now = millis();
    if (down != rawDown_) {
      rawDown_ = down;
      changedAt_ = now;
    }
    if (rawDown_ != stableDown_ && now - changedAt_ >= 50) {
      stableDown_ = rawDown_;
      return !stableDown_;
    }
    return false;
  }

 private:
  bool rawDown_ = false;
  bool stableDown_ = false;
  uint32_t changedAt_ = 0;
};

}  // namespace sticky
