#include <cassert>
#include <cstdio>
#include <M5Cardputer.h>
#include <esp_ota_ops.h>
#include "../../modules/ModuleRuntime.cpp"
#include "../../modules/SubGhzModule.cpp"

namespace CardputerOS {
namespace Ui {
void frame(const char*, const char*) { M5Cardputer.Display.fillScreen(0); }
}
namespace Sound {
void begin() {}
}
namespace SubGhz {
int opens = 0;
bool openedRf = false;
int closes = 0;
int updates = 0;
int enters = 0;
int directions = 0;
bool input = false;
bool backHandled = false;
char lastKey = 0;
Direction lastDirection = Direction::Up;
void open(bool rf) { ++opens; openedRf = rf; }
void close() { ++closes; }
void update() { ++updates; }
void handleKey(char key) { lastKey = key; }
void handleEnter() { ++enters; }
void handleDirection(Direction direction) { ++directions; lastDirection = direction; }
bool handleBack() { return backHandled; }
bool wantsTextInput() { return input; }
}
}

int main() {
  using namespace CardputerOS;
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_1;
  setup();
  assert(SubGhz::opens == 1 && SubGhz::openedRf == (CARDPUTER_MODULE_RF != 0));
  assert(currentScreen() == (CARDPUTER_MODULE_RF ? Screen::Rf : Screen::SubGhz));
  assert(SubGhz::lastKey == CARDPUTER_MODULE_LAUNCH_KEY);
  M5Cardputer.Keyboard.changed = true;
  M5Cardputer.Keyboard.pressed = true;
  M5Cardputer.Keyboard.state.word = {'.'};
  loop();
  assert(SubGhz::directions == 1 && SubGhz::lastDirection == Direction::Down);
  SubGhz::input = true;
  loop();
  assert(SubGhz::directions == 1 && SubGhz::lastKey == '.');
  M5Cardputer.Keyboard.state = {};
  M5Cardputer.Keyboard.state.enter = true;
  loop();
  assert(SubGhz::enters == 1);
  M5Cardputer.Keyboard.state = {};
  M5Cardputer.Keyboard.state.del = true;
  SubGhz::backHandled = true;
  loop();
  assert(SubGhz::closes == 0 && testRollbackCalls == 0);
  SubGhz::backHandled = false;
  loop();
  assert(SubGhz::closes == 1 && testRollbackCalls == 1);
  assert(M5Cardputer.Display.lines[32].find("Falha ao voltar") != std::string::npos);
  std::puts("PASS: modulo Sub-GHz preserva texto, navegacao e retorno");
}
