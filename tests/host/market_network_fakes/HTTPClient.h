#pragma once

// Fakes minimos para simular pedidos HTTPS sem rede real, controlados por um
// "guiao" (FakeNetworkScript) que o teste define antes de cada chamada.
// Permite reproduzir o bug relatado: resposta HTTP 200 completa, mas com a
// ligacao a manter-se aberta ("keep-alive"), tal como a Yahoo Finance faz.
#include <Arduino.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

constexpr int HTTP_CODE_OK = 200;
enum followRedirects_t {
  HTTPC_DISABLE_FOLLOW_REDIRECTS,
  HTTPC_STRICT_FOLLOW_REDIRECTS,
  HTTPC_FORCE_FOLLOW_REDIRECTS
};

// Declarada apenas (definida em WiFiClientSecure.h, incluido depois pelo
// MarketApi.cpp real): begin() so precisa de uma referencia, nunca dos seus membros.
struct WiFiClientSecure;

struct FakeNetworkScript {
  int status = 200;
  const char* body = "";
  size_t bodyLength = 0;
  int reportedSize = -1;              // -1 = desconhecido (chunked)
  bool staysConnectedForever = false; // true simula uma ligacao "keep-alive"
  size_t chunkSize = 4096;            // bytes entregues por chamada
};
inline FakeNetworkScript fakeNetworkScript;
inline int fakeNetworkCallCount = 0;

struct WiFiClient {
  size_t position = 0;
  bool closed = false;
  size_t available() {
    if (position >= fakeNetworkScript.bodyLength) {
      if (!fakeNetworkScript.staysConnectedForever) closed = true;
      // Cada consulta sem dados representa o delay(5) real do pedido.
      testMillis += 5;
      return 0;
    }
    return std::min(fakeNetworkScript.chunkSize, fakeNetworkScript.bodyLength - position);
  }
  int readBytes(char* dst, size_t count) {
    const size_t toCopy = std::min(count, fakeNetworkScript.bodyLength - position);
    std::memcpy(dst, fakeNetworkScript.body + position, toCopy);
    position += toCopy;
    return static_cast<int>(toCopy);
  }
};

class HTTPClient {
 public:
  bool begin(WiFiClientSecure&, const char*) {
    ++fakeNetworkCallCount;
    stream_ = WiFiClient{};
    return true;
  }
  void addHeader(const char*, const char*) {}
  void setFollowRedirects(followRedirects_t) {}
  void setTimeout(uint32_t) {}
  int GET() { return fakeNetworkScript.status; }
  int getSize() { return fakeNetworkScript.reportedSize; }
  WiFiClient* getStreamPtr() { return &stream_; }
  bool connected() { return !stream_.closed; }
  void end() {}

 private:
  WiFiClient stream_;
};
