#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
#include <string>

// Fake da biblioteca Preferences (NVS) do ESP32: guarda em memoria.
inline std::map<std::string, std::vector<unsigned char>>& testPreferenceBytes() {
  static std::map<std::string, std::vector<unsigned char>> values;
  return values;
}

inline std::map<std::string, bool>& testPreferences() {
  static std::map<std::string, bool> values;
  return values;
}

class Preferences {
 public:
  bool begin(const char* name, bool readOnly = false) {
    prefix_ = std::string(name) + "/";
    (void)readOnly;
    return true;
  }
  void end() {}
  uint8_t getUChar(const char*, uint8_t defaultValue = 0) { return defaultValue; }
  size_t putUChar(const char*, uint8_t) { return 1; }
  bool getBool(const char* key, bool defaultValue = false) {
    auto it = testPreferences().find(prefix_ + key);
    return it == testPreferences().end() ? defaultValue : it->second;
  }
  size_t putBool(const char* key, bool value) {
    testPreferences()[prefix_ + key] = value;
    return 1;
  }
  bool isKey(const char* key) {
    const std::string name = prefix_ + key;
    return testPreferenceBytes().count(name) || testPreferences().count(name);
  }
  size_t getBytesLength(const char* key) {
    auto it = testPreferenceBytes().find(prefix_ + key);
    return it == testPreferenceBytes().end() ? 0 : it->second.size();
  }
  size_t getBytes(const char* key, void* out, size_t length) {
    auto it = testPreferenceBytes().find(prefix_ + key);
    if (it == testPreferenceBytes().end() || it->second.size() > length) return 0;
    std::memcpy(out, it->second.data(), it->second.size());
    return it->second.size();
  }
  size_t putBytes(const char* key, const void* data, size_t length) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    testPreferenceBytes()[prefix_ + key].assign(bytes, bytes + length);
    return length;
  }
  uint32_t getUInt(const char* key, uint32_t defaultValue = 0) {
    uint32_t value = defaultValue;
    auto it = testPreferenceBytes().find(prefix_ + key);
    if (it != testPreferenceBytes().end() && it->second.size() == sizeof(value)) {
      std::memcpy(&value, it->second.data(), sizeof(value));
    }
    return value;
  }
  size_t putUInt(const char* key, uint32_t value) { return putBytes(key, &value, sizeof(value)); }
  bool remove(const char* key) { return testPreferenceBytes().erase(prefix_ + key) > 0; }

 private:
  std::string prefix_;
};
