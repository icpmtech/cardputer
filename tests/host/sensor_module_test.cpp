#include <cassert>
#include <cstdio>
#include <M5Cardputer.h>
#include <esp_ota_ops.h>
#include "../../modules/ModuleRuntime.cpp"
#include "../../modules/SensorModule.cpp"

namespace CardputerOS {
namespace Ui {
void frame(const char*, const char*) { M5Cardputer.Display.fillScreen(0); }
}
namespace Sound {
void begin() {}
}
namespace SensorApps {
int opens = 0;
int closes = 0;
int updates = 0;
int backgrounds = 0;
Screen opened = Screen::Menu;
char lastKey = 0;
void open(Screen screen) { ++opens; opened = screen; }
void close() { ++closes; }
void update() { ++updates; }
void background() { ++backgrounds; }
void handleKey(char key) { lastKey = key; }
}
}

int main() {
  using namespace CardputerOS;
  assert(verifyRollbackLater());
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_0;
  setup();
  assert(SensorApps::opens == 0);
  assert(M5Cardputer.Display.lines[32].find("Arranque seguro") != std::string::npos);
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_1;
  testOtaState = ESP_OTA_IMG_VALID;
  setup();
  assert(SensorApps::opens == 0);
  testOtaState = ESP_OTA_IMG_PENDING_VERIFY;
  testRollbackPossible = false;
  setup();
  assert(SensorApps::opens == 0);
  testRollbackPossible = true;
  testOtaStateResult = ESP_FAIL;
  setup();
  assert(SensorApps::opens == 0);
  testOtaStateResult = ESP_OK;
  setup();
  assert(SensorApps::opens == 1);
  assert(SensorApps::opened == Screen::CARDPUTER_MODULE_SCREEN);
  M5Cardputer.Keyboard.changed = true;
  M5Cardputer.Keyboard.pressed = true;
  M5Cardputer.Keyboard.state.word = {'Z'};
  loop();
  assert(SensorApps::lastKey == 'z' && SensorApps::updates == 1);
  assert(SensorApps::backgrounds == (SensorApps::opened == Screen::Battery ? 1 : 0));
  M5Cardputer.Keyboard.state.del = true;
  loop();
  assert(SensorApps::closes == 1 && testRollbackCalls == 1);
  assert(M5Cardputer.Display.lines[32].find("Falha ao voltar") != std::string::npos);
  loop();
  assert(testRollbackCalls == 1 && SensorApps::updates == 1);
  testRollbackResult = ESP_OK;
  M5Cardputer.Keyboard.state = {};
  setup();
  M5Cardputer.Keyboard.state.del = true;
  loop();
  assert(testRollbackCalls == 2);
  assert(M5Cardputer.Display.lines[32].find("Falha ao voltar") != std::string::npos);
  std::puts("PASS: modulo de sensor exige rollback e informa falha de regresso");
}
