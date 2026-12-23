#pragma once
#include <cstring>
#include <vector>

namespace sim {
inline std::vector<unsigned char> savedGame;
inline bool storageFailure = false;
}

class Preferences {
 public:
  bool begin(const char*, bool) { return !sim::storageFailure; }
  void end() {}
  bool isKey(const char*) { return !sim::savedGame.empty(); }
  size_t getBytesLength(const char*) { return sim::savedGame.size(); }
  size_t getBytes(const char*, void* data, size_t length) {
    if (length != sim::savedGame.size()) return 0;
    std::memcpy(data, sim::savedGame.data(), length);
    return length;
  }
  size_t putBytes(const char*, const void* data, size_t length) {
    if (sim::storageFailure) return 0;
    const auto* bytes = static_cast<const unsigned char*>(data);
    sim::savedGame.assign(bytes, bytes + length);
    return length;
  }
  bool remove(const char*) {
    if (sim::storageFailure) return false;
    sim::savedGame.clear();
    return true;
  }
};
