#pragma once
#include "Arduino.h"

class TwoWire {
 public:
  explicit TwoWire(int) {}
  void begin(int, int, int) {}
  void setTimeOut(int) {}
  void beginTransmission(uint8_t address) { address_ = address; written_.clear(); }
  void write(uint8_t value) { written_.push_back(value); }
  int endTransmission(bool = true) {
    if (address_ == 0x55) return sim::batteryFailure ? 1 : 0;
    if (written_.size() >= 2) {
      reg_ = static_cast<uint16_t>((written_[0] << 8) | written_[1]);
      if (reg_ == 0x814E && written_.size() == 3) sim::status = 0;
    }
    return 0;
  }
  int requestFrom(uint8_t, uint8_t length) {
    readIndex_ = 0;
    return length;
  }
  int read() {
    if (address_ == 0x55) {
      return readIndex_++ == 0 ? sim::batteryPercent & 0xFF : sim::batteryPercent >> 8;
    }
    if (reg_ == 0x814E) return sim::status;
    const uint8_t bytes[8] = {
        static_cast<uint8_t>(sim::rawX), static_cast<uint8_t>(sim::rawX >> 8),
        static_cast<uint8_t>(sim::rawY), static_cast<uint8_t>(sim::rawY >> 8), 0, 0, 0, 0};
    return bytes[readIndex_++];
  }

 private:
  uint16_t reg_ = 0;
  uint8_t address_ = 0;
  size_t readIndex_ = 0;
  std::vector<uint8_t> written_;
};
