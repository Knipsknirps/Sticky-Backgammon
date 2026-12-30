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

void pressPower() {
  sim::buttonDown[0] = true;
  loop();
  sim::now += 60;
  loop();
  sim::buttonDown[0] = false;
  loop();
  sim::now += 60;
  loop();
}

void checkSleepImage() {
  const uint8_t* bmp = sticky_orb_start;
  const bool indexOneWhite = bmp[58] + bmp[59] + bmp[60] > bmp[54] + bmp[55] + bmp[56];
  for (int y = 0; y < 800; ++y) {
    const uint8_t* row = bmp + 62 + (799 - y) * 60;
    for (int x = 0; x < 480; ++x) {
      const bool bit = (row[x / 8] & (0x80 >> (x & 7))) != 0;
      assert(blackPixel(799 - y, x) == (bit != indexOneWhite));
    }
  }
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
  assert(sim::refreshModes.size() == 1 && sim::refreshModes[0] == 0xF7);
  display.refresh();
  assert(sim::refreshModes.size() == 1);
  for (int i = 0; i < 40; ++i) {
    display.pixel(799, 479, i % 2 ? sticky::kWhite : sticky::kBlack);
    display.refresh();
  }
  assert(sim::refreshModes.size() == 41);
  for (size_t i = 1; i <= 40; ++i) assert(sim::refreshModes[i] == 0xFF);
  display.pixel(799, 479, sticky::kBlack);
  display.refresh();
  assert(sim::refreshModes[41] == 0xF7);
  display.refresh(true);
  assert(sim::refreshModes[42] == 0xF7);
  sim::displayBusy = true;
  display.pixel(799, 479, sticky::kWhite);
  assert(!display.refresh());
  sim::displayBusy = false;
  assert(display.refresh() && sim::refreshModes.back() == 0xF7);
  assert(batteryValid && batteryPercent == 75);
  sim::batteryFailure = true;
  readBattery();
  assert(!batteryValid);
  sim::batteryFailure = false;
  sim::batteryPercent = 101;
  readBattery();
  assert(!batteryValid);
  sim::batteryPercent = 42;
  readBattery();
  assert(batteryValid && batteryPercent == 42);
  tapScreen(400, 240);
  assert(screen == Screen::HowTo);
  swipeBack();
  assert(screen == Screen::Menu);
  tapScreen(400, 155);
  assert(screen == Screen::Difficulty);
  tapScreen(400, 325);
  assert(screen == Screen::Board);
  assert(difficulty == backgammon::Difficulty::Hard);
  assert(hasSavedGame && sim::preferences.count("state"));
  const auto opening = game;
  sim::storageFailure = true;
  pressPower();
  assert(screen == Screen::Board && saveError && !sim::deepSleep);
  sim::storageFailure = false;
  try {
    pressPower();
    assert(false && "sleep must not return");
  } catch (const SimDeepSleep&) {}
  assert(sim::deepSleep && !saveError && stored.hasGame &&
         std::memcmp(&opening, &stored.saved.game, sizeof(game)) == 0);
  assert(sim::refreshModes.back() == 0xF7);
  checkSleepImage();
  const size_t refreshCount = sim::refreshModes.size();
  sim::deepSleep = false;
  sim::wakeCause = ESP_SLEEP_WAKEUP_EXT1;
  sim::buttonDown[0] = true;
  sim::buttonReleaseAt = sim::now + 200;
  try {
    setup();
    assert(false && "short wake press must return to sleep");
  } catch (const SimDeepSleep&) {}
  assert(sim::deepSleep && sim::refreshModes.size() == refreshCount);
  sim::deepSleep = false;
  sim::buttonDown[0] = true;
  sim::buttonReleaseAt = sim::now + sticky::kWakeHoldMs + 100;
  setup();
  assert(!sim::deepSleep && screen == Screen::Menu && hasSavedGame);
  sim::wakeCause = 0;
  tapScreen(400, 155);
  assert(screen == Screen::Board && std::memcmp(&opening, &game, sizeof(game)) == 0);
  sim::sleepFailure = true;
  pressPower();
  assert(!sim::deepSleep && sleepError && screen == Screen::Menu && hasSavedGame);
  sim::sleepFailure = false;
  sleepError = false;
  tapScreen(400, 155);
  assert(screen == Screen::Board && std::memcmp(&opening, &game, sizeof(game)) == 0);
  swipeBack();
  assert(screen == Screen::Menu && hasSavedGame);
  tapScreen(400, 410);
  assert(screen == Screen::Stats);
  tapScreen(200, 340);
  tapScreen(400, 240);
  assert(screen == Screen::Stats && hasSavedGame);
  tapScreen(500, 340);
  assert(screen == Screen::Menu);
  tapScreen(400, 155);
  assert(screen == Screen::Board && std::memcmp(&opening, &game, sizeof(game)) == 0);

  int rolls = 0, movesPlayed = 0, computerSteps = 0;
  bool checkedDice = false, leftMove = false, rightMove = false, interrupted = false, rebooted = false;
  bool computerRebooted = false, computerSlept = false;
  for (int iterations = 0; iterations < 3000 && !backgammon::over(game); ++iterations) {
    assert(screen == Screen::Board);
    if (game.turn != seat || computer.active()) {
      sim::now += 1200;
      loop();
      ++computerSteps;
      if (!computerSlept && computer.active() && game.turn != seat && game.diceCount > 0) {
        const auto before = game;
        lastAiMove = sim::now;
        try {
          pressPower();
          assert(false && "sleep must not return");
        } catch (const SimDeepSleep&) {}
        assert(sim::deepSleep && std::memcmp(&before, &stored.saved.game, sizeof(game)) == 0);
        sim::deepSleep = false;
        sim::wakeCause = ESP_SLEEP_WAKEUP_EXT1;
        sim::buttonDown[0] = true;
        sim::buttonReleaseAt = sim::now + sticky::kWakeHoldMs + 100;
        setup();
        sim::wakeCause = 0;
        lastAiMove = sim::now;
        tapScreen(400, 155);
        assert(screen == Screen::Board && std::memcmp(&before, &game, sizeof(game)) == 0);
        computerSlept = true;
      }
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
  assert(checkedDice && leftMove && rightMove && interrupted && rebooted && computerRebooted && computerSlept &&
         rolls > 0 && movesPlayed > 0 && computerSteps > 0);
  assert(!hasSavedGame && !stored.hasGame);
  assert(stored.stats.won + stored.stats.lost == 1);
  assert(stored.stats.points + stored.stats.opponentPoints == backgammon::score(game));
  const auto once = stored.stats;
  persistGame();
  assert(std::memcmp(&once, &stored.stats, sizeof(once)) == 0);
  resultRecorded = false;
  sim::storageFailure = true;
  persistGame();
  assert(saveError && std::memcmp(&once, &stored.stats, sizeof(once)) == 0);
  sim::storageFailure = false;
  persistGame();
  assert(!saveError && stored.stats.won + stored.stats.lost == 2);
  swipeBack();
  assert(screen == Screen::Menu);
  const auto recorded = stored.stats;
  setup();
  assert(stored.stats.won == recorded.won && stored.stats.lost == recorded.lost &&
         stored.stats.points == recorded.points && stored.stats.opponentPoints == recorded.opponentPoints);
  tapScreen(400, 325);
  assert(screen == Screen::Stats);
  tapScreen(200, 340);
  assert(screen == Screen::ConfirmReset);
  tapScreen(400, 240);
  assert(screen == Screen::Stats && stored.stats.won == 0 && stored.stats.lost == 0 &&
         stored.stats.points == 0 && stored.stats.opponentPoints == 0);
  setup();
  assert(stored.stats.won == 0 && stored.stats.lost == 0 && stored.stats.points == 0);
  game = {};
  game.whiteOff = 15;
  game.point[0] = -15;
  game.outcome = backgammon::Outcome::WhiteWins;
  resultRecorded = false;
  persistGame();
  assert(stored.stats.won == 1 && stored.stats.points == 2);
  game = {};
  game.blackOff = 15;
  game.whiteBar = 15;
  game.outcome = backgammon::Outcome::BlackWins;
  resultRecorded = false;
  persistGame();
  assert(stored.stats.lost == 1 && stored.stats.opponentPoints == 3);
  setup();
  assert(stored.stats.won == 1 && stored.stats.points == 2 &&
         stored.stats.lost == 1 && stored.stats.opponentPoints == 3);
  sim::preferences["state"] = {1, 2, 3};
  sticky::StoredState invalid{};
  assert(store.load(invalid) == sticky::LoadResult::Error);
  sim::preferences.clear();
  sticky::SavedGame legacy{};
  legacy.version = 1;
  backgammon::start(legacy.game);
  legacy.difficulty = backgammon::Difficulty::Medium;
  const auto* legacyBytes = reinterpret_cast<const unsigned char*>(&legacy);
  sim::preferences["game"] = std::vector<unsigned char>(legacyBytes, legacyBytes + sizeof(legacy));
  assert(store.load(invalid) == sticky::LoadResult::Loaded && invalid.hasGame &&
         invalid.saved.difficulty == backgammon::Difficulty::Easy);
  sticky::StoredState oldState{};
  oldState.version = 1;
  oldState.hasGame = 1;
  oldState.saved = legacy;
  oldState.saved.difficulty = backgammon::Difficulty::Hard;
  oldState.stats.won = 7;
  const auto* oldBytes = reinterpret_cast<const unsigned char*>(&oldState);
  sim::preferences["state"] = std::vector<unsigned char>(oldBytes, oldBytes + sizeof(oldState));
  assert(store.load(invalid) == sticky::LoadResult::Loaded && invalid.version == 2 &&
         invalid.stats.won == 7 && invalid.saved.difficulty == backgammon::Difficulty::Medium);
  invalid.saved.difficulty = backgammon::Difficulty::Hard;
  assert(store.save(invalid));
  assert(store.load(invalid) == sticky::LoadResult::Loaded &&
         invalid.saved.difficulty == backgammon::Difficulty::Hard);
  sim::preferences.clear();
  storageReady = true;
  for (uint8_t first = backgammon::kWhite; first <= backgammon::kBlack; ++first) {
    do { startSolo(); } while (game.turn != first);
    const auto initial = game;
    assert(openingWhite != openingBlack && openingWhite == game.dice[0] &&
           openingBlack == game.dice[1] &&
           (openingWhite > openingBlack) == (game.turn == backgammon::kWhite));
    sim::displayBusy = true;
    draw();
    assert(openingNotice && !openingPainted && dirty);
    sim::now += 3000;
    sim::displayBusy = false;
    loop();
    assert(openingNotice && openingPainted && !computer.active() &&
           std::memcmp(&initial, &game, sizeof(game)) == 0);
    const auto noticeFrame = sim::frame;
    const uint8_t original = openingWhite;
    openingWhite = openingWhite == 6 ? 1 : openingWhite + 1;
    dirty = true;
    draw();
    assert(noticeFrame != sim::frame);
    openingWhite = original;
    dirty = true;
    draw();
    tapScreen(pointX(18) + kPointWidth / 2, 380);
    assert(openingNotice && picked == -2 && !computer.active() &&
           std::memcmp(&initial, &game, sizeof(game)) == 0);
    sim::now = openingShownAt + 2199;
    loop();
    assert(openingNotice && !computer.active());
    sim::now = openingShownAt + 2200;
    loop();
    assert(!openingNotice);
    assert(first == backgammon::kWhite ? !computer.active() : computer.active());
  }
  sim::storageFailure = true;
  assert(store.load(invalid) == sticky::LoadResult::Error);
  assert(!store.save(invalid));
  sim::storageFailure = false;
  std::printf("Firmware simulator: completed game, %d rolls, %d player moves, %d computer steps.\n",
              rolls, movesPlayed, computerSteps);
}
