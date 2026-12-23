#include <Arduino.h>
#include <esp_system.h>

#include <cstdio>
#include <cstring>

#include "backgammon_core.h"
#include "backgammon_flow.h"
#include "crossplay_link.h"
#include "sticky_display.h"

namespace {
enum class Screen : uint8_t { Menu, Difficulty, HowTo, Searching, Board, Result, Error };

sticky::Display display;
sticky::Touch touch;
crossplay::Link crossplayLink;
Screen screen = Screen::Menu;
backgammon::Game game{};
crossplay::SharedGame shared{};
uint8_t seat = backgammon::kWhite;
int8_t picked = -2;
bool nearby = false;
bool syncActive = false;
crossplay::SyncStage syncStage = crossplay::SyncStage::Offer;
uint32_t syncStartedAt = 0;
uint32_t lastAiMove = 0;
bool dirty = true;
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
  drawButton(55, 120, 690, 70, "PLAY");
  drawButton(55, 205, 690, 70, "PLAY NEARBY");
  drawButton(55, 290, 690, 70, "HOW TO PLAY");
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
  display.rect(kBoardLeft + kBoardWidth, offY, 54, 28);
  display.fontText(kBoardLeft + kBoardWidth + 3, offY + 2, "OFF", toybox_10);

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
      } else {
        const int dest = moves[i].to;
        const int cy = dest < 12 ? kBoardTop + kBoardHeight / 2 - 18
                                  : kBoardTop + kBoardHeight / 2 + 18;
        display.circle(pointX(dest) + kPointWidth / 2, cy, 9, sticky::kWhite, true);
        display.circle(pointX(dest) + kPointWidth / 2, cy, 6, sticky::kBlack, true);
      }
    }
  }

  char status[40];
  const bool yourTurn = nearby ? crossplayLink.myTurn() : game.turn == seat;
  if (backgammon::over(game)) {
    snprintf(status, sizeof(status), "GAME OVER");
  } else if (!yourTurn) {
    snprintf(status, sizeof(status), nearby ? "OPPONENT TURN" : "CPU TURN");
  } else if (!game.diceCount) {
    snprintf(status, sizeof(status), "YOUR TURN: ROLL");
  } else {
    int used = snprintf(status, sizeof(status), "DICE");
    for (int i = 0; i < game.diceCount && used > 0 && used < static_cast<int>(sizeof(status)); ++i)
      used += snprintf(status + used, sizeof(status) - used, " %d", static_cast<int>(game.dice[i]));
  }
  const bool canRoll = !backgammon::over(game) && yourTurn && !game.diceCount;
  const EpdFontData& statusFont = game.diceCount || !yourTurn ? toybox_20 : toybox_10;
  const int statusWidth = display.fontWidth(status, statusFont);
  const int statusX = canRoll ? 430 - statusWidth / 2 : 730 - statusWidth;
  display.fontText(statusX, 430, status, statusFont);
  char off[20];
  snprintf(off, sizeof(off), "OFF %d / %d", static_cast<int>(game.whiteOff), static_cast<int>(game.blackOff));
  display.fontText(kBoardLeft, 429, off, toybox_20);
  if (canRoll) {
    display.rect(660, 426, 120, 40, sticky::kBlack, true);
    display.fontText(660 + (120 - display.fontWidth("ROLL", toybox_14)) / 2,
                     426 + (40 - toybox_14.advanceY) / 2, "ROLL", toybox_14, sticky::kWhite);
  }
  if (backgammon::over(game)) {
    display.rect(230, 170, 340, 90, sticky::kWhite, true);
    display.rect(230, 170, 340, 90);
    display.fontText(275, 190, game.outcome == backgammon::Outcome::WhiteWins ? "WHITE WINS" : "BLACK WINS", toybox_20);
  }
}

void draw() {
  if (!dirty) return;
  dirty = false;
  if (screen == Screen::Menu) drawMenu();
  else if (screen == Screen::Difficulty) drawDifficulty();
  else if (screen == Screen::HowTo) drawHowTo();
  else if (screen == Screen::Board || screen == Screen::Result) drawBoard();
  else {
    display.clear();
    display.fontText(90, 130, screen == Screen::Searching ? "SEARCHING FOR PLAYER" : "FIRMWARE ERROR", toybox_20);
    display.fontText(100, 230, screen == Screen::Searching ? "OPEN CROSSPLAY NEARBY" : "CHECK DISPLAY AND TOUCH", toybox_20);
    drawButton(310, 355, 180, 60, "MENU");
  }
  display.refresh();
}

void startSolo() {
  nearby = false;
  syncActive = false;
  seat = backgammon::kWhite;
  picked = -2;
  computer.reset();
  backgammon::start(game);
  uint8_t white, black;
  do { white = die(); black = die(); } while (white == black);
  backgammon::openingRoll(game, white, black);
  screen = Screen::Board;
  dirty = true;
}

bool sendState(uint8_t exchange) {
  shared.game = game;
  shared.senderSeat = seat;
  shared.exchange = exchange;
  if (!crossplayLink.submit(shared)) return false;
  return true;
}

void startNearby() {
  if (!crossplayLink.begin()) {
    screen = Screen::Error;
  } else {
    nearby = true;
    syncActive = false;
    picked = -2;
    screen = Screen::Searching;
  }
  dirty = true;
}

bool synchronize(const crossplay::SharedGame& incoming) {
  const crossplay::SyncAction action = crossplay::synchronize(shared, incoming, seat, false, syncStage);
  if (action == crossplay::SyncAction::Reject) return false;
  game = shared.game;
  if (action == crossplay::SyncAction::SendAnswer && !sendState(crossplay::kAnswer)) return false;
  if (action == crossplay::SyncAction::SendLive && !sendState(crossplay::kLive)) return false;
  if (action == crossplay::SyncAction::SendReady && !sendState(crossplay::kReady)) return false;
  if (syncStage == crossplay::SyncStage::Done) syncActive = false;
  dirty = true;
  return true;
}

void handleLink() {
  crossplayLink.update();
  if (crossplayLink.searching()) screen = Screen::Searching;
  if (crossplayLink.ended()) {
    crossplayLink.leave();
    nearby = false;
    syncActive = false;
    screen = Screen::Menu;
    dirty = true;
    return;
  }
  if (crossplayLink.matched() && screen == Screen::Searching) {
    seat = crossplayLink.goesFirst() ? backgammon::kWhite : backgammon::kBlack;
    backgammon::start(game);
    syncStage = crossplayLink.goesFirst() ? crossplay::SyncStage::Answer : crossplay::SyncStage::Offer;
    syncActive = true;
    syncStartedAt = millis();
    screen = Screen::Board;
    if (crossplayLink.goesFirst()) {
      do {
        shared = {};
        for (uint8_t& byte : shared.id) byte = static_cast<uint8_t>(esp_random());
        shared.id[0] |= 1;
        shared.whiteDie = die();
        shared.blackDie = die();
      } while (shared.whiteDie == shared.blackDie);
      backgammon::openingRoll(game, shared.whiteDie, shared.blackDie);
      shared.game = game;
      shared.exchange = crossplay::kOffer;
      shared.senderSeat = seat;
      sendState(crossplay::kOffer);
    }
    dirty = true;
  }
  crossplay::SharedGame arriving{};
  if (crossplayLink.takeIncoming(arriving)) {
    if (syncActive) {
      if (!synchronize(arriving)) {
        crossplayLink.leave();
        nearby = false;
        syncActive = false;
        screen = Screen::Error;
      }
    } else if (crossplay::validShared(arriving) && arriving.exchange == crossplay::kLive &&
               !memcmp(shared.id, arriving.id, sizeof(shared.id)) &&
               crossplay::revision(arriving) > crossplay::revision(shared) && arriving.senderSeat != seat &&
               (backgammon::over(arriving.game) || arriving.game.turn == seat)) {
      shared = arriving;
      game = arriving.game;
      picked = -2;
      if (backgammon::over(game)) screen = Screen::Result;
      dirty = true;
    }
  }
}

void finishMove() {
  picked = -2;
  if (nearby) {
    crossplay::advanceRevision(shared);
    if (game.turn != seat || backgammon::over(game)) sendState(crossplay::kLive);
  }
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
    if (y >= 120 && y < 190) screen = Screen::Difficulty;
    else if (y >= 205 && y < 275) { startNearby(); return; }
    else if (y >= 290 && y < 360) screen = Screen::HowTo;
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
  if (screen == Screen::Searching || screen == Screen::Error || screen == Screen::Result) {
    if (y > 340 && y < 440) {
      if (nearby) crossplayLink.leave();
      nearby = false;
      screen = Screen::Menu;
      dirty = true;
    }
    return;
  }
  if (screen != Screen::Board || backgammon::over(game)) return;
  if (!nearby && computer.active()) return;
  const bool yourTurn = nearby ? crossplayLink.myTurn() : game.turn == seat;
  if (!yourTurn) return;
  if (x >= 660 && x < 780 && y >= 426 && y < 466 && game.diceCount == 0) {
    const uint8_t beforeTurn = game.turn;
    backgammon::roll(game, die(), die());
    if (nearby) crossplay::advanceRevision(shared);
    if (game.turn != beforeTurn && nearby) sendState(crossplay::kLive);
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
  if (nearby || screen != Screen::Board || (!computer.active() && game.turn == seat) || backgammon::over(game)) return;
  if (millis() - lastAiMove < 1200) return;
  lastAiMove = millis();
  const bool starting = !computer.active();
  const auto step = computer.advance(game, starting ? die() : 0, starting ? die() : 0, difficulty);
  picked = static_cast<int8_t>(computer.selected());
  if (step == backgammon::ComputerTurn::Step::Error) {
    Serial.println("Computer could not play selected move");
    screen = Screen::Error;
  } else if (backgammon::over(game)) {
    screen = Screen::Result;
  }
  dirty = true;
}
}  // namespace

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  pinMode(4, INPUT_PULLUP);
  pinMode(5, INPUT_PULLUP);
  pinMode(6, INPUT_PULLUP);
  if (!display.begin() || !touch.begin()) {
    screen = Screen::Error;
    dirty = true;
    return;
  }
  screen = Screen::Menu;
  dirty = true;
}

void loop() {
  if (nearby) handleLink();
  if (screen == Screen::Board && syncActive && millis() - syncStartedAt >= 10000) {
    crossplayLink.leave();
    nearby = false;
    syncActive = false;
    screen = Screen::Error;
    dirty = true;
  }
  if (screen == Screen::Board && !syncActive && !nearby && (computer.active() || game.turn != seat)) computerTurn();
  uint16_t x = 0, y = 0;
  const TouchEvent event = touch.read(x, y);
  if (event == TouchEvent::Tap && !syncActive) tap(x, y);
  else if (event == TouchEvent::Back && screen != Screen::Menu) {
    if (nearby) crossplayLink.leave();
    nearby = false;
    syncActive = false;
    screen = Screen::Menu;
    dirty = true;
  }
  if (digitalRead(4) == LOW && screen == Screen::Menu) {
    screen = Screen::Difficulty;
    dirty = true;
  }
  if (digitalRead(5) == LOW && screen == Screen::Board && game.diceCount == 0 && game.turn == seat)
    tap(680, 450);
  draw();
  delay(25);
}
