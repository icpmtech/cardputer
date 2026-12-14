#pragma once
#include "FreeRTOS.h"
#include <cstdint>

// Executa a "tarefa" de imediato, de forma sincrona (sem threads reais): por
// altura em que xTaskCreate devolve, o trabalho ja terminou e as bandeiras
// de "concluido" ja estao definidas, o que simplifica muito o emulador.
using TaskFunction_t = void (*)(void*);
using TaskHandle_t = void*;

inline int xTaskCreate(TaskFunction_t fn, const char*, uint32_t, void* arg, int, TaskHandle_t*) {
  fn(arg);
  return pdPASS;
}
inline void vTaskDelete(TaskHandle_t) {}
inline uint32_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 4096; }
