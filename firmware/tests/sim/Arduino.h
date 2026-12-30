#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace sim {
inline uint32_t now = 0;
inline uint32_t randomState = 0x12345678;
inline int pins[64]{};
inline uint8_t status = 0;
inline uint16_t rawX = 0, rawY = 0;
inline uint8_t command = 0;
inline std::vector<uint8_t> frame;
inline std::vector<uint8_t> refreshModes;
inline bool buttonDown[3]{};
inline uint32_t buttonReleaseAt = 0;
inline bool batteryFailure = false;
inline uint16_t batteryPercent = 75;
inline int wakeCause = 0;
inline bool sleepFailure = false;
inline bool deepSleep = false;
inline bool displayBusy = false;
}

constexpr int HIGH = 1, LOW = 0, INPUT = 0, OUTPUT = 1, INPUT_PULLUP = 2;
inline void pinMode(int, int) {}
inline void digitalWrite(int pin, int value) { sim::pins[pin] = value; }
inline int digitalRead(int pin) {
  if (pin == 18) return sim::displayBusy ? HIGH : LOW;
  if (pin >= 4 && pin <= 6) {
    if (pin == 4 && sim::buttonReleaseAt && sim::now >= sim::buttonReleaseAt) {
      sim::buttonDown[0] = false;
      sim::buttonReleaseAt = 0;
    }
    return sim::buttonDown[pin - 4] ? LOW : HIGH;
  }
  return HIGH;
}
inline uint32_t millis() { return sim::now; }
inline void delay(uint32_t ms) { sim::now += ms; }
inline void randomSeed(uint32_t) {}
inline void* ps_malloc(size_t size) { return std::malloc(size); }
inline uint32_t esp_random() {
  sim::randomState ^= sim::randomState << 13;
  sim::randomState ^= sim::randomState >> 17;
  sim::randomState ^= sim::randomState << 5;
  return sim::randomState;
}
using std::max;
using std::min;

struct SerialStub {
  void begin(int) {}
  void println(const char* message) { std::fprintf(stderr, "%s\n", message); }
};
inline SerialStub Serial;

using portMUX_TYPE = int;
constexpr int portMUX_INITIALIZER_UNLOCKED = 0;
inline void portENTER_CRITICAL(portMUX_TYPE*) {}
inline void portEXIT_CRITICAL(portMUX_TYPE*) {}
