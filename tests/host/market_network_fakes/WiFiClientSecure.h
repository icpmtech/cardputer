#pragma once

// WiFiClientSecure.h e incluido antes de WiFi.h pelo MarketApi.cpp real, mas
// a nossa ordem de inclusao nos testes e controlada pelo proprio ficheiro;
// aqui so precisamos do tipo, sem qualquer TLS real.
struct WiFiClientSecure {
  void setCACert(const char*) {}
  void setHandshakeTimeout(unsigned long) {}
};
