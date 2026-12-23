#pragma once
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace sim {
inline std::map<std::string, std::vector<unsigned char>> preferences;
inline bool storageFailure = false;
}

class Preferences {
 public:
  bool begin(const char*, bool) { return !sim::storageFailure; }
  void end() {}
  bool isKey(const char* key) { return sim::preferences.count(key) != 0; }
  size_t getBytesLength(const char* key) { return sim::preferences.at(key).size(); }
  size_t getBytes(const char* key, void* data, size_t length) {
    const auto& value = sim::preferences.at(key);
    if (length != value.size()) return 0;
    std::memcpy(data, value.data(), length);
    return length;
  }
  size_t putBytes(const char* key, const void* data, size_t length) {
    if (sim::storageFailure) return 0;
    const auto* bytes = static_cast<const unsigned char*>(data);
    sim::preferences[key].assign(bytes, bytes + length);
    return length;
  }
  bool remove(const char* key) {
    if (sim::storageFailure) return false;
    sim::preferences.erase(key);
    return true;
  }
};
