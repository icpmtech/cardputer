#pragma once
#include "BoardPins.h"
#include "MemoryManager.h"
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>

namespace CardputerOS {
namespace SdBus {

inline SPIClass& bus() {
#if defined(ARDUINO) && defined(CARDPUTER_OS_NO_MESH)
  // FSPI (SPI2): no ESP32-S3, HSPI e o SPI3, o controlador que o M5GFX usa
  // para o ecra do Cardputer ADV. Partilha-lo com o microSD (pinos
  // diferentes) dava "addApbChangeCallback(): duplicate" no arranque e
  // erros de CRC no cartao.
  static SPIClass sdSpi(FSPI);
  return sdSpi;
#else
  return SPI;
#endif
}

inline void begin() {
#if defined(ARDUINO) && defined(CARDPUTER_OS_NO_MESH)
  pinMode(BoardPins::LORA_CS, OUTPUT);
  digitalWrite(BoardPins::LORA_CS, HIGH);
  pinMode(BoardPins::LORA_RESET, OUTPUT);
  digitalWrite(BoardPins::LORA_RESET, HIGH);
#endif
  bus().begin(BoardPins::SD_SCK, BoardPins::SD_MISO,
              BoardPins::SD_MOSI, BoardPins::SD_CS);
}

// Frequencias de montagem. 25 MHz dava erros de CRC no cartao do Cardputer
// ADV; 20 MHz e o normal e 4 MHz e a segunda tentativa para cartoes com
// sinal mais fraco (contactos sujos, cartoes antigos).
constexpr uint32_t SD_FAST_HZ = 20000000;
constexpr uint32_t SD_SAFE_HZ = 4000000;
// Depois de uma falha, as montagens automaticas (cache, registos) esperam
// este tempo antes de tentar de novo: cada tentativa falhada bloqueia a
// interface cerca de 1 s.
constexpr uint32_t SD_RETRY_BACKOFF_MS = 15000;
constexpr uint8_t SD_MAX_FILES = 3;

struct MountState {
  bool failed = false;
  uint32_t failedAt = 0;
  bool radioUsed = false;
};

inline MountState& mountState() {
  static MountState state;
  return state;
}

inline void markRadioUsed() { mountState().radioUsed = true; }

// Monta o microSD (ou confirma que ja esta montado). userRequested: o
// utilizador pediu (abrir Biblioteca/Explorador, tecla R): tenta sempre e
// remonta do zero. Caso contrario respeita o intervalo apos uma falha.
inline bool mount(bool userRequested = false) {
  MountState& state = mountState();
  if (!userRequested && state.failed &&
      static_cast<uint32_t>(millis() - state.failedAt) < SD_RETRY_BACKOFF_MS) {
    return false;
  }
  // Depois de usar o CC1101, a montagem anterior pode devolver uma pasta
  // vazia ou dados com CRC errado. Remonta antes do proximo acesso ao SD.
  const bool radioUsed = state.radioUsed;
  if (radioUsed) {
    SD.end();
    state.radioUsed = false;
  }
  // Pedido do utilizador: se o cartao ja montado ainda responde, fica como
  // esta. Desmontar e voltar a montar pede de novo um bloco contiguo de
  // memoria (esp_vfs_fat_register) e, com o Wi-Fi ligado, falhava com
  // 0x101 (sem memoria) mesmo com o cartao bom.
  if (userRequested && !radioUsed && !state.failed && SD.cardType() != CARD_NONE) {
    File root = SD.open("/");
    const bool alive = root && root.isDirectory();
    root.close();
    if (alive) return true;
  }
  if (userRequested && !radioUsed) SD.end();
  // A reserva de 36 KB (Wi-Fi) ocupa o maior bloco contiguo; a montagem do SD
  // precisa desse bloco (0x101 = sem memoria). Liberta-se a reserva so durante a
  // montagem e volta a criar-se depois.
  MemoryManager::releaseReserveForWifi();
  // Ate 3 ficheiros abertos (livro, arquivo de mensagens, transferencia):
  // cada um reserva ~4,6 KB no mesmo bloco; com os 5 por omissao eram ~23 KB.
  bool mounted = SD.begin(BoardPins::SD_CS, bus(), SD_FAST_HZ, "/sd", SD_MAX_FILES) &&
                 SD.cardType() != CARD_NONE;
  if (!mounted && (userRequested || radioUsed)) {
    SD.end();
    mounted = SD.begin(BoardPins::SD_CS, bus(), SD_SAFE_HZ, "/sd", SD_MAX_FILES) &&
              SD.cardType() != CARD_NONE;
  }
  state.failed = !mounted;
  if (!mounted) state.failedAt = millis();
  MemoryManager::reserveForWifi();
  return mounted;
}

}
}
