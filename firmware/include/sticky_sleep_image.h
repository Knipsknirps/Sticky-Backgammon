#pragma once

#include "sticky_display.h"

extern "C" const uint8_t sticky_orb_start[];
extern "C" const uint8_t sticky_orb_end[];

namespace sticky {

inline uint32_t bmpWord(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

inline bool drawSleepImage(Display& display) {
  const uint8_t* bmp = sticky_orb_start;
  const size_t size = sticky_orb_end - sticky_orb_start;
  if (size < 48062 || bmp[0] != 'B' || bmp[1] != 'M' ||
      bmpWord(bmp + 10) != 62 || bmpWord(bmp + 18) != 480 ||
      bmpWord(bmp + 22) != 800 || bmp[28] != 1 || bmp[29] != 0 ||
      bmpWord(bmp + 30) != 0) {
    Serial.println("Invalid sleep image");
    return false;
  }
  const int palette0 = bmp[54] + bmp[55] + bmp[56];
  const int palette1 = bmp[58] + bmp[59] + bmp[60];
  if (palette0 == palette1) {
    Serial.println("Invalid sleep image palette");
    return false;
  }
  display.clear();
  for (int y = 0; y < 800; ++y) {
    const uint8_t* row = bmp + 62 + (799 - y) * 60;
    for (int x = 0; x < 480; ++x) {
      const bool bit = (row[x / 8] & (0x80 >> (x & 7))) != 0;
      const bool white = bit ? palette1 > palette0 : palette0 > palette1;
      display.pixel(799 - y, x, white ? kWhite : kBlack);
    }
  }
  return true;
}

}  // namespace sticky
