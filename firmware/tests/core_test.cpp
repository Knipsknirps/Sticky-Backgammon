#include <cassert>
#include <cstdint>
#include <cstring>

#include "backgammon_core.h"
#include "backgammon_flow.h"
#include "crossplay_protocol.h"
#include "crossplay_state.h"
#include "sticky_geometry.h"
#include "sticky_gesture.h"

int main() {
  uint16_t x = 0, y = 0;
  sticky::touchToPanel(479, 799, x, y);
  assert(x == 0 && y == 479);
  sticky::touchToPanel(0, 0, x, y);
  assert(x == 799 && y == 0);
  sticky::touchToPanel(239, 399, x, y);
  assert(x == 400 && y == 239);
  sticky::touchToPanel(150, 399, x, y);
  assert(x == 400 && y >= 120 && y < 190);
  sticky::touchToPanel(320, 399, x, y);
  assert(x == 400 && y >= 290 && y < 360);
  sticky::touchToPanel(450, 119, x, y);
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

  crossplay::SharedGame shared{};
  backgammon::start(shared.game);
  shared.id[0] = 1;
  shared.whiteDie = 6;
  shared.blackDie = 1;
  assert(sizeof(shared) == 53);
  uint8_t packet[crossplay::kMaxPacket]{};
  const size_t size = crossplay::encode(packet, crossplay::kState, crossplay::kGameId, 0x1234, 0xA5,
                                        reinterpret_cast<const uint8_t*>(&shared), sizeof(shared));
  assert(size == 65);
  assert(memcmp(packet, "XLNK", 4) == 0);
  assert(packet[4] == 1 && packet[5] == crossplay::kState);
  assert(packet[6] == 0x04 && packet[7] == 0x0C);
  assert(packet[8] == 0x34 && packet[9] == 0x12);
  assert(packet[10] == 53 && packet[11] == 0xA5);

  crossplay::PacketView view{};
  assert(crossplay::decode(packet, size, view));
  assert(view.type == crossplay::kState && view.gameId == crossplay::kGameId);
  assert(view.sequence == 0x1234 && view.toss == 0xA5 && view.length == sizeof(shared));
  assert(memcmp(view.payload, &shared, sizeof(shared)) == 0);
  assert(!crossplay::decode(packet, size - 1, view));
  packet[0] = 'Y';
  assert(!crossplay::decode(packet, size, view));
  assert(crossplay::encode(packet, crossplay::kState, crossplay::kGameId, 1, 0, packet,
                           static_cast<uint8_t>(crossplay::kMaxPayload + 1)) == 0);

  crossplay::SharedGame host{};
  backgammon::start(host.game);
  host.id[0] = 1;
  host.whiteDie = 6;
  host.blackDie = 1;
  host.senderSeat = backgammon::kWhite;
  host.exchange = crossplay::kOffer;
  assert(backgammon::openingRoll(host.game, host.whiteDie, host.blackDie));
  crossplay::SharedGame client{};
  crossplay::SyncStage hostStage = crossplay::SyncStage::Answer;
  crossplay::SyncStage clientStage = crossplay::SyncStage::Offer;
  assert(crossplay::synchronize(client, host, backgammon::kBlack, false, clientStage) ==
         crossplay::SyncAction::SendAnswer);
  client.senderSeat = backgammon::kBlack;
  client.exchange = crossplay::kAnswer;
  assert(crossplay::synchronize(host, client, backgammon::kWhite, false, hostStage) ==
         crossplay::SyncAction::SendLive);
  assert(hostStage == crossplay::SyncStage::Ready);
  host.senderSeat = backgammon::kWhite;
  host.exchange = crossplay::kLive;
  assert(crossplay::synchronize(client, host, backgammon::kBlack, false, clientStage) ==
         crossplay::SyncAction::SendReady);
  client.senderSeat = backgammon::kBlack;
  client.exchange = crossplay::kReady;
  assert(crossplay::synchronize(host, client, backgammon::kWhite, false, hostStage) ==
         crossplay::SyncAction::Finish);
  assert(memcmp(&host.game, &client.game, sizeof(host.game)) == 0);
  crossplay::advanceRevision(host);
  assert(crossplay::revision(host) == 1);
}
