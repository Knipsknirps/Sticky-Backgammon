#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "backgammon_core.h"

namespace crossplay {

constexpr uint16_t kGameId = 0x0C04;
constexpr uint16_t kResumeGameId = 0x0C05;
constexpr uint8_t kVersion = 1;
constexpr size_t kHeaderSize = 12;
constexpr size_t kMaxPayload = 192;
constexpr size_t kMaxPacket = kHeaderSize + kMaxPayload;
constexpr uint8_t kHello = 1, kJoin = 2, kState = 3, kAck = 4, kBye = 5, kSay = 6, kSayAck = 7;
constexpr uint8_t kOffer = 0, kAnswer = 1, kLive = 2, kReady = 3;

struct SharedGame {
  backgammon::Game game{};
  uint8_t id[8]{};
  uint8_t revision[4]{};
  uint8_t whiteDie = 0;
  uint8_t blackDie = 0;
  uint8_t senderSeat = backgammon::kWhite;
  uint8_t exchange = kOffer;
};

static_assert(sizeof(backgammon::Game) == 37, "CrossPlay Game layout changed");
static_assert(sizeof(SharedGame) == 53, "CrossPlay Backgammon packet layout changed");
static_assert(offsetof(SharedGame, id) == 37 && offsetof(SharedGame, revision) == 45 &&
              offsetof(SharedGame, whiteDie) == 49 && offsetof(SharedGame, senderSeat) == 51 &&
              offsetof(SharedGame, exchange) == 52,
              "CrossPlay shared-state field offsets changed");

struct Address {
  uint8_t bytes[6]{};
  bool operator==(const Address& rhs) const { return memcmp(bytes, rhs.bytes, sizeof(bytes)) == 0; }
  bool operator<(const Address& rhs) const { return memcmp(bytes, rhs.bytes, sizeof(bytes)) < 0; }
  bool zero() const {
    for (uint8_t byte : bytes) if (byte) return false;
    return true;
  }
};

struct PacketView {
  uint8_t type;
  uint16_t gameId;
  uint16_t sequence;
  uint8_t toss;
  const uint8_t* payload;
  uint8_t length;
};

inline void write16(uint8_t* out, uint16_t value) {
  out[0] = static_cast<uint8_t>(value);
  out[1] = static_cast<uint8_t>(value >> 8);
}

inline uint16_t read16(const uint8_t* in) {
  return static_cast<uint16_t>(in[0] | (static_cast<uint16_t>(in[1]) << 8));
}

inline size_t encode(uint8_t* out, uint8_t type, uint16_t gameId, uint16_t sequence, uint8_t toss,
                     const uint8_t* payload, uint8_t length) {
  if (!out || type < kHello || type > kSayAck || length > kMaxPayload || (length && !payload)) return 0;
  memcpy(out, "XLNK", 4);
  out[4] = kVersion;
  out[5] = type;
  write16(out + 6, gameId);
  write16(out + 8, sequence);
  out[10] = length;
  out[11] = toss;
  if (length) memcpy(out + kHeaderSize, payload, length);
  return kHeaderSize + length;
}

inline bool decode(const uint8_t* data, size_t size, PacketView& out) {
  if (!data || size < kHeaderSize || size > kMaxPacket || memcmp(data, "XLNK", 4) ||
      data[4] != kVersion || data[5] < kHello || data[5] > kSayAck ||
      data[10] > kMaxPayload || size != kHeaderSize + data[10])
    return false;
  out = {data[5], read16(data + 6), read16(data + 8), data[11],
         data[10] ? data + kHeaderSize : nullptr, data[10]};
  return true;
}

}  // namespace crossplay
