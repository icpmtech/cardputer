#include <cassert>
#include <cstdio>
#include <M5Cardputer.h>
#include <esp_ota_ops.h>
#include "../../modules/ModuleRuntime.cpp"
#include "../../modules/GpsModule.cpp"

namespace CardputerOS {
namespace Ui {
void frame(const char*, const char*) { M5Cardputer.Display.fillScreen(0); }
}
namespace Gps {
int opens = 0;
int closes = 0;
int updates = 0;
void open() { ++opens; }
void close() { ++closes; }
void update() { ++updates; }
}
}

int main() {
  using namespace CardputerOS;
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_0;
  setup();
  assert(Gps::opens == 0);
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_1;
  setup();
  assert(Gps::opens == 1 && currentScreen() == Screen::Gps);
  loop();
  assert(Gps::updates == 1);
  M5Cardputer.Keyboard.changed = true;
  M5Cardputer.Keyboard.pressed = true;
  M5Cardputer.Keyboard.state.del = true;
  loop();
  assert(Gps::closes == 1 && testRollbackCalls == 1 && Gps::updates == 1);
  assert(M5Cardputer.Display.lines[32].find("Falha ao voltar") != std::string::npos);
  std::puts("PASS: modulo GPS abre, atualiza e pede retorno");
}
