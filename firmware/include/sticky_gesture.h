#pragma once

#include <cstdint>
#include <cstdlib>

namespace sticky {

enum class TouchEvent : uint8_t { None, Tap, Back };

class TouchGesture {
 public:
  void cancel() { active_ = false; cancelled_ = true; }

  void contact(uint16_t x, uint16_t y, uint32_t now) {
    if (cancelled_) return;
    if (!active_) {
      active_ = true;
      startX_ = x;
      startY_ = y;
      started_ = now;
      moved_ = false;
    }
    x_ = x;
    y_ = y;
    if (std::abs(static_cast<int>(x_) - startX_) >= 60 ||
        std::abs(static_cast<int>(y_) - startY_) >= 60) moved_ = true;
  }

  TouchEvent release(uint32_t now, uint16_t& x, uint16_t& y) {
    if (cancelled_) {
      cancelled_ = false;
      return TouchEvent::None;
    }
    if (!active_) return TouchEvent::None;
    active_ = false;
    x = x_;
    y = y_;
    const int dx = static_cast<int>(x_) - startX_;
    const int dy = static_cast<int>(y_) - startY_;
    if (now - started_ <= 700 && startX_ <= 200 && dx >= 60 && dx > std::abs(dy))
      return TouchEvent::Back;
    return moved_ ? TouchEvent::None : TouchEvent::Tap;
  }

 private:
  bool active_ = false;
  bool moved_ = false;
  bool cancelled_ = false;
  uint16_t startX_ = 0, startY_ = 0, x_ = 0, y_ = 0;
  uint32_t started_ = 0;
};

}  // namespace sticky
