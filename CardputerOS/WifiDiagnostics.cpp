#include "WifiDiagnostics.h"
#include "BoardPins.h"
#include "SdBus.h"
#include <SD.h>
#include <SPI.h>
#include <cstdio>
#include <cstring>

namespace CardputerOS {
namespace WifiDiagnostics {

LogResult record(Outcome outcome, uint32_t started, uint32_t elapsed,
                 int beginStatus, int finalStatus, int disconnectReason) {
  const char* result = outcome == Outcome::Connected ? "ligado" :
                       outcome == Outcome::Timeout ? "tempo_esgotado" : "falha_inicio";
  char line[160];
  const int length = std::snprintf(
    line, sizeof(line),
    "wifi resultado=%s inicio_ms=%lu duracao_ms=%lu inicio_status=%d status=%d motivo=%d\n",
    result, static_cast<unsigned long>(started), static_cast<unsigned long>(elapsed),
    beginStatus, finalStatus, disconnectReason);
  if (length <= 0 || static_cast<size_t>(length) >= sizeof(line)) return LogResult::WriteFailed;
  if (!SD.begin(BoardPins::SD_CS, SdBus::bus(), 25000000) || SD.cardType() == CARD_NONE) {
    return LogResult::NoCard;
  }
  File log = SD.open("/wifi-diagnostico.txt", FILE_APPEND);
  if (!log || log.isDirectory()) return LogResult::OpenFailed;
  const size_t originalSize = log.size();
  if (originalSize > UINT32_MAX - static_cast<size_t>(length)) {
    log.close();
    return LogResult::WriteFailed;
  }
  const size_t written = log.write(reinterpret_cast<const uint8_t*>(line),
                                   static_cast<size_t>(length));
  log.flush();
  const bool writeError = log.getWriteError() != 0;
  log.close();
  if (written != static_cast<size_t>(length) || writeError) return LogResult::WriteFailed;
  File verify = SD.open("/wifi-diagnostico.txt", FILE_READ);
  char readback[sizeof(line)];
  const bool verified = verify && !verify.isDirectory() &&
    verify.size() == originalSize + static_cast<size_t>(length) &&
    verify.seek(static_cast<uint32_t>(originalSize)) &&
    verify.read(reinterpret_cast<uint8_t*>(readback), static_cast<size_t>(length)) ==
      static_cast<size_t>(length) &&
    std::memcmp(readback, line, static_cast<size_t>(length)) == 0;
  verify.close();
  return verified ? LogResult::Written : LogResult::WriteFailed;
}

const char* message(LogResult result) {
  switch (result) {
    case LogResult::Written: return "Log: /wifi-diagnostico.txt";
    case LogResult::NoCard: return "Log SD: cartao indisponivel.";
    case LogResult::OpenFailed: return "Log SD: nao foi possivel abrir.";
    case LogResult::WriteFailed: return "Log SD: falha de escrita.";
  }
  return "Log SD: resultado desconhecido.";
}
}
}
