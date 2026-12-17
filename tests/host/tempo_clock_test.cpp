#include <cassert>
#include <cstdio>
#include <ctime>
#include <HTTPClient.h>
#include <Preferences.h>
#include <M5Cardputer.h>
#include <esp_heap_caps.h>
#include "tempo_fixtures.h"

namespace {
time_t testNow = 0;
time_t fakeTime(time_t*) { return testNow; }
}
#define time(arg) fakeTime(arg)
#include "../../CardputerOS/Tempo.cpp"
#undef time
#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/MarketJson.cpp"
#include "../../CardputerOS/TempoIpma.cpp"

namespace CardputerOS {
namespace Sabemos {
void autoConnectSaved() {}
}
}

int main() {
  using namespace CardputerOS::Tempo;
  testWifiStatus = WL_CONNECTED;
  open();
  update();
  assert(testNtpStarts == 1 && testHttpsRequests == 0);
  assert(M5Cardputer.Display.lines[50].find("sincronizar") != std::string::npos);
  update();
  assert(testHttpsRequests == 0);
  testNow = 1700000000;
  update();
  assert(testHttpsRequests == 0);
  update();
  assert(testHttpsRequests == 1);
  assert(testInsecureConnections == 1);
  assert(M5Cardputer.Display.lines[50].find("Falha HTTPS") != std::string::npos);

  testNow = 0;
  testMillis = 100;
  handleKey('r');
  update();
  testMillis += 20000;
  update();
  assert(testHttpsRequests == 1);
  assert(M5Cardputer.Display.lines[50].find("sincronizar hora") != std::string::npos);

  testNow = 1700000000;
  handleKey('r');
  update();
  update();
  assert(testNtpStarts == 2 && testHttpsRequests == 2);
  assert(testInsecureConnections == 2);
  testForecastBody = IPMA_PREVISAO_LISBOA;
  testWarningsBody = IPMA_AVISOS;
  handleKey('r');
  update();
  update();
  assert(testHttpsRequests == 4 && testInsecureConnections == 4);
  assert(loaded && diaCount == 5);
  std::puts("PASS: Tempo waits for clock before HTTPS and reports timeout");
}
