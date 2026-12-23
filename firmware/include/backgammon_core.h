// Backgammon rules adapted from CrossPlay BackgammonCore.h.
// Copyright (c) 2026 Mario Ruiz; MIT licensed. See THIRD-PARTY-NOTICES.md.
#pragma once

#include <cstdint>

namespace backgammon {

constexpr int kPoints = 24;
constexpr int kMaxMoves = 64;
constexpr uint8_t kWhite = 0;
constexpr uint8_t kBlack = 1;
constexpr int8_t kFromBar = -1;
constexpr int8_t kBearOff = 24;
constexpr int8_t kBlockedRoll = -3;

enum class Outcome : uint8_t { Running, WhiteWins, BlackWins };

struct Move {
  int8_t from;
  int8_t to;
  uint8_t die;
  uint8_t hit;
};

struct Game {
  int8_t point[kPoints];
  int8_t whiteBar;
  int8_t blackBar;
  int8_t whiteOff;
  int8_t blackOff;
  uint8_t turn;
  uint8_t dice[4];
  uint8_t diceCount;
  int8_t lastFrom;
  int8_t lastTo;
  Outcome outcome;
};

inline uint8_t other(const uint8_t side) { return side == kWhite ? kBlack : kWhite; }

inline void start(Game& game) {
  for (int i = 0; i < kPoints; ++i) game.point[i] = 0;
  game.point[0] = 2;
  game.point[11] = 5;
  game.point[16] = 3;
  game.point[18] = 5;
  game.point[23] = -2;
  game.point[12] = -5;
  game.point[7] = -3;
  game.point[5] = -5;
  game.whiteBar = game.blackBar = game.whiteOff = game.blackOff = 0;
  game.turn = kWhite;
  game.diceCount = 0;
  game.lastFrom = game.lastTo = -2;
  game.outcome = Outcome::Running;
  for (int i = 0; i < 4; ++i) game.dice[i] = 0;
}

inline bool over(const Game& game) { return game.outcome != Outcome::Running; }

inline uint8_t score(const Game& game) {
  if (!over(game)) return 0;
  const bool whiteWon = game.outcome == Outcome::WhiteWins;
  if ((whiteWon ? game.blackOff : game.whiteOff) > 0) return 1;
  if ((whiteWon ? game.blackBar : game.whiteBar) > 0) return 3;
  const int first = whiteWon ? 18 : 0;
  for (int p = first; p < first + 6; ++p)
    if (whiteWon ? game.point[p] < 0 : game.point[p] > 0) return 3;
  return 2;
}
inline int onPoint(const Game& game, int point, uint8_t side) {
  const int value = game.point[point];
  return side == kWhite ? (value > 0 ? value : 0) : (value < 0 ? -value : 0);
}
inline int offCount(const Game& game, uint8_t side) { return side == kWhite ? game.whiteOff : game.blackOff; }
inline int barCount(const Game& game, uint8_t side) { return side == kWhite ? game.whiteBar : game.blackBar; }

inline bool canEnter(const Game& game, int point, uint8_t side) {
  if (point < 0 || point >= kPoints) return false;
  return side == kWhite ? game.point[point] >= -1 : game.point[point] <= 1;
}

inline bool allHome(const Game& game, uint8_t side) {
  if (barCount(game, side) != 0) return false;
  if (side == kWhite) {
    for (int i = 0; i < 18; ++i) if (game.point[i] > 0) return false;
  } else {
    for (int i = 6; i < kPoints; ++i) if (game.point[i] < 0) return false;
  }
  return true;
}

inline bool hasDie(const Game& game, uint8_t die) {
  for (int i = 0; i < game.diceCount; ++i) if (game.dice[i] == die) return true;
  return false;
}

inline bool legalDestination(const Game& game, int point, uint8_t side) {
  if (point < 0 || point >= kPoints) return false;
  return side == kWhite ? game.point[point] >= -1 : game.point[point] <= 1;
}

inline int moves(const Game& game, Move* out) {
  if (over(game) || game.diceCount == 0) return 0;
  int count = 0;
  const uint8_t side = game.turn;
  if (barCount(game, side) != 0) {
    for (int d = 0; d < game.diceCount && count < kMaxMoves; ++d) {
      const uint8_t die = game.dice[d];
      const int to = side == kWhite ? die - 1 : kPoints - die;
      if (die && canEnter(game, to, side))
        out[count++] = {kFromBar, static_cast<int8_t>(to), die,
                        static_cast<uint8_t>(game.point[to] == (side == kWhite ? -1 : 1))};
    }
    return count;
  }
  for (int from = 0; from < kPoints && count < kMaxMoves; ++from) {
    if (!onPoint(game, from, side)) continue;
    for (int d = 0; d < game.diceCount && count < kMaxMoves; ++d) {
      const uint8_t die = game.dice[d];
      if (!die) continue;
      const int to = side == kWhite ? from + die : from - die;
      if (to >= 0 && to < kPoints) {
        if (legalDestination(game, to, side))
          out[count++] = {static_cast<int8_t>(from), static_cast<int8_t>(to), die,
                          static_cast<uint8_t>(game.point[to] == (side == kWhite ? -1 : 1))};
      } else if (side == kWhite && to >= kPoints && allHome(game, side)) {
        bool exact = false;
        for (int p = 18; p < from; ++p) if (game.point[p] > 0) exact = true;
        if (to == kPoints || (to > kPoints && !exact))
          out[count++] = {static_cast<int8_t>(from), kBearOff, die, 0};
      } else if (side == kBlack && to < 0 && allHome(game, side)) {
        bool exact = false;
        for (int p = from + 1; p < 6; ++p) if (game.point[p] < 0) exact = true;
        if (to == -1 || (to < -1 && !exact))
          out[count++] = {static_cast<int8_t>(from), kBearOff, die, 0};
      }
    }
  }
  return count;
}

inline void consumeDie(Game& game, uint8_t die) {
  for (int i = 0; i < game.diceCount; ++i) {
    if (game.dice[i] != die) continue;
    for (int j = i; j + 1 < game.diceCount; ++j) game.dice[j] = game.dice[j + 1];
    --game.diceCount;
    return;
  }
}

inline bool play(Game& game, const Move& move) {
  if (over(game) || !game.diceCount || !hasDie(game, move.die)) return false;
  const uint8_t side = game.turn;
  const int direction = side == kWhite ? 1 : -1;
  if (move.from == kFromBar) {
    if (!barCount(game, side)) return false;
    const int to = side == kWhite ? move.die - 1 : kPoints - move.die;
    if (move.to != to || !canEnter(game, to, side)) return false;
  } else {
    if (move.from < 0 || move.from >= kPoints || !onPoint(game, move.from, side) || barCount(game, side))
      return false;
    if (move.to == kBearOff) {
      if (!allHome(game, side)) return false;
      if (side == kWhite) {
        if (move.from + move.die < kPoints) return false;
        if (move.from + move.die > kPoints)
          for (int p = 18; p < move.from; ++p) if (game.point[p] > 0) return false;
      } else {
        if (move.from - move.die >= 0) return false;
        if (move.from - move.die < -1)
          for (int p = move.from + 1; p < 6; ++p) if (game.point[p] < 0) return false;
      }
    } else {
      const int to = move.from + direction * move.die;
      if (move.to != to || !legalDestination(game, move.to, side)) return false;
    }
  }
  if (move.from == kFromBar) {
    const int to = move.to;
    if (game.point[to] == (side == kWhite ? -1 : 1)) {
      game.point[to] = side == kWhite ? 1 : -1;
      if (side == kWhite) ++game.blackBar; else ++game.whiteBar;
    } else game.point[to] += side == kWhite ? 1 : -1;
    if (side == kWhite) --game.whiteBar; else --game.blackBar;
  } else if (move.to == kBearOff) {
    game.point[move.from] += side == kWhite ? -1 : 1;
    if (side == kWhite) ++game.whiteOff; else ++game.blackOff;
  } else {
    game.point[move.from] += side == kWhite ? -1 : 1;
    if (game.point[move.to] == (side == kWhite ? -1 : 1)) {
      game.point[move.to] = side == kWhite ? 1 : -1;
      if (side == kWhite) ++game.blackBar; else ++game.whiteBar;
    } else game.point[move.to] += side == kWhite ? 1 : -1;
  }
  game.lastFrom = move.from;
  game.lastTo = move.to;
  consumeDie(game, move.die);
  if (game.whiteOff == 15) game.outcome = Outcome::WhiteWins;
  if (game.blackOff == 15) game.outcome = Outcome::BlackWins;
  if (!over(game)) {
    Move remaining[kMaxMoves];
    if (!game.diceCount || !moves(game, remaining)) {
      game.diceCount = 0;
      game.turn = other(side);
    }
  }
  return true;
}

inline void roll(Game& game, uint8_t a, uint8_t b) {
  if (over(game) || game.diceCount) return;
  const uint8_t dieA = a >= 1 && a <= 6 ? a : 1;
  const uint8_t dieB = b >= 1 && b <= 6 ? b : 1;
  if (dieA == dieB) {
    for (int i = 0; i < 4; ++i) game.dice[i] = dieA;
    game.diceCount = 4;
  } else {
    game.dice[0] = dieA;
    game.dice[1] = dieB;
    game.dice[2] = game.dice[3] = 0;
    game.diceCount = 2;
  }
  Move available[kMaxMoves];
  if (!moves(game, available)) {
    game.diceCount = 0;
    game.turn = other(game.turn);
    game.lastFrom = game.lastTo = kBlockedRoll;
  }
}

inline bool openingRoll(Game& game, uint8_t white, uint8_t black) {
  if (white < 1 || white > 6 || black < 1 || black > 6 || white == black) return false;
  game.turn = white > black ? kWhite : kBlack;
  roll(game, white, black);
  return true;
}

inline bool blockedRoll(const Game& game) {
  return !game.diceCount && game.lastFrom == kBlockedRoll && game.lastTo == kBlockedRoll;
}

inline bool plausible(const Game& game) {
  if (game.turn > kBlack || game.whiteBar < 0 || game.blackBar < 0 || game.whiteOff < 0 || game.blackOff < 0 ||
      game.whiteOff > 15 || game.blackOff > 15 || game.diceCount > 4)
    return false;
  int white = game.whiteOff + game.whiteBar;
  int black = game.blackOff + game.blackBar;
  for (int i = 0; i < kPoints; ++i) {
    if (game.point[i] < -15 || game.point[i] > 15) return false;
    if (game.point[i] > 0) white += game.point[i]; else black -= game.point[i];
  }
  for (int i = 0; i < game.diceCount; ++i) if (game.dice[i] < 1 || game.dice[i] > 6) return false;
  return white == 15 && black == 15 &&
         (game.outcome == Outcome::Running || game.outcome == Outcome::WhiteWins ||
          game.outcome == Outcome::BlackWins) &&
         (!blockedRoll(game) || (game.dice[0] >= 1 && game.dice[0] <= 6 && game.dice[1] >= 1 &&
                                 game.dice[1] <= 6));
}

}  // namespace backgammon
