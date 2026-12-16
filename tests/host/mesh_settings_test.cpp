#include <cassert>
#include <cstdio>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Sound.cpp"
#include "../../CardputerOS/Settings.cpp"

namespace CardputerOS {
namespace MemoryManager {
Stats stats() { return {100 * 1024, 50 * 1024, false}; }
uint32_t releaseAll() { return 0; }
}
namespace AppStore {
bool enabled = true;
bool temporary = false;
bool failSave = false;
int saves = 0;
bool meshEnabled() { return enabled; }
bool installerMode() { return temporary || !enabled; }
bool setMeshEnabledAndRestart(bool value) {
  ++saves;
  if (failSave) return false;
  enabled = value;
  return true;
}
}
}

int main() {
  using namespace CardputerOS;
  Settings::drawSettings();
  for (int i = 0; i < 4; ++i) Settings::handleDirection(Direction::Down);
  assert(M5Cardputer.Display.lines[70].find("Meshtastic") != std::string::npos);
  Settings::handleEnter();
  assert(M5Cardputer.Display.lines[30].find("Desligar") != std::string::npos);
  Settings::handleKey('n');
  assert(AppStore::enabled && AppStore::saves == 0);

  Settings::handleEnter();
  assert(Settings::handleBack());
  assert(AppStore::saves == 0);
  Settings::handleEnter();
  AppStore::failSave = true;
  Settings::handleKey('y');
  assert(AppStore::enabled && AppStore::saves == 1);
  assert(M5Cardputer.Display.lines[96].find("Erro") != std::string::npos);

  AppStore::failSave = false;
  Settings::handleEnter();
  Settings::handleKey('y');
  assert(!AppStore::enabled && AppStore::saves == 2);
  Settings::handleEnter();
  assert(M5Cardputer.Display.lines[30].find("Ligar") != std::string::npos);
  Settings::handleKey('y');
  assert(AppStore::enabled && AppStore::saves == 3);
  AppStore::temporary = true;
  Settings::drawSettings();
  assert(M5Cardputer.Display.lines[70].find("TEMP") != std::string::npos);
  std::puts("PASS: escolha Meshtastic e confirmacao");
}
