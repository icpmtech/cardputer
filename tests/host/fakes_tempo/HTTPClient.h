#pragma once
#include "WiFiClientSecure.h"
inline int testHttpsRequests = 0;
class HTTPClient {
 public:
  void useHTTP10(bool) {}
  void setUserAgent(const char*) {}
  void setTimeout(int) {}
  bool begin(WiFiClientSecure&, const char*) { return true; }
  int GET() { ++testHttpsRequests; return -1; }
  WiFiClient* getStreamPtr() { return &stream; }
  int getSize() { return 0; }
  bool connected() { return false; }
  void end() {}
 private:
  WiFiClient stream;
};
