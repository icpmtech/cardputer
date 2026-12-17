#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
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
  void setBody(const char* body) { body_ = body; offset_ = 0; }
  size_t available() { return body_ ? std::strlen(body_ + offset_) : 0; }
  int readBytes(char* out, size_t size) {
    if (size > available()) size = available();
    std::memcpy(out, body_ + offset_, size);
    offset_ += size;
    return static_cast<int>(size);
  }
 private:
  const char* body_ = nullptr;
  size_t offset_ = 0;
};
