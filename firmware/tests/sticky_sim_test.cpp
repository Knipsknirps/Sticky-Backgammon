#include <cassert>
#include <cstdio>
#include <cstring>

#include "../src/main.cpp"

namespace {

void contact(int x, int y) {
  // The simulated sensor follows the orientation reported on the device.
  sim::rawX = static_cast<uint16_t>(y * 479 / 480);
  sim::rawY = static_cast<uint16_t>(x * 799 / 800);
  sim::status = 0x81;
  loop();
}

void release() {
  sim::status = 0x80;
  loop();
}

void tapScreen(int x, int y) {
  contact(x, y);
  release();
}

void swipeBack() {
  contact(20, 200);
  contact(180, 200);
  release();
}

void pointCoordinates(int point, int& x, int& y) {
  if (point == backgammon::kFromBar) {
    x = 400;
    y = 200;
  } else if (point == backgammon::kBearOff) {
    x = 770;
    y = 250;
  } else {
    x = sticky::pointX(point) + sticky::kPointWidth / 2;
    y = point < 12 ? 125 : 380;
  }
}

bool blackPixel(int x, int y) {
  assert(sim::frame.size() == 800 * 480 / 8);
  const size_t index = static_cast<size_t>(y) * 100 + 99 - x / 8;
  return (sim::frame[index] & (1u << (x & 7))) == 0;
}

void checkDiceTextPosition() {
  assert(screen == Screen::Board && game.diceCount > 0);
  const int width = display.fontWidth("DICE", toybox_20);
  assert(width > display.fontWidth("DICE", toybox_10));
  int blackRight = 0, blackCenter = 0;
  for (int y = 430; y < 475; ++y) {
    for (int x = 250; x < 450; ++x) blackCenter += blackPixel(x, y);
    for (int x = 530; x < 730; ++x) blackRight += blackPixel(x, y);
  }
  assert(blackCenter == 0 && blackRight > 100);
  if (const char* path = std::getenv("STICKY_SIM_SCREENSHOT")) {
    FILE* file = std::fopen(path, "wb");
    assert(file);
    std::fprintf(file, "P5\n800 480\n255\n");
    for (int y = 0; y < 480; ++y)
      for (int x = 0; x < 800; ++x) std::fputc(blackPixel(x, y) ? 0 : 255, file);
    assert(std::fclose(file) == 0);
  }
}

}  // namespace

int main() {
  setup();
  loop();
  assert(screen == Screen::Menu);
  tapScreen(400, 240);
  assert(screen == Screen::HowTo);
  swipeBack();
  assert(screen == Screen::Menu);
  tapScreen(400, 155);
  assert(screen == Screen::Difficulty);
  tapScreen(400, 155);
  assert(screen == Screen::Board);
  assert(hasSavedGame && !sim::savedGame.empty());
  const auto opening = game;
  swipeBack();
  assert(screen == Screen::Menu && hasSavedGame);
  tapScreen(400, 155);
  assert(screen == Screen::Board && std::memcmp(&opening, &game, sizeof(game)) == 0);

  int rolls = 0, movesPlayed = 0, computerSteps = 0;
  bool checkedDice = false, leftMove = false, rightMove = false, interrupted = false, rebooted = false;
  bool computerRebooted = false;
  for (int iterations = 0; iterations < 3000 && !backgammon::over(game); ++iterations) {
    assert(screen == Screen::Board);
    if (game.turn != seat || computer.active()) {
      sim::now += 1200;
      loop();
      ++computerSteps;
      if (!computerRebooted && computer.active() && game.turn != seat && game.diceCount > 0) {
        const auto before = game;
        computer.reset();
        game = {};
        hasSavedGame = false;
        setup();
        assert(hasSavedGame && screen == Screen::Menu);
        lastAiMove = sim::now;
        tapScreen(400, 155);
        assert(screen == Screen::Board && std::memcmp(&before, &game, sizeof(game)) == 0);
        computerRebooted = true;
      }
      continue;
    }
    if (!game.diceCount) {
      const auto before = game;
      tapScreen(720, 446);
      assert(std::memcmp(&before, &game, sizeof(game)) != 0);
      ++rolls;
      continue;
    }
    if (!checkedDice) {
      checkDiceTextPosition();
      checkedDice = true;
    }
    backgammon::Move available[backgammon::kMaxMoves];
    const int count = backgammon::moves(game, available);
    assert(count > 0);
    auto move = available[count - 1];
    for (int i = 0; i < count; ++i) {
      if (available[i].from == move.from && available[i].to == move.to) {
        move = available[i];
        break;
      }
    }
    auto expected = game;
    assert(backgammon::play(expected, move));
    int x, y;
    pointCoordinates(move.from, x, y);
    if (move.from >= 0) {
      leftMove |= x < 400;
      rightMove |= x > 400;
    }
    tapScreen(x, y);
    assert(picked == move.from);
    pointCoordinates(move.to, x, y);
    tapScreen(x, y);
    assert(std::memcmp(&expected, &game, sizeof(game)) == 0);
    ++movesPlayed;
    if (!interrupted && game.turn == seat && game.diceCount > 0) {
      const auto before = game;
      swipeBack();
      assert(screen == Screen::Menu && hasSavedGame);
      tapScreen(400, 155);
      assert(screen == Screen::Board && std::memcmp(&before, &game, sizeof(game)) == 0);
      interrupted = true;
    }
    if (interrupted && !rebooted) {
      const auto before = game;
      computer.reset();
      game = {};
      hasSavedGame = false;
      setup();
      assert(hasSavedGame && screen == Screen::Menu);
      tapScreen(400, 155);
      assert(screen == Screen::Board && std::memcmp(&before, &game, sizeof(game)) == 0);
      rebooted = true;
    }
  }
  assert(backgammon::over(game) && screen == Screen::Result);
  assert(checkedDice && leftMove && rightMove && interrupted && rebooted && computerRebooted &&
         rolls > 0 && movesPlayed > 0 && computerSteps > 0);
  assert(!hasSavedGame && sim::savedGame.empty());
  swipeBack();
  assert(screen == Screen::Menu);
  sim::savedGame = {1, 2, 3};
  sticky::SavedGame invalid{};
  assert(store.load(invalid) == sticky::LoadResult::Error);
  sim::savedGame.clear();
  sim::storageFailure = true;
  assert(store.load(invalid) == sticky::LoadResult::Error);
  backgammon::start(game);
  assert(!store.save(game, backgammon::Difficulty::Easy));
  assert(!store.clear());
  sim::storageFailure = false;
  std::printf("Firmware simulator: completed game, %d rolls, %d player moves, %d computer steps.\n",
              rolls, movesPlayed, computerSteps);
}
