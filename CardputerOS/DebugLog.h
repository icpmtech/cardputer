#pragma once

// Registo de diagnostico do Cardputer OS. Cada linha sai pela porta serie
// (USB) no formato "[N] etiqueta: mensagem", onde N e E (erro), W (aviso)
// ou I (informacao). O espelho de depuracao (tools/emulador, separador
// "Dispositivo") classifica estas linhas e junta-as ao painel de erros.
//
// No aparelho (ESP_PLATFORM) as linhas vao sempre para o Serial; no
// emulador (CPOS_HAS_SERIAL_LOG) vao para o stderr do processo; nos testes
// de host sem Serial nao fazem nada.
#if defined(ESP_PLATFORM) || defined(CPOS_HAS_SERIAL_LOG)
#include <Arduino.h>
#define CPOS_LOG(level, tag, fmt, ...) \
  Serial.printf("[" level "] " tag ": " fmt "\n", ##__VA_ARGS__)
#else
#define CPOS_LOG(level, tag, fmt, ...) \
  do {                                 \
  } while (0)
#endif

#define CPOS_LOGE(tag, fmt, ...) CPOS_LOG("E", tag, fmt, ##__VA_ARGS__)
#define CPOS_LOGW(tag, fmt, ...) CPOS_LOG("W", tag, fmt, ##__VA_ARGS__)
#define CPOS_LOGI(tag, fmt, ...) CPOS_LOG("I", tag, fmt, ##__VA_ARGS__)
