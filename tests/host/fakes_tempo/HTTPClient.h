#pragma once
#include "WiFiClientSecure.h"
inline int testHttpsRequests = 0;
inline const char* testForecastBody = nullptr;
inline const char* testWarningsBody = nullptr;
class HTTPClient {
 public:
  void useHTTP10(bool) {}
  void setUserAgent(const char*) {}
  void setTimeout(int) {}
  bool begin(WiFiClientSecure&, const char* url) {
    body = std::strstr(url, "warnings") ? testWarningsBody : testForecastBody;
    stream.setBody(body);
    return true;
  }
  int GET() { ++testHttpsRequests; return body ? 200 : -1; }
  WiFiClient* getStreamPtr() { return &stream; }
  int getSize() { return body ? static_cast<int>(std::strlen(body)) : 0; }
  bool connected() { return false; }
  void end() {}
 private:
  WiFiClient stream;
  const char* body = nullptr;
};
