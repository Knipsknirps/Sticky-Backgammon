#include <cassert>
#include <cstdint>
#include <cstring>

#include "backgammon_core.h"
#include "backgammon_flow.h"
#include "sticky_geometry.h"
#include "sticky_gesture.h"

int maximumOff(const backgammon::Game& game, uint8_t side) {
  if (game.turn != side || backgammon::over(game) || !game.diceCount)
    return backgammon::offCount(game, side);
  backgammon::Move available[backgammon::kMaxMoves];
  const int count = backgammon::moves(game, available);
  int best = backgammon::offCount(game, side);
  for (int i = 0; i < count; ++i) {
    auto next = game;
    if (backgammon::play(next, available[i])) {
      const int value = maximumOff(next, side);
      if (value > best) best = value;
    }
  }
  return best;
}

int main() {
  uint16_t x = 0, y = 0;
  sticky::touchToPanel(479, 799, x, y);
  assert(x == 799 && y == 479);
  sticky::touchToPanel(0, 0, x, y);
  assert(x == 0 && y == 0);
  sticky::touchToPanel(239, 399, x, y);
  assert(x == 399 && y == 239);
  sticky::touchToPanel(150, 399, x, y);
  assert(x == 399 && y >= 120 && y < 190);
  sticky::touchToPanel(320, 399, x, y);
  assert(x == 399 && y >= 290 && y < 360);
  sticky::touchToPanel(450, 680, x, y);
  assert(x >= 660 && x < 780 && y >= 426 && y < 466);
  sticky::TouchGesture gesture;
  gesture.contact(50, 150, 100);
  gesture.contact(52, 151, 150);
  assert(gesture.release(200, x, y) == sticky::TouchEvent::Tap && x == 52 && y == 151);
  gesture.contact(10, 200, 300);
  gesture.contact(120, 205, 400);
  assert(gesture.release(450, x, y) == sticky::TouchEvent::Back);
  gesture.contact(300, 200, 500);
  gesture.contact(400, 200, 600);
  assert(gesture.release(650, x, y) == sticky::TouchEvent::None);
  gesture.contact(10, 200, 700);
  gesture.contact(120, 200, 1500);
  assert(gesture.release(1501, x, y) == sticky::TouchEvent::None);
  gesture.contact(100, 100, 1600);
  gesture.cancel();
  gesture.contact(100, 100, 1650);
  assert(gesture.release(1700, x, y) == sticky::TouchEvent::None);
  gesture.contact(100, 100, 1800);
  assert(gesture.release(1900, x, y) == sticky::TouchEvent::Tap);
  for (int p = 0; p < backgammon::kPoints; ++p) {
    const int center = sticky::pointX(p) + sticky::kPointWidth / 2;
    assert(sticky::pointAt(center, p < 12 ? 100 : 400) == p);
  }
  assert(sticky::pointAt(400, 100) == backgammon::kFromBar);
  assert(sticky::pointAt(750, 250) == backgammon::kBearOff);
  assert(sticky::pointAt(53, 100) == -2);

  backgammon::Game game{};
  backgammon::start(game);
  assert(sizeof(game) == 37);
  assert(game.point[0] == 2 && game.point[11] == 5 && game.point[16] == 3 && game.point[18] == 5);
  assert(game.point[23] == -2 && game.point[12] == -5 && game.point[7] == -3 && game.point[5] == -5);

  assert(backgammon::openingRoll(game, 6, 1));
  assert(game.turn == backgammon::kWhite && game.diceCount == 2 && game.dice[0] == 6 && game.dice[1] == 1);
  backgammon::Move moves[backgammon::kMaxMoves];
  assert(backgammon::moves(game, moves) > 0);
  backgammon::ComputerTurn computer;
  for (int i = 0; i < 12 && (computer.active() || game.turn == backgammon::kWhite); ++i) {
    assert(computer.advance(game, 1, 2, backgammon::Difficulty::Hard) !=
           backgammon::ComputerTurn::Step::Error);
  }
  assert(!computer.active() && game.turn == backgammon::kBlack);

  game = {};
  game.turn = backgammon::kBlack;
  game.point[0] = game.point[2] = game.point[3] = -1;
  game.point[12] = 1;
  game.blackOff = 12;
  game.whiteOff = 14;
  game.dice[0] = 2;
  game.diceCount = 1;
  assert(backgammon::plausible(game) && backgammon::safeBearOff(game, backgammon::kBlack));
  backgammon::Move medium{}, hard{};
  assert(backgammon::chooseComputerMove(game, backgammon::Difficulty::Medium, medium));
  assert(backgammon::chooseComputerMove(game, backgammon::Difficulty::Hard, hard));
  assert(medium.from == 2 && medium.to == 0 && hard.from == 3 && hard.to == 1);
  auto mediumResult = game;
  auto hardResult = game;
  assert(backgammon::play(mediumResult, medium) && backgammon::play(hardResult, hard));
  assert(backgammon::bearOffScore(hardResult, backgammon::kBlack) >
         backgammon::bearOffScore(mediumResult, backgammon::kBlack));
  game.point[12] = 0;
  game.point[4] = 1;
  assert(!backgammon::safeBearOff(game, backgammon::kBlack));
  assert(backgammon::chooseComputerMove(game, backgammon::Difficulty::Medium, medium));
  assert(backgammon::chooseComputerMove(game, backgammon::Difficulty::Hard, hard));
  assert(std::memcmp(&medium, &hard, sizeof(hard)) == 0);

  game = {};
  game.turn = backgammon::kWhite;
  game.point[23] = game.point[21] = game.point[20] = 1;
  game.point[11] = -1;
  game.whiteOff = 12;
  game.blackOff = 14;
  game.dice[0] = 2;
  game.diceCount = 1;
  assert(backgammon::plausible(game));
  assert(backgammon::chooseComputerMove(game, backgammon::Difficulty::Hard, hard));
  assert(hard.from == 20 && hard.to == 22);

  for (uint8_t a = 1; a <= 6; ++a) {
    for (uint8_t b = a; b <= 6; ++b) {
      auto next = game;
      next.diceCount = 0;
      backgammon::roll(next, a, b);
      uint8_t home[6] = {1, 0, 1, 1, 0, 0};
      const uint8_t dice[] = {a, b, a, b};
      assert(backgammon::futureBearOff(home, dice, a == b ? 4 : 2) ==
             maximumOff(next, backgammon::kWhite) - game.whiteOff);
    }
  }

  backgammon::start(game);
  game.point[1] = -1;
  game.point[12] = -4;
  game.dice[0] = 1;
  game.diceCount = 1;
  assert(backgammon::plausible(game));
  assert(backgammon::play(game, {0, 1, 1, 1}));
  assert(game.point[0] == 1 && game.point[1] == 1 && game.blackBar == 1);
  assert(backgammon::plausible(game));

  backgammon::start(game);
  game.whiteBar = 1;
  game.point[0] = 1;
  game.dice[0] = 1;
  game.diceCount = 1;
  assert(backgammon::moves(game, moves) == 1 && moves[0].from == backgammon::kFromBar);
  assert(backgammon::play(game, moves[0]));
  assert(game.whiteBar == 0 && game.point[0] == 2);

  backgammon::start(game);
  backgammon::roll(game, 3, 3);
  assert(game.diceCount == 4 && game.dice[0] == 3 && game.dice[3] == 3);

  game = {};
  game.outcome = backgammon::Outcome::WhiteWins;
  assert(backgammon::score(game) == 2);
  game.blackOff = 1;
  game.blackBar = 1;
  assert(backgammon::score(game) == 1);
  game.blackOff = 0;
  assert(backgammon::score(game) == 3);
  game.blackBar = 0;
  game.point[18] = -1;
  assert(backgammon::score(game) == 3);
  game.point[18] = 0;
  game.point[17] = -1;
  assert(backgammon::score(game) == 2);
  game = {};
  game.outcome = backgammon::Outcome::BlackWins;
  game.point[5] = 1;
  assert(backgammon::score(game) == 3);
  game.point[5] = 0;
  game.point[6] = 1;
  assert(backgammon::score(game) == 2);
  game.whiteBar = 1;
  assert(backgammon::score(game) == 3);
  game.whiteOff = 1;
  assert(backgammon::score(game) == 1);
  game.outcome = backgammon::Outcome::Running;
  assert(backgammon::score(game) == 0);
}
