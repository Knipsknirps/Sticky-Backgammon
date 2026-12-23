#pragma once

#include <cstring>

#include "crossplay_protocol.h"

namespace crossplay {

enum class SyncStage : uint8_t { Offer, Answer, Live, Ready, Done };
enum class SyncAction : uint8_t { Reject, SendAnswer, SendLive, SendReady, Finish };

inline uint32_t revision(const SharedGame& state) {
  return static_cast<uint32_t>(state.revision[0]) | (static_cast<uint32_t>(state.revision[1]) << 8) |
         (static_cast<uint32_t>(state.revision[2]) << 16) | (static_cast<uint32_t>(state.revision[3]) << 24);
}

inline void advanceRevision(SharedGame& state) {
  uint32_t next = revision(state) + 1;
  for (uint8_t& byte : state.revision) {
    byte = static_cast<uint8_t>(next);
    next >>= 8;
  }
}

inline bool validShared(const SharedGame& state) {
  if (!backgammon::plausible(state.game) || state.senderSeat > backgammon::kBlack ||
      state.whiteDie < 1 || state.whiteDie > 6 || state.blackDie < 1 || state.blackDie > 6 ||
      state.whiteDie == state.blackDie || state.exchange > kReady)
    return false;
  for (uint8_t byte : state.id)
    if (byte != 0) return true;
  return false;
}

inline bool reconcile(SharedGame& local, const SharedGame& incoming) {
  if (!validShared(local) || !validShared(incoming) ||
      memcmp(local.id, incoming.id, sizeof(local.id)) != 0)
    return false;
  const uint32_t ours = revision(local);
  const uint32_t theirs = revision(incoming);
  if (ours == theirs &&
      (memcmp(&local.game, &incoming.game, sizeof(backgammon::Game)) != 0 ||
       local.whiteDie != incoming.whiteDie || local.blackDie != incoming.blackDie))
    return false;
  if (theirs > ours) local = incoming;
  return true;
}

inline SyncAction synchronize(SharedGame& local, const SharedGame& incoming, uint8_t seat, bool resume,
                              SyncStage& stage) {
  if (!validShared(incoming) || backgammon::over(incoming.game) || seat > backgammon::kBlack ||
      incoming.senderSeat != backgammon::other(seat))
    return SyncAction::Reject;
  if (stage == SyncStage::Offer && incoming.exchange == kOffer) {
    if (resume) {
      if (!reconcile(local, incoming)) return SyncAction::Reject;
    } else {
      local = incoming;
    }
    stage = SyncStage::Live;
    return SyncAction::SendAnswer;
  }
  if (stage == SyncStage::Answer && incoming.exchange == kAnswer) {
    if (!reconcile(local, incoming)) return SyncAction::Reject;
    stage = local.game.turn == seat ? SyncStage::Ready : SyncStage::Done;
    return SyncAction::SendLive;
  }
  if (stage == SyncStage::Live && incoming.exchange == kLive) {
    if (!reconcile(local, incoming)) return SyncAction::Reject;
    stage = SyncStage::Done;
    return local.game.turn == seat ? SyncAction::Finish : SyncAction::SendReady;
  }
  if (stage == SyncStage::Ready && incoming.exchange == kReady) {
    if (!reconcile(local, incoming)) return SyncAction::Reject;
    stage = SyncStage::Done;
    return SyncAction::Finish;
  }
  return SyncAction::Reject;
}

}  // namespace crossplay
