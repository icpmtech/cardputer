#include <cassert>
#include <cstdio>
#include <M5Cardputer.h>
#include <esp_ota_ops.h>
#include "../../modules/ModuleRuntime.cpp"
#include "../../modules/TempoModule.cpp"

namespace CardputerOS {
namespace Ui {
void frame(const char*, const char*) { M5Cardputer.Display.fillScreen(0); }
}
namespace Sabemos {
int updates = 0;
void updateAutoConnect() { ++updates; }
}
namespace Tempo {
int opens = 0;
int closes = 0;
int updates = 0;
int enters = 0;
int directions = 0;
bool backHandled = false;
char lastKey = 0;
Direction lastDirection = Direction::Up;
void open() { ++opens; }
void close() { ++closes; }
void update() { ++updates; }
void handleKey(char key) { lastKey = key; }
void handleEnter() { ++enters; }
void handleDirection(Direction direction) { ++directions; lastDirection = direction; }
bool handleBack() { return backHandled; }
}
}

int main() {
  using namespace CardputerOS;
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_0;
  setup();
  assert(Tempo::opens == 0);
  testRunningPartition.subtype = ESP_PARTITION_SUBTYPE_APP_OTA_1;
  setup();
  assert(Tempo::opens == 1 && currentScreen() == Screen::Tempo);
  M5Cardputer.Keyboard.changed = true;
  M5Cardputer.Keyboard.pressed = true;
  M5Cardputer.Keyboard.state.word = {'L', '.'};
  loop();
  assert(Tempo::lastKey == 'l' && Tempo::directions == 1);
  assert(Tempo::lastDirection == Direction::Down);
  assert(Tempo::updates == 1 && Sabemos::updates == 1);
  M5Cardputer.Keyboard.state = {};
  M5Cardputer.Keyboard.state.enter = true;
  loop();
  assert(Tempo::enters == 1);
  M5Cardputer.Keyboard.state = {};
  M5Cardputer.Keyboard.state.del = true;
  Tempo::backHandled = true;
  loop();
  assert(Tempo::closes == 0 && testRollbackCalls == 0);
  Tempo::backHandled = false;
  loop();
  assert(Tempo::closes == 1 && testRollbackCalls == 1);
  assert(M5Cardputer.Display.lines[32].find("Falha ao voltar") != std::string::npos);
  std::puts("PASS: modulo Tempo navega e regressa pelo rollback");
}
