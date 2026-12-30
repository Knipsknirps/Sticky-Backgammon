#include <Arduino.h>
#include <esp_system.h>

#include <cstdio>
#include <cstring>

#include "backgammon_core.h"
#include "backgammon_flow.h"
#include "sticky_battery.h"
#include "sticky_display.h"
#include "sticky_power.h"
#include "sticky_save.h"
#include "sticky_sleep_image.h"

namespace {
enum class Screen : uint8_t { Menu, Difficulty, HowTo, Stats, ConfirmReset, Board, Result, Error };

sticky::Display display;
sticky::Touch touch;
sticky::SaveStore store;
sticky::Battery battery;
sticky::PowerButton powerButton;
Screen screen = Screen::Menu;
backgammon::Game game{};
sticky::StoredState stored{};
uint8_t seat = backgammon::kWhite;
int8_t picked = -2;
bool hasSavedGame = false;
bool saveError = false;
bool storageReady = true;
bool resultRecorded = false;
bool sleepError = false;
bool batteryValid = false;
uint8_t batteryPercent = 0;
uint32_t lastBatteryRead = 0;
uint32_t lastAiMove = 0;
uint32_t passStartedAt = 0;
bool passActive = false;
bool dirty = true;
bool openingNotice = false;
bool openingPainted = false;
uint8_t openingWhite = 0, openingBlack = 0;
uint32_t openingShownAt = 0;
backgammon::Difficulty difficulty = backgammon::Difficulty::Easy;
backgammon::ComputerTurn computer;
using namespace sticky;

uint8_t die() { return static_cast<uint8_t>(esp_random() % 6 + 1); }

void drawButton(int x, int y, int w, int h, const char* label) {
  display.rect(x, y, w, h);
  display.fontText(x + 12, y + (h - toybox_20.advanceY) / 2, label, toybox_20);
}

void drawTriangle(int point) {
  const int x = pointX(point);
  const bool upper = point < 12;
  const int centerY = kBoardTop + kBoardHeight / 2;
  const int tipY = upper ? centerY - 1 : centerY;
  const int baseY = upper ? kBoardTop : kBoardTop + kBoardHeight - 1;
  const int height = abs(tipY - baseY);
  const int centerX = x + kPointWidth / 2;
  const int baseLeft = x;
  const int baseRight = x + kPointWidth - 1;
  const bool filled = (point & 1) == 0;

  for (int y = min(baseY, tipY); y <= max(baseY, tipY); ++y) {
    const int distance = upper ? tipY - y : y - tipY;
    const int halfWidth = (kPointWidth / 2) * distance / height;
    if (filled) {
      display.line(centerX - halfWidth, y, centerX + halfWidth, y);
    } else if (y == baseY) {
      display.line(baseLeft, y, baseRight, y);
    } else {
      display.pixel(centerX - halfWidth, y, sticky::kBlack);
      display.pixel(centerX + halfWidth, y, sticky::kBlack);
    }
  }
}

void drawChecker(int x, int y, bool white) {
  display.circle(x, y, 14, sticky::kWhite, true);
  display.circle(x, y, 12, sticky::kBlack, true);
  if (white) display.circle(x, y, 10, sticky::kWhite, true);
}

void frameRect(int x, int y, int width, int height, uint8_t color, int thickness) {
  for (int i = 0; i < thickness; ++i) {
    display.line(x + i, y + i, x + width - 1 - i, y + i, color);
    display.line(x + i, y + height - 1 - i, x + width - 1 - i, y + height - 1 - i, color);
    display.line(x + i, y + i, x + i, y + height - 1 - i, color);
    display.line(x + width - 1 - i, y + i, x + width - 1 - i, y + height - 1 - i, color);
  }
}

void drawMenu() {
  display.clear();
  display.rect(0, 0, 800, 70, sticky::kBlack, true);
  display.fontText(35, 0, "BACKGAMMON", toybox_30, sticky::kWhite);
  if (hasSavedGame) drawButton(55, 120, 690, 70, "CONTINUE GAME");
  drawButton(55, hasSavedGame ? 205 : 120, 690, 70, "PLAY");
  drawButton(55, hasSavedGame ? 290 : 205, 690, 70, "HOW TO PLAY");
  drawButton(55, hasSavedGame ? 375 : 290, 690, 70, "STATS");
  if (saveError) display.fontText(55, 450, "SAVE FAILED", toybox_10);
  if (sleepError) display.fontText(55, 450, "SLEEP FAILED", toybox_10);
  char status[24];
  if (batteryValid) snprintf(status, sizeof(status), "BATTERY %u%%", static_cast<unsigned>(batteryPercent));
  else snprintf(status, sizeof(status), "BATTERY --");
  display.fontText(745 - display.fontWidth(status, toybox_14), 452, status, toybox_14);
}

void drawStats() {
  display.clear();
  display.rect(0, 0, 800, 70, sticky::kBlack, true);
  display.fontText(35, 0, "STATS", toybox_30, sticky::kWhite);
  if (screen == Screen::ConfirmReset) {
    display.fontText(55, 105, "RESET ALL STATS?", toybox_20);
    drawButton(55, 205, 690, 70, "RESET");
    drawButton(55, 290, 690, 70, "CANCEL");
  } else {
    char text[48];
    snprintf(text, sizeof(text), "WON: %lu", static_cast<unsigned long>(stored.stats.won));
    display.fontText(55, 85, text, toybox_20);
    snprintf(text, sizeof(text), "LOST: %lu", static_cast<unsigned long>(stored.stats.lost));
    display.fontText(55, 135, text, toybox_20);
    snprintf(text, sizeof(text), "POINTS: %lu", static_cast<unsigned long>(stored.stats.points));
    display.fontText(55, 185, text, toybox_20);
    snprintf(text, sizeof(text), "CPU POINTS: %lu", static_cast<unsigned long>(stored.stats.opponentPoints));
    display.fontText(55, 235, text, toybox_20);
    drawButton(55, 310, 330, 60, "RESET");
    drawButton(415, 310, 330, 60, "DONE");
  }
  if (saveError) display.fontText(55, 400, "SAVE FAILED", toybox_14);
}

void drawDifficulty() {
  display.clear();
  display.rect(0, 0, 800, 70, sticky::kBlack, true);
  display.fontText(35, 0, "DIFFICULTY", toybox_30, sticky::kWhite);
  drawButton(55, 120, 690, 70, "EASY");
  drawButton(55, 205, 690, 70, "MEDIUM");
  drawButton(55, 290, 690, 70, "HARD");
}

void drawHowTo() {
  display.clear();
  display.rect(0, 0, 800, 70, sticky::kBlack, true);
  display.fontText(35, 0, "HOW TO PLAY", toybox_30, sticky::kWhite);
  const char* lines[] = {"MOVE:", "Roll, then tap a checker and a marked point.",
                         "White moves lower right; black upper right.", "HIT:",
                         "Hit a lone enemy onto the bar; re-enter first.", "BEAR OFF:",
                         "Bring all checkers home, then tap OFF."};
  for (int i = 0; i < 7; ++i) display.fontText(36, 76 + i * 42, lines[i], toybox_20);
  drawButton(36, 410, 728, 52, "DONE");
}

void drawBoard() {
  display.clear();
  display.rect(0, 0, 800, 70, sticky::kBlack, true);
  display.fontText(35, 0, "BACKGAMMON", toybox_30, sticky::kWhite);

  for (int p = 0; p < 24; ++p) drawTriangle(p);
  const int barX = kBoardLeft + (kBoardWidth - kBarWidth) / 2;
  for (int y = kBoardTop; y < kBoardTop + kBoardHeight; ++y)
    for (int x = barX; x < barX + kBarWidth; ++x)
      if (((x + y) & 3) == 0) display.pixel(x, y, sticky::kBlack);
  display.rect(kBoardLeft, kBoardTop, kBoardWidth, kBoardHeight);

  for (int p = 0; p < 24; ++p) {
    const int count = abs(game.point[p]);
    const bool upper = p < 12;
    const int spacing = count > 5 ? 136 / (count - 1) : 30;
    for (int n = 0; n < count; ++n) {
      const int cy = upper ? kBoardTop + 18 + n * spacing
                           : kBoardTop + kBoardHeight - 18 - n * spacing;
      drawChecker(pointX(p) + kPointWidth / 2, cy, game.point[p] > 0);
    }
  }

  const int whiteBar = game.whiteBar;
  const int blackBar = game.blackBar;
  const int whiteSpacing = whiteBar > 5 ? 136 / (whiteBar - 1) : 30;
  const int blackSpacing = blackBar > 5 ? 136 / (blackBar - 1) : 30;
  for (int n = 0; n < whiteBar; ++n)
    drawChecker(barX + kBarWidth / 2, kBoardTop + kBoardHeight / 2 - 18 - n * whiteSpacing, true);
  for (int n = 0; n < blackBar; ++n)
    drawChecker(barX + kBarWidth / 2, kBoardTop + kBoardHeight / 2 + 18 + n * blackSpacing, false);

  const int offY = kBoardTop + kBoardHeight / 2 - 16;
  if (picked >= backgammon::kFromBar) {
    int x = barX;
    int y = kBoardTop;
    int width = kBarWidth;
    int height = kBoardHeight;
    if (picked >= 0) {
      x = pointX(picked);
      y = picked < 12 ? kBoardTop : kBoardTop + kBoardHeight / 2;
      width = kPointWidth;
      height = kBoardHeight / 2;
    }
    frameRect(x, y, width, height, sticky::kWhite, 5);
    frameRect(x, y, width, height, sticky::kBlack, 2);
    backgammon::Move moves[backgammon::kMaxMoves];
    const int count = backgammon::moves(game, moves);
    for (int i = 0; i < count; ++i) {
      if (moves[i].from != picked) continue;
      if (moves[i].to == backgammon::kBearOff) {
        frameRect(kBoardLeft + kBoardWidth, offY, 54, 28, sticky::kBlack, 2);
        display.fontText(kBoardLeft + kBoardWidth + 3, offY + 2, "OFF", toybox_10);
      } else {
        const int dest = moves[i].to;
        const int cy = dest < 12 ? kBoardTop + kBoardHeight / 2 - 18
                                  : kBoardTop + kBoardHeight / 2 + 18;
        display.circle(pointX(dest) + kPointWidth / 2, cy, 9, sticky::kWhite, true);
        display.circle(pointX(dest) + kPointWidth / 2, cy, 6, sticky::kBlack, true);
      }
    }
  }

  if (computer.active() && computer.destination() >= 0 &&
      computer.destination() < backgammon::kPoints) {
    const int dest = computer.destination();
    const int y = dest < 12 ? kBoardTop : kBoardTop + kBoardHeight / 2;
    frameRect(pointX(dest), y, kPointWidth, kBoardHeight / 2, sticky::kWhite, 5);
    frameRect(pointX(dest), y, kPointWidth, kBoardHeight / 2, sticky::kBlack, 2);
  } else if (computer.active() && computer.destination() == backgammon::kBearOff) {
    frameRect(kBoardLeft + kBoardWidth, offY, 54, 28, sticky::kBlack, 2);
    display.fontText(kBoardLeft + kBoardWidth + 3, offY + 2, "OFF", toybox_10);
  }

  char status[40];
  const bool yourTurn = game.turn == seat && !computer.active();
  if (backgammon::over(game)) {
    snprintf(status, sizeof(status), "GAME OVER");
  } else if (openingNotice) {
    snprintf(status, sizeof(status), "OPENING: WHITE %d  BLACK %d", openingWhite, openingBlack);
  } else if (saveError) {
    snprintf(status, sizeof(status), "SAVE FAILED");
  } else if (passActive) {
    snprintf(status, sizeof(status), "YOU PASS: %d %d", game.dice[0], game.dice[1]);
  } else if (computer.passed()) {
    snprintf(status, sizeof(status), "CPU PASSES: %d %d", computer.dieA(), computer.dieB());
  } else if (!yourTurn) {
    int used = snprintf(status, sizeof(status), "CPU DICE");
    for (int i = 0; i < game.diceCount && used > 0 && used < static_cast<int>(sizeof(status)); ++i)
      used += snprintf(status + used, sizeof(status) - used, " %d", static_cast<int>(game.dice[i]));
    if (!game.diceCount && computer.active() && computer.destination() == -2)
      snprintf(status, sizeof(status), "CPU DICE %d %d", computer.dieA(), computer.dieB());
    else if (!game.diceCount) snprintf(status, sizeof(status), "CPU TURN DONE");
  } else if (!game.diceCount) {
    snprintf(status, sizeof(status), "YOUR TURN: ROLL");
  } else {
    int used = snprintf(status, sizeof(status), "DICE");
    for (int i = 0; i < game.diceCount && used > 0 && used < static_cast<int>(sizeof(status)); ++i)
      used += snprintf(status + used, sizeof(status) - used, " %d", static_cast<int>(game.dice[i]));
  }
  const bool canRoll = !backgammon::over(game) && !openingNotice && !passActive && yourTurn && !game.diceCount;
  const EpdFontData& statusFont = (game.diceCount || !yourTurn || openingNotice) &&
      display.fontWidth(status, toybox_20) <= 500 ? toybox_20 : toybox_10;
  const int statusWidth = display.fontWidth(status, statusFont);
  const int statusX = canRoll ? 430 - statusWidth / 2 : 730 - statusWidth;
  display.fontText(statusX, 430, status, statusFont);
  if (openingNotice && saveError) display.fontText(55, 74, "SAVE FAILED", toybox_10);
  char off[20];
  snprintf(off, sizeof(off), "OFF %d / %d", static_cast<int>(game.whiteOff), static_cast<int>(game.blackOff));
  display.fontText(kBoardLeft, 429, off, toybox_20);
  if (canRoll) {
    display.rect(660, 426, 120, 40, sticky::kBlack, true);
    display.fontText(660 + (120 - display.fontWidth("ROLL", toybox_14)) / 2,
                     426 + (40 - toybox_14.advanceY) / 2, "ROLL", toybox_14, sticky::kWhite);
  }
  if (backgammon::over(game)) {
    display.rect(0, 70, 800, 410, sticky::kWhite, true);
    const char* result = game.outcome == backgammon::Outcome::WhiteWins ? "YOU WIN" : "THEY WIN";
    display.fontText((800 - display.fontWidth(result, toybox_30)) / 2, 150, result, toybox_30);
    char points[24];
    snprintf(points, sizeof(points), "%u POINT%s", static_cast<unsigned>(backgammon::score(game)),
             backgammon::score(game) == 1 ? "" : "S");
    display.fontText((800 - display.fontWidth(points, toybox_20)) / 2, 230, points, toybox_20);
    drawButton(36, 340, 728, 52, "AGAIN");
    drawButton(36, 404, 728, 52, "DONE");
    if (saveError) display.fontText(36, 290, "SAVE FAILED", toybox_14);
  }
}

void draw() {
  if (!dirty) return;
  dirty = false;
  if (screen == Screen::Menu) drawMenu();
  else if (screen == Screen::Stats || screen == Screen::ConfirmReset) drawStats();
  else if (screen == Screen::Difficulty) drawDifficulty();
  else if (screen == Screen::HowTo) drawHowTo();
  else if (screen == Screen::Board || screen == Screen::Result) drawBoard();
  else {
    display.clear();
    display.fontText(90, 130, "FIRMWARE ERROR", toybox_20);
    display.fontText(100, 230, "CHECK DISPLAY AND TOUCH", toybox_20);
    drawButton(310, 355, 180, 60, "MENU");
  }
  if (!display.refresh()) dirty = true;
  else if (screen == Screen::Board && openingNotice && !openingPainted) {
    openingPainted = true;
    openingShownAt = millis();
  }
}

void persistGame() {
  if (!storageReady) {
    saveError = true;
    Serial.println("Backgammon storage unavailable");
    return;
  }
  sticky::StoredState next = stored;
  if (backgammon::over(game)) {
    if (resultRecorded) return;
    const uint32_t points = backgammon::score(game);
    const bool won = game.outcome == backgammon::Outcome::WhiteWins;
    uint32_t& games = won ? next.stats.won : next.stats.lost;
    uint32_t& total = won ? next.stats.points : next.stats.opponentPoints;
    if (games == UINT32_MAX || total > UINT32_MAX - points) {
      saveError = true;
      Serial.println("Backgammon statistics overflow");
      return;
    }
    ++games;
    total += points;
    next.hasGame = 0;
  } else {
    next.saved = {1, game, difficulty};
    next.hasGame = 1;
  }
  saveError = !store.save(next);
  if (!saveError) {
    stored = next;
    hasSavedGame = stored.hasGame;
    resultRecorded = backgammon::over(game);
  }
  if (saveError) {
    hasSavedGame = false;
    Serial.println("Backgammon save failed");
  }
}

void startSolo() {
  seat = backgammon::kWhite;
  picked = -2;
  computer.reset();
  passActive = false;
  resultRecorded = false;
  backgammon::start(game);
  do { openingWhite = die(); openingBlack = die(); } while (openingWhite == openingBlack);
  backgammon::openingRoll(game, openingWhite, openingBlack);
  openingNotice = true;
  openingPainted = false;
  persistGame();
  screen = Screen::Board;
  dirty = true;
}

void finishMove() {
  picked = -2;
  persistGame();
  if (backgammon::over(game)) screen = Screen::Result;
  dirty = true;
}

bool isLegalSource(int point) {
  backgammon::Move moves[backgammon::kMaxMoves];
  const int count = backgammon::moves(game, moves);
  for (int i = 0; i < count; ++i) if (moves[i].from == point) return true;
  return false;
}

void tap(int x, int y) {
  if (screen == Screen::Menu) {
    if (x < 55 || x >= 745) return;
    if (hasSavedGame && y >= 120 && y < 190) {
      game = stored.saved.game;
      difficulty = stored.saved.difficulty;
      seat = backgammon::kWhite;
      picked = -2;
      computer.reset();
      passActive = false;
      openingNotice = false;
      resultRecorded = false;
      screen = Screen::Board;
    }
    else if (y >= (hasSavedGame ? 205 : 120) && y < (hasSavedGame ? 275 : 190)) screen = Screen::Difficulty;
    else if (y >= (hasSavedGame ? 290 : 205) && y < (hasSavedGame ? 360 : 275)) screen = Screen::HowTo;
    else if (y >= (hasSavedGame ? 375 : 290) && y < (hasSavedGame ? 445 : 360)) screen = Screen::Stats;
    else return;
    dirty = true;
    return;
  }
  if (screen == Screen::Stats) {
    if (y < 310 || y >= 370) return;
    if (x >= 55 && x < 385) screen = Screen::ConfirmReset;
    else if (x >= 415 && x < 745) screen = Screen::Menu;
    else return;
    dirty = true;
    return;
  }
  if (screen == Screen::ConfirmReset) {
    if (x < 55 || x >= 745) return;
    if (y >= 205 && y < 275) {
      sticky::StoredState next = stored;
      next.stats = {};
      if (!storageReady || !store.save(next)) {
        saveError = true;
        Serial.println("Backgammon statistics reset failed");
      } else {
        stored = next;
        saveError = false;
        screen = Screen::Stats;
      }
    } else if (y >= 290 && y < 360) screen = Screen::Stats;
    else return;
    dirty = true;
    return;
  }
  if (screen == Screen::Difficulty) {
    if (x < 55 || x >= 745) return;
    if (y >= 120 && y < 190) difficulty = backgammon::Difficulty::Easy;
    else if (y >= 205 && y < 275) difficulty = backgammon::Difficulty::Medium;
    else if (y >= 290 && y < 360) difficulty = backgammon::Difficulty::Hard;
    else return;
    startSolo();
    return;
  }
  if (screen == Screen::HowTo) {
    if (x >= 36 && x < 764 && y >= 410 && y < 462) {
      screen = Screen::Menu;
      dirty = true;
    }
    return;
  }
  if (screen == Screen::Result) {
    if (saveError) {
      persistGame();
      dirty = true;
      if (saveError) return;
    }
    if (x >= 36 && x < 764 && y >= 340 && y < 392) screen = Screen::Difficulty;
    else if (x >= 36 && x < 764 && y >= 404 && y < 456) screen = Screen::Menu;
    else return;
    dirty = true;
    return;
  }
  if (screen == Screen::Error) {
    if (y > 340 && y < 440) {
      screen = Screen::Menu;
      dirty = true;
    }
    return;
  }
  if (screen != Screen::Board || backgammon::over(game)) return;
  if (computer.active() || passActive || openingNotice) return;
  const bool yourTurn = game.turn == seat;
  if (!yourTurn) return;
  if (x >= 660 && x < 780 && y >= 426 && y < 466 && game.diceCount == 0) {
    backgammon::roll(game, die(), die());
    if (backgammon::blockedRoll(game)) {
      passActive = true;
      passStartedAt = millis();
    }
    persistGame();
    dirty = true;
    return;
  }
  const int point = sticky::pointAt(x, y);
  if (picked == -2) {
    if (isLegalSource(point)) {
      picked = static_cast<int8_t>(point);
      dirty = true;
    }
    return;
  }
  backgammon::Move available[backgammon::kMaxMoves];
  const int count = backgammon::moves(game, available);
  for (int i = 0; i < count; ++i) {
    if (available[i].from == picked && available[i].to == point && backgammon::play(game, available[i])) {
      finishMove();
      return;
    }
  }
  const int8_t next = isLegalSource(point) ? static_cast<int8_t>(point) : -2;
  if (next != picked) {
    picked = next;
    dirty = true;
  }
}

void computerTurn() {
  if (screen != Screen::Board || (!computer.active() && game.turn == seat) || backgammon::over(game)) return;
  if (millis() - lastAiMove < 1200) return;
  lastAiMove = millis();
  const bool starting = !computer.active();
  const backgammon::Game before = game;
  const auto step = computer.advance(game, starting ? die() : 0, starting ? die() : 0, difficulty);
  if (memcmp(&before, &game, sizeof(game)) != 0) persistGame();
  picked = static_cast<int8_t>(computer.selected());
  if (step == backgammon::ComputerTurn::Step::Error) {
    Serial.println("Computer could not play selected move");
    screen = Screen::Error;
  } else if (backgammon::over(game)) {
    screen = Screen::Result;
  }
  dirty = true;
}

void readBattery() {
  uint8_t percent = 0;
  const bool valid = battery.percent(percent);
  if (valid != batteryValid || (valid && percent != batteryPercent)) dirty = true;
  batteryValid = valid;
  if (valid) batteryPercent = percent;
  lastBatteryRead = millis();
}

void sleepNow() {
  if (screen == Screen::Board || (screen == Screen::Result && saveError)) {
    persistGame();
    if (saveError) {
      dirty = true;
      return;
    }
  }
  if (!sticky::drawSleepImage(display)) {
    sleepError = true;
    screen = Screen::Menu;
    dirty = true;
    return;
  }
  if (!display.refresh(true)) {
    sleepError = true;
    screen = Screen::Menu;
    dirty = true;
    return;
  }
  if (!sticky::enterDeepSleep()) {
    sleepError = true;
    if (!touch.begin()) {
      Serial.println("Touch restart after sleep failure failed");
      screen = Screen::Error;
    } else {
      screen = Screen::Menu;
    }
    dirty = true;
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  const bool holdsReleased = sticky::releasePowerHolds();
  sticky::powerLatchOn();
  if (!holdsReleased) Serial.println("Could not release power holds");
  pinMode(sticky::kPowerButton, INPUT_PULLUP);
  if (!sticky::confirmWake()) {
    if (!sticky::enterDeepSleep()) sleepError = true;
  }
  randomSeed(esp_random());
  pinMode(4, INPUT_PULLUP);
  pinMode(5, INPUT_PULLUP);
  pinMode(6, INPUT_PULLUP);
  battery.begin();
  if (!display.begin() || !touch.begin()) {
    screen = Screen::Error;
    dirty = true;
    return;
  }
  stored = {};
  const auto loaded = store.load(stored);
  storageReady = loaded != sticky::LoadResult::Error;
  hasSavedGame = loaded == sticky::LoadResult::Loaded && stored.hasGame;
  saveError = loaded == sticky::LoadResult::Error;
  if (saveError) Serial.println("Backgammon save could not be read");
  screen = Screen::Menu;
  openingNotice = false;
  readBattery();
  dirty = true;
}

void loop() {
  if (powerButton.released()) {
    sleepNow();
    draw();
    delay(25);
    return;
  }
  if (screen == Screen::Menu && millis() - lastBatteryRead >= 60000) readBattery();
  if (openingNotice && openingPainted && millis() - openingShownAt >= 2200) {
    openingNotice = false;
    dirty = true;
  }
  if (passActive && millis() - passStartedAt >= 1800) {
    passActive = false;
    dirty = true;
  }
  if (screen == Screen::Board && !openingNotice && !passActive &&
      (computer.active() || game.turn != seat)) computerTurn();
  uint16_t x = 0, y = 0;
  const TouchEvent event = touch.read(x, y);
  if (event == TouchEvent::Tap) tap(x, y);
  else if (event == TouchEvent::Back && screen != Screen::Menu) {
    if (screen == Screen::Result && saveError) {
      persistGame();
      dirty = true;
      if (saveError) {
        draw();
        delay(25);
        return;
      }
    }
    if (screen == Screen::Board && saveError) persistGame();
    computer.reset();
    picked = -2;
    passActive = false;
    openingNotice = false;
    screen = screen == Screen::ConfirmReset ? Screen::Stats : Screen::Menu;
    dirty = true;
  }
  if (digitalRead(5) == LOW && screen == Screen::Board && game.diceCount == 0 && game.turn == seat)
    tap(680, 450);
  draw();
  delay(25);
}
