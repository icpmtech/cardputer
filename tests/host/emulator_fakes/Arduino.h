#pragma once

// Arduino do emulador: o subconjunto de testes mais Serial e ESP. O Serial
// vai para stderr porque stdout e o protocolo JSON lido por server.js.
#include "../fakes/Arduino.h"
#include "freertos/task.h"

#include <cstdio>

struct EmulatorSerial {
  template <typename... Args>
  int printf(const char* format, Args... args) {
    return std::fprintf(stderr, format, args...);
  }
};
inline EmulatorSerial Serial;

// No emulador nao ha reinicio real: o pedido fica so no registo de erros.
struct EmulatorEsp {
  void restart() { std::fprintf(stderr, "ESP.restart ignorado no emulador\n"); }
  uint32_t getMaxAllocHeap() const { return 160000; }
  uint32_t getFreeHeap() const { return 200000; }
};
inline EmulatorEsp ESP;
