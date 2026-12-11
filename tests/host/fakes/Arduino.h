#pragma once

#include <cstdint>
#include <string>

inline uint32_t testMillis = 0;
inline uint32_t millis() { return testMillis; }
inline void delay(int) {}

class String {
 public:
  String() = default;
  String(const char* text) : value(text) {}
  String(const std::string& text) : value(text) {}
  size_t length() const { return value.length(); }
  char operator[](size_t index) const { return value[index]; }
  const char* c_str() const { return value.c_str(); }
  String substring(size_t start) const { return value.substr(start); }
  String substring(size_t start, size_t end) const { return value.substr(start, end - start); }
  int lastIndexOf(char c) const {
    const auto index = value.rfind(c);
    return index == std::string::npos ? -1 : static_cast<int>(index);
  }
  void toLowerCase() {
    for (char& c : value) {
      if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
  }
  String& operator+=(char c) {
    value += c;
    return *this;
  }
  bool operator==(const char* text) const { return value == text; }
  friend String operator+(const char* left, const String& right) {
    return std::string(left) + right.value;
  }
  friend String operator+(const String& left, const String& right) {
    return left.value + right.value;
  }

 private:
  std::string value;
};
