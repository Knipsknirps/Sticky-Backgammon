#pragma once
#include "Arduino.h"

constexpr int MSBFIRST = 0, SPI_MODE0 = 0;
struct SPISettings { SPISettings(int, int, int) {} };
struct SPIStub {
  void begin(int, int, int, int) {}
  void setFrequency(int) {}
  void beginTransaction(SPISettings) {}
  void endTransaction() {}
  void transfer(uint8_t byte) {
    if (sim::pins[16] == LOW) {
      sim::command = byte;
      if (byte == 0x24) sim::frame.clear();
    } else if (sim::command == 0x22) {
      sim::refreshModes.push_back(byte);
    }
  }
  void writeBytes(const uint8_t* bytes, size_t count) {
    if (sim::command == 0x24) sim::frame.insert(sim::frame.end(), bytes, bytes + count);
  }
};
inline SPIStub SPI;
