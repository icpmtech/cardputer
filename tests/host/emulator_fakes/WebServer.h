#pragma once

// Servidor HTTP simulado para o emulador interativo: nao ha sockets. Regista
// as rotas e nao atende pedidos; a pagina de pesquisa e testada no host
// (tests/host/pesquisa_test.cpp) e no aparelho.
#include <Arduino.h>
#include <functional>

class WebServer {
 public:
  explicit WebServer(int port) : port_(port) {}
  void on(const char*, void (*)()) {}
  void onNotFound(std::function<void()>) {}
  void begin() {}
  void stop() {}
  void handleClient() {}
  bool hasArg(const char*) const { return false; }
  String arg(const char*) const { return String(""); }
  void send(int, const char*, const String&) {}

 private:
  int port_;
};
