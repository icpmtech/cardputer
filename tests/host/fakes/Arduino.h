#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include <map>
#include <string>

using byte = uint8_t;
constexpr double TWO_PI = 6.283185307179586;
template <typename T> inline T sq(T value) { return value * value; }
#ifdef _WIN32
inline char* stpcpy(char* destination, const char* source) {
  std::strcpy(destination, source);
  return destination + std::strlen(destination);
}
#endif
inline uint32_t testMillis = 0;
inline uint32_t testDelayMs = 0;
inline uint32_t millis() { return testMillis; }
inline void delay(int ms) { testDelayMs += static_cast<uint32_t>(ms); }
inline double radians(double value) { return value * 0.017453292519943295; }
inline double degrees(double value) { return value * 57.29577951308232; }
constexpr int INPUT = 0;
constexpr int OUTPUT = 1;
constexpr int INPUT_PULLUP = 2;
constexpr int INPUT_PULLDOWN = 4;
constexpr int LOW = 0;
constexpr int HIGH = 1;
inline std::map<int, int> testPinModes;
inline std::map<int, int> testPinValues;
inline std::map<int, int> testPinInputs;  // nivel que digitalRead devolve (0 por defeito)
inline int (*testDigitalReadHook)(int) = nullptr;
inline void pinMode(int pin, int mode) { testPinModes[pin] = mode; }
inline void digitalWrite(int pin, int value) { testPinValues[pin] = value; }
inline int digitalRead(int pin) {
  if (testDigitalReadHook) return testDigitalReadHook(pin);
  const auto found = testPinInputs.find(pin);
  return found == testPinInputs.end() ? 0 : found->second;
}
// Cada leitura avanca 1 us: os ciclos de espera (p. ex. o eco do ultrassom)
// terminam no emulador em vez de ficarem presos num relogio parado.
inline uint32_t testMicrosNow = 0;
inline uint32_t micros() { return testMicrosNow++; }
inline void delayMicroseconds(uint32_t) {}

constexpr int SERIAL_8N1 = 0;
struct TestGpsSerial {
  std::string input;
  size_t offset = 0;
  int baud = 0;
  int rx = -1;
  int tx = -1;
  bool active = false;
  void begin(int rate, int, int rxPin, int txPin) {
    baud = rate; rx = rxPin; tx = txPin; active = true;
  }
  void end() { active = false; }
  bool available() const { return offset < input.size(); }
  int read() { return available() ? input[offset++] : -1; }
};
inline TestGpsSerial Serial1;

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
