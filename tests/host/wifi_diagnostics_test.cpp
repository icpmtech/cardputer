#include <cassert>
#include <string>
#include <SD.h>

#include "../../CardputerOS/WifiDiagnostics.h"

int main() {
  using namespace CardputerOS::WifiDiagnostics;
  assert(record(Outcome::Timeout, 100, 20000, 0, 6, 202) == LogResult::NoCard);
  SD.present = true;
  // Depois de uma falha, o SdBus espera antes de tentar montar de novo.
  testMillis += 20000;
  SD.failAppendOpen = true;
  assert(record(Outcome::Timeout, 100, 20000, 0, 6, 202) == LogResult::OpenFailed);
  SD.failAppendOpen = false;
  auto existing = std::make_shared<TestFileNode>();
  existing->content = "registo anterior\n";
  SD.files["/wifi-diagnostico.txt"] = existing;
  assert(record(Outcome::Timeout, 100, 20000, 0, 6, 202) == LogResult::Written);
  assert(existing->content ==
         "registo anterior\nwifi resultado=tempo_esgotado inicio_ms=100 "
         "duracao_ms=20000 inicio_status=0 status=6 motivo=202\n");
  assert(record(Outcome::Connected, 300, 10, 0, 3, -1) == LogResult::Written);
  assert(existing->content.find("resultado=ligado") != std::string::npos);
  existing->failReads = true;
  assert(record(Outcome::Connected, 301, 10, 0, 3, -1) == LogResult::WriteFailed);
  existing->failReads = false;
  existing->writeLimit = 3;
  assert(record(Outcome::InitFailed, 400, 0, -1, 0, -1) == LogResult::WriteFailed);
  existing->directory = true;
  assert(record(Outcome::Timeout, 0, 0, 0, 0, -1) == LogResult::OpenFailed);
}
