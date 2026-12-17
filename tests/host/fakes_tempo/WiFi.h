#pragma once
#include <cstddef>
#include <cstdint>
constexpr int WL_CONNECTED = 3;
inline int testWifiStatus = 0;
struct TestWifi { int status() const { return testWifiStatus; } };
inline TestWifi WiFi;
inline int testNtpStarts = 0;
inline void configTime(long, int, const char*, const char*) { ++testNtpStarts; }
struct TestESP { uint32_t getFreeHeap() const { return 200000; } };
inline TestESP ESP;
class WiFiClient {
 public:
  size_t available() { return 0; }
  int readBytes(char*, size_t) { return 0; }
};
