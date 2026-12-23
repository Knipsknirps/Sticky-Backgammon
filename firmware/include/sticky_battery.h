#pragma once

#include <Arduino.h>
#include <Wire.h>

namespace sticky {

class Battery {
 public:
  void begin() {
    wire_.begin(1, 0, 400000);
    wire_.setTimeOut(10);
  }

  bool percent(uint8_t& value) {
    wire_.beginTransmission(0x55);
    wire_.write(static_cast<uint8_t>(0x2C));
    if (wire_.endTransmission(false) != 0 ||
        wire_.requestFrom(static_cast<uint8_t>(0x55), static_cast<uint8_t>(2)) != 2) {
      Serial.println("Battery gauge read failed");
      return false;
    }
    const uint16_t low = wire_.read();
    const uint16_t percent = low | (static_cast<uint16_t>(wire_.read()) << 8);
    if (percent > 100) {
      Serial.println("Battery gauge returned invalid percentage");
      return false;
    }
    value = static_cast<uint8_t>(percent);
    return true;
  }

 private:
  TwoWire wire_{1};
};

}  // namespace sticky
