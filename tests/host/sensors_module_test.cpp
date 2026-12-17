#include <cassert>
#include <cstdio>
#include <M5Cardputer.h>
#include <esp_ota_ops.h>
#include "../../modules/ModuleRuntime.cpp"
#include "../../modules/SensorsModule.cpp"

namespace CardputerOS {
namespace Ui {
void frame(const char*, const char*) { M5Cardputer.Display.fillScreen(0); }
}
namespace Sensors {
int forced = 0;
int updates = 0;
void updateSensors(bool force) {
  if (force) ++forced;
  else ++updates;
}
}
}

int main() {
  using namespace CardputerOS;
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_0;
  setup();
  assert(Sensors::forced == 0);
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_1;
  setup();
  assert(Sensors::forced == 1 && currentScreen() == Screen::Sensors);
  loop();
  assert(Sensors::updates == 1);
  M5Cardputer.Keyboard.changed = true;
  M5Cardputer.Keyboard.pressed = true;
  M5Cardputer.Keyboard.state.del = true;
  loop();
  assert(testRollbackCalls == 1 && Sensors::updates == 1);
  assert(M5Cardputer.Display.lines[32].find("Falha ao voltar") != std::string::npos);
  std::puts("PASS: modulo de sensores atualiza e pede retorno");
}
