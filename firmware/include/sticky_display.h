#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

#include <cstdlib>
#include <cstring>

#include "sticky_geometry.h"
#include "sticky_gesture.h"
#include "fonts/toybox_10.h"
#include "fonts/toybox_14.h"
#include "fonts/toybox_20.h"
#include "fonts/toybox_30.h"

namespace sticky {

constexpr uint8_t kBlack = 0;
constexpr uint8_t kWhite = 1;

class Display {
 public:
  bool begin() {
    pinMode(45, OUTPUT);
    digitalWrite(45, HIGH);
    pinMode(47, OUTPUT);
    digitalWrite(47, HIGH);
    pinMode(8, OUTPUT);
    digitalWrite(8, HIGH);
    pinMode(15, OUTPUT);
    pinMode(16, OUTPUT);
    pinMode(17, OUTPUT);
    pinMode(18, INPUT);
    digitalWrite(15, HIGH);
    buffer_ = static_cast<uint8_t*>(ps_malloc(kWidth * kHeight / 8));
    if (!buffer_) return false;
#if !defined(STICKY_SSD2677)
    previous_ = static_cast<uint8_t*>(ps_malloc(kWidth * kHeight / 8));
    if (!previous_) {
      free(buffer_);
      buffer_ = nullptr;
      return false;
    }
#endif
    SPI.begin(13, 12, 14, 15);
    SPI.setFrequency(10000000);
    clear();
    return true;
  }

  void clear(uint8_t color = kWhite) {
    if (buffer_) memset(buffer_, color == kWhite ? 0xFF : 0, kWidth * kHeight / 8);
  }

  void pixel(int x, int y, uint8_t color) {
    if (!buffer_ || x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
    const size_t index = static_cast<size_t>(y) * (kWidth / 8) + x / 8;
    const uint8_t mask = static_cast<uint8_t>(0x80 >> (x & 7));
    if (color == kWhite) buffer_[index] |= mask;
    else buffer_[index] &= static_cast<uint8_t>(~mask);
  }

  void line(int x0, int y0, int x1, int y1, uint8_t color = kBlack) {
    const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
      pixel(x0, y0, color);
      if (x0 == x1 && y0 == y1) break;
      const int twice = 2 * error;
      if (twice >= dy) { error += dy; x0 += sx; }
      if (twice <= dx) { error += dx; y0 += sy; }
    }
  }

  void rect(int x, int y, int width, int height, uint8_t color = kBlack, bool filled = false) {
    if (filled) {
      for (int yy = y; yy < y + height; ++yy) line(x, yy, x + width - 1, yy, color);
      return;
    }
    line(x, y, x + width - 1, y, color);
    line(x, y + height - 1, x + width - 1, y + height - 1, color);
    line(x, y, x, y + height - 1, color);
    line(x + width - 1, y, x + width - 1, y + height - 1, color);
  }

  void circle(int cx, int cy, int radius, uint8_t color, bool filled = false) {
    for (int y = -radius; y <= radius; ++y) {
      for (int x = -radius; x <= radius; ++x) {
        const int d = x * x + y * y;
        if (filled ? d <= radius * radius : d <= radius * radius && d >= (radius - 1) * (radius - 1))
          pixel(cx + x, cy + y, color);
      }
    }
  }

  void text(int x, int y, const char* value, int scale = 2, uint8_t color = kBlack) {
    while (value && *value) {
      char c = *value++;
      if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
      const uint8_t* rows = glyph(c);
      for (int row = 0; row < 5; ++row)
        for (int col = 0; col < 3; ++col)
          if (rows[row] & (1 << (2 - col)))
            rect(x + col * scale, y + row * scale, scale, scale, color, true);
      x += 4 * scale;
    }
  }

  void fontText(int x, int y, const char* value, const EpdFontData& font, uint8_t color = kBlack) {
    while (value && *value) {
      const unsigned char c = static_cast<unsigned char>(*value++);
      if (c < 0x20 || c > 0x7e) continue;
      const EpdGlyph& glyph = font.glyph[c - 0x20];
      const uint8_t* bitmap = font.bitmap + glyph.dataOffset;
      for (int row = 0; row < glyph.height; ++row) {
        for (int col = 0; col < glyph.width; ++col) {
          const int bit = row * glyph.width + col;
          if (bitmap[bit / 8] & (0x80 >> (bit & 7)))
            pixel(x + glyph.left + col, y + font.ascender - glyph.top + row, color);
        }
      }
      x += (glyph.advanceX + 8) >> 4;
    }
  }

  int fontWidth(const char* value, const EpdFontData& font) {
    int width = 0;
    while (value && *value) {
      const unsigned char c = static_cast<unsigned char>(*value++);
      if (c >= 0x20 && c <= 0x7e) width += (font.glyph[c - 0x20].advanceX + 8) >> 4;
    }
    return width;
  }

  bool refresh(bool full = false) {
    if (!buffer_) return false;
#if !defined(STICKY_SSD2677)
    if (!full && hasPrevious_ && memcmp(previous_, buffer_, kWidth * kHeight / 8) == 0) return true;
#endif
    const auto fail = [&]() {
#if !defined(STICKY_SSD2677)
      hasPrevious_ = false;
#endif
      digitalWrite(47, LOW);
      Serial.println("Display refresh timed out");
      return false;
    };
    digitalWrite(47, HIGH);
    if (!reset()) return fail();
#if defined(STICKY_SSD2677)
    const uint8_t panelStatus[] = {0x2F, 0x0E};
    const uint8_t booster[] = {0x0F, 0x8B, 0x93, 0xC1};
    const uint8_t timing[] = {0x76, 0x76, 0x76, 0x5A, 0x9D, 0x8A, 0x76, 0x62};
    const uint8_t resolution[] = {0x03, 0x20, 0x02, 0xA8};
    const uint8_t zeros[] = {0, 0, 0, 0};
    command(0x00); data(panelStatus, sizeof(panelStatus)); if (!waitBusy(10000)) return fail();
    command(0x06); data(booster, sizeof(booster));
    command(0xE7); data(0xC1);
    command(0x30); data(0x08);
    command(0x50); data(0x77);
    command(0x62); data(timing, sizeof(timing));
    command(0x61); data(resolution, sizeof(resolution));
    command(0xE0); data(0x10);
    command(0x65); data(zeros, sizeof(zeros));
    command(0xE9); data(0x01);
    if (!waitBusy(10000)) return fail();
    command(0xE0); data(0x12);
    command(0xE6); data(0xF1);
    command(0xA5); if (!waitBusy(10000)) return fail();
    command(0x10);
    for (int rowIndex = 0; rowIndex < kHeight; ++rowIndex) {
      const uint8_t* source = buffer_ + static_cast<size_t>(rowIndex) * 100;
      uint8_t output[200];
      for (int i = 0; i < 100; ++i) {
        const uint8_t mono = reverse(source[99 - i]);
        output[i * 2] = 0;
        output[i * 2 + 1] = 0;
        for (uint8_t bit = 0; bit < 8; ++bit) {
          const uint8_t pair = (mono & (0x80 >> bit)) ? 3 : 0;
          if (bit < 4) output[i * 2] |= static_cast<uint8_t>(pair << (6 - bit * 2));
          else output[i * 2 + 1] |= static_cast<uint8_t>(pair << (14 - bit * 2));
        }
      }
      data(output, sizeof(output));
    }
    command(0x04); if (!waitBusy(10000)) return fail();
    command(0x12); data(0x00); if (!waitBusy(30000)) return fail();
#else
    command(0x12);
    if (!waitBusy(10000)) return fail();
    command(0x18); data(0x80);
    command(0x3C); data(0x01);
    const uint8_t softStart[] = {0xAE, 0xC7, 0xC3, 0xC0, 0x80};
    command(0x0C); data(softStart, sizeof(softStart));
    const uint8_t driverOutput[] = {0xDF, 0x01, 0x02};
    command(0x01); data(driverOutput, sizeof(driverOutput));
    command(0x11); data(0x03);
    const uint8_t xRange[] = {0x00, 0x00, 0x1F, 0x03};
    command(0x44); data(xRange, sizeof(xRange));
    const uint8_t yRange[] = {0x00, 0x00, 0xDF, 0x01};
    command(0x45); data(yRange, sizeof(yRange));
    const uint8_t zero[] = {0x00, 0x00};
    command(0x4E); data(zero, sizeof(zero));
    command(0x4F); data(zero, sizeof(zero));
    const bool fast = !full && hasPrevious_ && partialCount_ < 40;
    command(0x26); writeMonoFrame(fast ? previous_ : buffer_);
    command(0x24); writeMonoFrame(buffer_);
    command(0x21); data(fast ? 0x00 : 0x40);
    command(0x3C); data(fast ? 0x80 : 0x01);
    command(0x22); data(fast ? 0xFF : 0xF7);
    command(0x20);
    if (!waitBusy(30000)) return fail();
    memcpy(previous_, buffer_, kWidth * kHeight / 8);
    hasPrevious_ = true;
    partialCount_ = fast ? partialCount_ + 1 : 0;
    command(0x10); data(0x03);
#endif
    delay(50);
    digitalWrite(47, LOW);
    return true;
  }

 private:
  static const uint8_t* glyph(char c) {
    static const uint8_t blank[5] = {};
    static const uint8_t digits[10][5] = {
      {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
      {7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7}
    };
    static const uint8_t letters[26][5] = {
      {2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},
      {7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},
      {5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{2,5,5,5,2},
      {6,5,6,4,4},{2,5,5,3,1},{6,5,6,5,5},{3,4,2,1,6},{7,2,2,2,2},
      {5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},
      {7,1,2,4,7}
    };
    if (c >= '0' && c <= '9') return digits[c - '0'];
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
    if (c == '-') {
      static const uint8_t dash[5] = {0,0,7,0,0};
      return dash;
    }
    if (c == ':') {
      static const uint8_t colon[5] = {0,2,0,2,0};
      return colon;
    }
    if (c == '/') {
      static const uint8_t slash[5] = {1,1,2,4,4};
      return slash;
    }
    return blank;
  }

  static uint8_t reverse(uint8_t byte) {
    byte = static_cast<uint8_t>((byte >> 4) | (byte << 4));
    byte = static_cast<uint8_t>(((byte & 0xCC) >> 2) | ((byte & 0x33) << 2));
    return static_cast<uint8_t>(((byte & 0xAA) >> 1) | ((byte & 0x55) << 1));
  }

  void command(uint8_t value) {
    SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
    digitalWrite(16, LOW); digitalWrite(15, LOW); SPI.transfer(value); digitalWrite(15, HIGH);
    SPI.endTransaction();
  }
  void data(uint8_t value) {
    SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
    digitalWrite(16, HIGH); digitalWrite(15, LOW); SPI.transfer(value); digitalWrite(15, HIGH);
    SPI.endTransaction();
  }
  void data(const uint8_t* bytes, size_t length) {
    SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
    digitalWrite(16, HIGH); digitalWrite(15, LOW); SPI.writeBytes(bytes, length); digitalWrite(15, HIGH);
    SPI.endTransaction();
  }
  void writeMonoFrame(const uint8_t* frame) {
    uint8_t row[100];
    for (int y = 0; y < kHeight; ++y) {
      const uint8_t* source = frame + static_cast<size_t>(y) * 100;
      for (int i = 0; i < 100; ++i) row[i] = reverse(source[99 - i]);
      data(row, sizeof(row));
    }
  }
  bool reset() {
    digitalWrite(17, LOW); delay(20); digitalWrite(17, HIGH); delay(10); return waitBusy(5000);
  }
  bool waitBusy(uint32_t timeout) {
    const uint32_t start = millis();
#if defined(STICKY_SSD2677)
    while (digitalRead(18) == LOW && millis() - start < timeout) delay(5);
#else
    while (digitalRead(18) == HIGH && millis() - start < timeout) delay(5);
#endif
    return millis() - start < timeout;
  }

  uint8_t* buffer_ = nullptr;
#if !defined(STICKY_SSD2677)
  uint8_t* previous_ = nullptr;
  bool hasPrevious_ = false;
  uint8_t partialCount_ = 0;
#endif
};

class Touch {
 public:
  bool begin() {
    pinMode(42, OUTPUT); digitalWrite(42, HIGH);
    delay(50);
    wire_.begin(3, 2, 400000);
    wire_.setTimeOut(10);
    reset(0x5D);
    address_ = probe(0x5D) ? 0x5D : 0;
    if (!address_) {
      reset(0x14);
      address_ = probe(0x14) ? 0x14 : 0;
    }
    if (!address_) return false;
    return write(0x814E, 0);
  }

  TouchEvent read(uint16_t& x, uint16_t& y) {
    uint8_t status = 0;
    if (!readRegister(0x814E, &status, 1) || !(status & 0x80)) return TouchEvent::None;
    const uint8_t count = status & 0x0F;
    uint8_t bytes[8]{};
    const bool valid = count == 1 && readRegister(0x8150, bytes, sizeof(bytes));
    if (!write(0x814E, 0)) {
      Serial.println("GT911 status clear failed");
      return TouchEvent::None;
    }
    if (!count) {
      return gesture_.release(millis(), x, y);
    }
    if (count > 1) {
      gesture_.cancel();
      return TouchEvent::None;
    }
    if (!valid) return TouchEvent::None;
    const uint16_t rawX = static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
    const uint16_t rawY = static_cast<uint16_t>(bytes[2] | (bytes[3] << 8));
    touchToPanel(rawX, rawY, x, y);
    gesture_.contact(x, y, millis());
    return TouchEvent::None;
  }

 private:
  void reset(uint8_t addr) {
    pinMode(21, OUTPUT); pinMode(41, OUTPUT);
    digitalWrite(41, LOW);
    digitalWrite(21, addr == 0x14 ? HIGH : LOW);
    delay(10);
    digitalWrite(41, HIGH);
    delay(10);
    digitalWrite(21, addr == 0x14 ? HIGH : LOW);
    delay(50);
    pinMode(21, INPUT);
    delay(50);
  }
  bool probe(uint8_t addr) {
    wire_.beginTransmission(addr);
    return wire_.endTransmission() == 0;
  }
  bool write(uint16_t reg, uint8_t value) {
    wire_.beginTransmission(address_);
    wire_.write(static_cast<uint8_t>(reg >> 8)); wire_.write(static_cast<uint8_t>(reg));
    wire_.write(value);
    return wire_.endTransmission() == 0;
  }
  bool readRegister(uint16_t reg, uint8_t* out, uint8_t length) {
    wire_.beginTransmission(address_);
    wire_.write(static_cast<uint8_t>(reg >> 8)); wire_.write(static_cast<uint8_t>(reg));
    if (wire_.endTransmission(false) != 0 || wire_.requestFrom(address_, length) != length) return false;
    for (uint8_t i = 0; i < length; ++i) out[i] = wire_.read();
    return true;
  }
  TwoWire wire_{0};
  uint8_t address_ = 0;
  TouchGesture gesture_;
};

}  // namespace sticky
