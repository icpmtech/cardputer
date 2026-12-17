#pragma once
#include "WiFi.h"
inline int testInsecureConnections = 0;
class WiFiClientSecure : public WiFiClient {
 public:
  void setCACert(const char*) {}
  void setInsecure() { ++testInsecureConnections; }
  void setTimeout(int) {}
  int lastError(char*, size_t) { return 0; }
};
