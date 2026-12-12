#pragma once

#include <Arduino.h>

constexpr int WL_CONNECTED = 3;
inline int wifiStatus = 0;
struct FakeWiFi {
  int status() const { return wifiStatus; }
};
inline FakeWiFi WiFi;

struct FakeSerial {
  template <typename... Args>
  void printf(const char*, Args...) {}
};
inline FakeSerial Serial;
