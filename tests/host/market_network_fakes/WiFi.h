#pragma once

constexpr int WL_CONNECTED = 3;
inline int wifiStatus = WL_CONNECTED;
struct FakeWiFi {
  int status() const { return wifiStatus; }
};
inline FakeWiFi WiFi;
