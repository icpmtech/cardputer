#pragma once
#include "esp_heap_caps.h"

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
  // Valores medidos no aparelho fisico (build de depuracao, arranque no Menu, @@MEM):
  // heap 71152 B, maior bloco 36852 B, minimo 39992 B.
  uint32_t getMaxAllocHeap() const { return 36852; }
  uint32_t getFreeHeap() const { return 71152; }
  uint32_t getMinFreeHeap() const { return 39992; }
};
inline EmulatorEsp ESP;
