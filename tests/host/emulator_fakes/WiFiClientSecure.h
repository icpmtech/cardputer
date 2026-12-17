#pragma once
#include <cstddef>

struct WiFiClientSecure {
  void setCACert(const char*) {}
  void setInsecure() {}
  void setHandshakeTimeout(unsigned long) {}
  void setTimeout(int) {}
  int lastError(char*, std::size_t) { return 0; }
  void stop() {}
};
