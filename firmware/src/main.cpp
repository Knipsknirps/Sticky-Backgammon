#include <Arduino.h>
#include <esp_system.h>

#include <cstring>

#include "backgammon_core.h"
#include "crossplay_link.h"
#include "sticky_display.h"

namespace {
enum class Screen : uint8_t { Menu, Searching, Board, Result, Error };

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

uint8_t die() { return static_cast<uint8_t>(esp_random() % 6 + 1); }

void drawButton(int x, int y, int w, int h, const char* label) {
  display.rect(x, y, w, h);
  display.text(x + 9, y + 9, label, 3);
}

void drawMenu() {
  display.clear();
  display.text(52, 38, "STICKY BACKGAMMON", 6);
  display.line(52, 88, 748, 88);
  display.text(150, 142, "SEEED RETERMINAL", 4);
  drawButton(155, 225, 210, 78, "SOLO");
  drawButton(435, 225, 210, 78, "NEARBY");
  display.text(85, 375, "WHITE MOVES UP THE POINTS", 3);
  display.text(170, 410, "TAP TO SELECT AND MOVE", 3);
}

void drawBoard() {
  display.clear();
  display.text(25, 18, nearby ? "BACKGAMMON NEARBY" : "BACKGAMMON SOLO", 4);
  display.text(560, 18, game.turn == seat ? "YOUR TURN" : "WAIT", 3);
  display.line(25, 56, 775, 56);
  display.rect(35, 67, 730, 365);
  display.line(35, 250, 765, 250);
  for (int p = 0; p < 24; ++p) {
    const int x = 66 + (p % 12) * 61;
    const bool upper = p >= 12;
    const int tipY = upper ? 212 : 284;
    const int baseY = upper ? 70 : 430;
    const uint8_t shade = (p & 1) ? sticky::kBlack : sticky::kWhite;
    const int dir = upper ? 1 : -1;
    for (int step = 0; step < 6; ++step) {
      const int px = x + dir * step * 4;
      display.line(x - 19 + step * 7, baseY, px, tipY, shade);
    }
    const int count = abs(game.point[p]);
    const uint8_t checkerColor = game.point[p] > 0 ? sticky::kWhite : sticky::kBlack;
    for (int n = 0; n < count && n < 5; ++n) {
      const int cy = upper ? 82 + n * 25 : 417 - n * 25;
      display.circle(x, cy, 10, sticky::kBlack);
      if (checkerColor == sticky::kWhite) display.circle(x, cy, 8, sticky::kWhite, true);
      if (picked == p) display.circle(x, cy, 12, sticky::kBlack);
    }
    display.text(x - 5, upper ? 222 : 277, String(p).c_str(), 1);
    if (game.point[p] && abs(game.point[p]) > 5) {
      display.rect(x - 9, upper ? 194 : 260, 18, 15);
      display.text(x - 6, upper ? 198 : 264, String(abs(game.point[p])).c_str(), 1);
    }
  }
  display.rect(381, 204, 38, 92, sticky::kBlack, true);
  display.text(380, 225, "BAR", 2, sticky::kWhite);
  if (game.whiteBar) display.text(378, 270, String(game.whiteBar).c_str(), 2, sticky::kWhite);
  if (game.blackBar) display.text(378, 208, String(game.blackBar).c_str(), 2, sticky::kWhite);
  display.rect(690, 238, 65, 25, sticky::kWhite, true);
  display.rect(690, 238, 65, 25);
  display.text(704, 244, "OFF", 2);

  display.text(42, 442, "W", 3);
  display.text(68, 442, String(game.whiteOff).c_str(), 3);
  display.text(150, 442, "B", 3);
  display.text(176, 442, String(game.blackOff).c_str(), 3);
  if (game.diceCount) {
    display.text(260, 442, "DICE", 3);
    for (int i = 0; i < game.diceCount; ++i)
      display.rect(337 + i * 42, 438, 34, 34, sticky::kBlack, true),
      display.text(346 + i * 42, 446, String(game.dice[i]).c_str(), 2, sticky::kWhite);
  } else {
    drawButton(305, 438, 125, 34, "ROLL");
  }
  if (backgammon::over(game)) {
    display.rect(230, 170, 340, 90, sticky::kWhite, true);
    display.rect(230, 170, 340, 90);
    display.text(275, 190, game.outcome == backgammon::Outcome::WhiteWins ? "WHITE WINS" : "BLACK WINS", 4);
  }
  display.text(526, 450, "MENU", 3);
}

void draw() {
  if (!dirty) return;
  dirty = false;
  if (screen == Screen::Menu) drawMenu();
  else if (screen == Screen::Board || screen == Screen::Result) drawBoard();
  else {
    display.clear();
    display.text(90, 130, screen == Screen::Searching ? "SEARCHING FOR PLAYER" : "FIRMWARE ERROR", 5);
    display.text(100, 230, screen == Screen::Searching ? "OPEN CROSSPLAY NEARBY" : "CHECK DISPLAY AND TOUCH", 3);
    drawButton(310, 355, 180, 60, "MENU");
  }
  display.refresh();
}

void startSolo() {
  nearby = false;
  syncActive = false;
  seat = backgammon::kWhite;
  picked = -2;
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

int pointAt(int x, int y) {
  if (x < 35 || x >= 765 || y < 67 || y >= 432) return -2;
  const int col = (x - 35) / 61;
  if (col < 0 || col >= 12) return -2;
  const int row = y < 250 ? 1 : 0;
  return row * 12 + col;
}

void tap(int x, int y) {
  if (screen == Screen::Menu) {
    if (y > 210 && y < 320 && x > 130 && x < 390) startSolo();
    else if (y > 210 && y < 320 && x > 410 && x < 670) startNearby();
    dirty = true;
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
  const bool yourTurn = nearby ? crossplayLink.myTurn() : game.turn == seat;
  if (x > 510 && y > 435) {
    if (nearby) crossplayLink.leave();
    nearby = false;
    screen = Screen::Menu;
    dirty = true;
    return;
  }
  if (!yourTurn) return;
  if (x > 300 && x < 450 && y > 435 && game.diceCount == 0) {
    const uint8_t beforeTurn = game.turn;
    backgammon::roll(game, die(), die());
    if (nearby) crossplay::advanceRevision(shared);
    if (game.turn != beforeTurn && nearby) sendState(crossplay::kLive);
    dirty = true;
    return;
  }
  int point = -2;
  if (x > 365 && x < 435 && y > 200 && y < 300)
    point = backgammon::kFromBar;
  else if (x > 680 && x < 760 && y > 238 && y < 264)
    point = backgammon::kBearOff;
  else
    point = pointAt(x, y);
  if (picked == -2) {
    if (isLegalSource(point)) picked = static_cast<int8_t>(point);
    dirty = true;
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
  if (isLegalSource(point)) picked = static_cast<int8_t>(point);
  else picked = -2;
  dirty = true;
}

void computerTurn() {
  if (nearby || screen != Screen::Board || game.turn == seat || backgammon::over(game)) return;
  if (millis() - lastAiMove < 650) return;
  lastAiMove = millis();
  if (!game.diceCount) {
    backgammon::roll(game, die(), die());
    dirty = true;
    return;
  }
  backgammon::Move options[backgammon::kMaxMoves];
  const int count = backgammon::moves(game, options);
  if (!count) return;
  const int choice = esp_random() % count;
  if (backgammon::play(game, options[choice])) {
    if (backgammon::over(game)) screen = Screen::Result;
    dirty = true;
  }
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
  if (digitalRead(6) == LOW && screen != Screen::Menu) {
    if (nearby) crossplayLink.leave();
    nearby = false;
    screen = Screen::Menu;
    dirty = true;
  }
  if (screen == Screen::Board && syncActive && millis() - syncStartedAt >= 10000) {
    crossplayLink.leave();
    nearby = false;
    syncActive = false;
    screen = Screen::Error;
    dirty = true;
  }
  if (screen == Screen::Board && syncActive) {
    draw();
    delay(20);
    return;
  }
  if (screen == Screen::Board && !nearby && game.turn != seat) computerTurn();
  uint16_t x = 0, y = 0;
  if (touch.read(x, y)) tap(x, y);
  if (digitalRead(4) == LOW && screen == Screen::Menu) startSolo();
  if (digitalRead(5) == LOW && screen == Screen::Board && game.diceCount == 0 && game.turn == seat)
    tap(350, 450);
  draw();
  delay(25);
}
