#pragma once

#include <cstdint>

#include "backgammon_core.h"

namespace sticky {

constexpr int kWidth = 800;
constexpr int kHeight = 480;
constexpr int kBoardLeft = 54;
constexpr int kBoardTop = 82;
constexpr int kBoardWidth = 692;
constexpr int kBoardHeight = 344;
constexpr int kBarWidth = 44;
constexpr int kPointWidth = (kBoardWidth - kBarWidth) / 12;

inline int pointX(int point) {
  const int column = point < 12 ? 11 - point : point - 12;
  return kBoardLeft + column * kPointWidth + (column >= 6 ? kBarWidth : 0);
}

inline int pointAt(int x, int y) {
  if (y < kBoardTop || y >= kBoardTop + kBoardHeight || x < kBoardLeft || x >= kWidth) return -2;
  if (x >= kBoardLeft + kBoardWidth) return backgammon::kBearOff;
  const int barLeft = kBoardLeft + (kBoardWidth - kBarWidth) / 2;
  if (x >= barLeft && x < barLeft + kBarWidth) return backgammon::kFromBar;
  const int col = x < barLeft ? (x - kBoardLeft) / kPointWidth
                              : 6 + (x - barLeft - kBarWidth) / kPointWidth;
  return y < kBoardTop + kBoardHeight / 2 ? 11 - col : 12 + col;
}

inline void touchToPanel(uint16_t rawX, uint16_t rawY, uint16_t& x, uint16_t& y) {
  const unsigned sx = rawY > 799 ? 799 : rawY;
  const unsigned sy = rawX > 479 ? 479 : rawX;
  x = static_cast<uint16_t>((799 - sx) * 800 / 799);
  y = static_cast<uint16_t>((479 - sy) * 480 / 479);
  if (x >= kWidth) x = kWidth - 1;
  if (y >= kHeight) y = kHeight - 1;
}

}  // namespace sticky
