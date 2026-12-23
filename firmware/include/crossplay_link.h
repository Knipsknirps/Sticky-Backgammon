#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_arduino_version.h>

#include <cstring>

#include "crossplay_state.h"

namespace crossplay {

class Link {
 public:
  enum class Phase : uint8_t { Off, Searching, Playing, Ended };

  bool begin() {
    stopRadio();
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, false);
    delay(20);
    if (esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE) != ESP_OK || esp_now_init() != ESP_OK) {
      stopRadio();
      return false;
    }
    radioUp_ = true;
    esp_now_peer_info_t broadcast{};
    memset(broadcast.peer_addr, 0xFF, 6);
    broadcast.channel = 1;
    broadcast.ifidx = WIFI_IF_STA;
    if (esp_now_add_peer(&broadcast) != ESP_OK && !esp_now_is_peer_exist(broadcast.peer_addr)) {
      stopRadio();
      return false;
    }
    active_ = this;
    portENTER_CRITICAL(&mux_);
    head_ = tail_ = 0;
    portEXIT_CRITICAL(&mux_);
    if (esp_now_register_recv_cb(receiveCallback) != ESP_OK) {
      stopRadio();
      return false;
    }
    if (esp_wifi_get_mac(WIFI_IF_STA, local_.bytes) != ESP_OK) {
      stopRadio();
      return false;
    }
    toss_ = static_cast<uint8_t>(esp_random() ^ millis());
    phase_ = Phase::Searching;
    candidate_ = {};
    lastHello_ = lastJoin_ = lastSend_ = lastHeard_ = millis();
    sendHello();
    return true;
  }

  void leave() {
    if (phase_ == Phase::Playing) {
      const uint8_t reason = 1;
      for (int i = 0; i < 3; ++i) transmit(peer_, kBye, sequence_, &reason, 1);
    }
    phase_ = Phase::Off;
    stopRadio();
  }

  void update() {
    if (phase_ != Phase::Searching && phase_ != Phase::Playing) return;
    Packet packet;
    while (pop(packet)) {
      PacketView view{};
      if (!decode(packet.data, packet.length, view) || view.gameId != kGameId || packet.from == local_) continue;
      handle(packet.from, view);
    }
    const uint32_t now = millis();
    if (phase_ == Phase::Searching) {
      if (!candidate_.zero() && now - candidateHeard_ >= 3000) candidate_ = {};
      if (now - lastHello_ >= 400) sendHello();
      if (!candidate_.zero() && now - lastJoin_ >= 200) sendJoin(candidate_);
    } else if (phase_ == Phase::Playing) {
      if (now - lastHeard_ >= 10000) {
        phase_ = Phase::Ended;
      } else if (outgoingPending_ && now - lastState_ >= 400) {
        sendState();
      } else if (now - lastSend_ >= 1000) {
        transmit(peer_, kAck, sequence_, nullptr, 0);
      }
    }
  }

  bool submit(const SharedGame& state) {
    if (phase_ != Phase::Playing || !myTurn_ || incomingPending_) return false;
    outgoing_ = state;
    outgoingSequence_ = ++sequence_;
    outgoingPending_ = true;
    myTurn_ = false;
    sendState();
    return true;
  }

  bool takeIncoming(SharedGame& state) {
    if (!incomingPending_) return false;
    state = incoming_;
    incomingPending_ = false;
    return true;
  }

  bool matched() const { return phase_ == Phase::Playing; }
  bool searching() const { return phase_ == Phase::Searching; }
  bool ended() const { return phase_ == Phase::Ended; }
  bool goesFirst() const { return isHost_; }
  bool myTurn() const { return phase_ == Phase::Playing && myTurn_; }
  const char* opponentName() const { return peerName_; }

 private:
  struct Packet {
    Address from;
    uint16_t length;
    uint8_t data[kMaxPacket];
  };
  static constexpr uint8_t kQueueSize = 6;
  inline static Link* active_ = nullptr;
  inline static Packet queue_[kQueueSize]{};
  inline static volatile uint8_t head_ = 0, tail_ = 0;
  inline static portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;

  static void enqueue(const uint8_t* source, const uint8_t* data, int length) {
    if (!active_ || !source || !data || length <= 0 || length > static_cast<int>(kMaxPacket)) return;
    portENTER_CRITICAL(&mux_);
    const uint8_t next = static_cast<uint8_t>((tail_ + 1) % kQueueSize);
    if (next != head_) {
      Packet& slot = queue_[tail_];
      memcpy(slot.from.bytes, source, 6);
      slot.length = static_cast<uint16_t>(length);
      memcpy(slot.data, data, length);
      tail_ = next;
    }
    portEXIT_CRITICAL(&mux_);
  }

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  static void receiveCallback(const esp_now_recv_info_t* info, const uint8_t* data, int length) {
    if (info) enqueue(info->src_addr, data, length);
  }
#else
  static void receiveCallback(const uint8_t* source, const uint8_t* data, int length) {
    enqueue(source, data, length);
  }
#endif

  bool pop(Packet& packet) {
    portENTER_CRITICAL(&mux_);
    if (head_ == tail_) {
      portEXIT_CRITICAL(&mux_);
      return false;
    }
    packet = queue_[head_];
    head_ = static_cast<uint8_t>((head_ + 1) % kQueueSize);
    portEXIT_CRITICAL(&mux_);
    return true;
  }

  void stopRadio() {
    if (active_ == this) active_ = nullptr;
    if (radioUp_) {
      esp_now_unregister_recv_cb();
      esp_now_deinit();
      radioUp_ = false;
    }
    portENTER_CRITICAL(&mux_);
    head_ = tail_ = 0;
    portEXIT_CRITICAL(&mux_);
    phase_ = Phase::Off;
    WiFi.mode(WIFI_OFF);
  }

  bool transmit(const Address& to, uint8_t type, uint16_t sequence,
                const uint8_t* payload, uint8_t length) {
    uint8_t buffer[kMaxPacket];
    const size_t size = encode(buffer, type, kGameId, sequence, toss_, payload, length);
    if (!size) return false;
    if (!esp_now_is_peer_exist(to.bytes)) {
      esp_now_peer_info_t peer{};
      memcpy(peer.peer_addr, to.bytes, 6);
      peer.channel = 1;
      peer.ifidx = WIFI_IF_STA;
      peer.encrypt = false;
      if (esp_now_add_peer(&peer) != ESP_OK && !esp_now_is_peer_exist(to.bytes)) return false;
    }
    lastSend_ = millis();
    return esp_now_send(to.bytes, buffer, size) == ESP_OK;
  }

  void sendHello() {
    static const uint8_t name[] = "Sticky";
    Address broadcast{};
    memset(broadcast.bytes, 0xFF, sizeof(broadcast.bytes));
    lastHello_ = millis();
    transmit(broadcast, kHello, 0, name, sizeof(name) - 1);
  }

  void sendJoin(const Address& address) {
    static const uint8_t name[] = "Sticky";
    lastJoin_ = millis();
    transmit(address, kJoin, 0, name, sizeof(name) - 1);
  }

  void match(const Address& address, uint8_t peerToss, const uint8_t* name, uint8_t length) {
    peer_ = address;
    isHost_ = toss_ != peerToss ? toss_ < peerToss : local_ < peer_;
    myTurn_ = isHost_;
    peerConfirmed_ = false;
    sequence_ = 0;
    outgoingPending_ = incomingPending_ = false;
    peerName_[0] = '\0';
    if (name && length) {
      const uint8_t copy = static_cast<uint8_t>(length < sizeof(peerName_) - 1 ? length : sizeof(peerName_) - 1);
      memcpy(peerName_, name, copy);
      peerName_[copy] = '\0';
    }
    phase_ = Phase::Playing;
    lastHeard_ = millis();
    transmit(peer_, kAck, sequence_, nullptr, 0);
  }

  void handle(const Address& from, const PacketView& packet) {
    if (phase_ == Phase::Searching) {
      if (packet.type == kHello || packet.type == kJoin) {
        if (candidate_.zero() || from < candidate_) {
          candidate_ = from;
          candidateHeard_ = millis();
          if (packet.payload && packet.length) {
            const uint8_t copy = static_cast<uint8_t>(
                packet.length < sizeof(peerName_) - 1 ? packet.length : sizeof(peerName_) - 1);
            memcpy(peerName_, packet.payload, copy);
            peerName_[copy] = '\0';
          }
        } else if (from == candidate_) candidateHeard_ = millis();
      }
      if (packet.type == kJoin && from == candidate_) {
        match(from, packet.toss, packet.payload, packet.length);
      } else if (packet.type == kAck || packet.type == kState || packet.type == kSay ||
                 packet.type == kSayAck) {
        match(from, packet.toss, nullptr, 0);
      }
      return;
    }
    if (phase_ != Phase::Playing || !(from == peer_)) return;
    lastHeard_ = millis();
    switch (packet.type) {
      case kJoin:
        if (!peerConfirmed_ && millis() - lastJoin_ >= 200) sendJoin(peer_);
        break;
      case kState:
        if (packet.sequence > sequence_ && packet.length == sizeof(SharedGame)) {
          memcpy(&incoming_, packet.payload, sizeof(incoming_));
          incomingPending_ = true;
          sequence_ = packet.sequence;
          myTurn_ = true;
          outgoingPending_ = false;
        }
        peerConfirmed_ = true;
        transmit(peer_, kAck, sequence_, nullptr, 0);
        break;
      case kAck:
        peerConfirmed_ = true;
        if (outgoingPending_ && packet.sequence >= outgoingSequence_) outgoingPending_ = false;
        break;
      case kBye:
        phase_ = Phase::Ended;
        break;
      case kSay:
        peerConfirmed_ = true;
        transmit(peer_, kSayAck, packet.sequence, nullptr, 0);
        break;
      case kSayAck:
        peerConfirmed_ = true;
        break;
      case kHello:
        if (peerConfirmed_) phase_ = Phase::Ended;
        break;
      default:
        break;
    }
  }

  void sendState() {
    lastState_ = millis();
    transmit(peer_, kState, outgoingSequence_, reinterpret_cast<const uint8_t*>(&outgoing_),
             sizeof(outgoing_));
  }

  Phase phase_ = Phase::Off;
  Address local_{}, peer_{}, candidate_{};
  uint8_t toss_ = 0;
  bool isHost_ = false, myTurn_ = false, peerConfirmed_ = false;
  bool radioUp_ = false;
  uint16_t sequence_ = 0, outgoingSequence_ = 0;
  bool outgoingPending_ = false, incomingPending_ = false;
  SharedGame outgoing_{}, incoming_{};
  char peerName_[21]{};
  uint32_t lastHello_ = 0, lastJoin_ = 0, candidateHeard_ = 0;
  uint32_t lastSend_ = 0, lastState_ = 0, lastHeard_ = 0;
};

}  // namespace crossplay
