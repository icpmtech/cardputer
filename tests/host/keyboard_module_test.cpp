#include <cassert>
#include <cstdio>
#include <M5Cardputer.h>
#include <esp_ota_ops.h>
#include "../../modules/ModuleRuntime.cpp"
#include "../../modules/KeyboardModule.cpp"

namespace CardputerOS {
namespace Ui {
void frame(const char*, const char*) { M5Cardputer.Display.fillScreen(0); }
}
namespace KeyboardTest {
int clears = 0;
int draws = 0;
int inputs = 0;
void clearKeyboardText() { ++clears; }
void drawKeyboardTest() { ++draws; }
void processKeyboardTestKeys(const Keyboard_Class::KeysState& keys) {
  ++inputs;
  if (keys.fn && keys.del) showMenu();
}
}
}

int main() {
  using namespace CardputerOS;
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_0;
  setup();
  assert(KeyboardTest::clears == 0);
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_1;
  setup();
  assert(KeyboardTest::clears == 1 && KeyboardTest::draws == 1);
  M5Cardputer.Keyboard.changed = true;
  M5Cardputer.Keyboard.pressed = false;
  loop();
  assert(KeyboardTest::inputs == 1);
  M5Cardputer.Keyboard.state.fn = true;
  M5Cardputer.Keyboard.state.del = true;
  loop();
  assert(testRollbackCalls == 1);
  assert(M5Cardputer.Display.lines[32].find("Falha ao voltar") != std::string::npos);
  std::puts("PASS: modulo de teclado processa alteracoes e pede retorno");
}
