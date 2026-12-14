#pragma once

struct WiFiClientSecure {
  void setCACert(const char*) {}
  void setHandshakeTimeout(unsigned long) {}
  void setTimeout(int) {}
  void stop() {}
};
