#include <cassert>
#include <cstring>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Sound.cpp"
#include "../../CardputerOS/Launcher.cpp"
#include "../../CardputerOS/Settings.cpp"

namespace CardputerOS {
namespace MemoryManager {
Stats stats() { return {100 * 1024, 50 * 1024, false}; }
uint32_t releaseAll() { return 0; }
}
namespace AppStore {
bool meshEnabled() { return false; }
bool installerMode() { return true; }
bool setMeshEnabledAndRestart(bool) { return true; }
}
}

int main() {
  using namespace CardputerOS;
  testPreferenceBytes().clear();
  Language::load();
  assert(Language::current() == Language::Id::PT);
  assert(!Language::hasError());

  Settings::drawSettings();
  for (int i = 0; i < 5; ++i) Settings::handleDirection(Direction::Down);
  assert(M5Cardputer.Display.lines[82].find("Idioma") != std::string::npos);
  Settings::handleDirection(Direction::Right);
  assert(Language::current() == Language::Id::EN);
  assert(M5Cardputer.Display.lines[82].find("Language") != std::string::npos);
  Launcher::drawMenu();
  assert(M5Cardputer.Display.lines[54].find("Library") != std::string::npos);

  Language::load();
  assert(Language::current() == Language::Id::EN);
  Settings::handleEnter();
  assert(Language::current() == Language::Id::ES);
  assert(M5Cardputer.Display.lines[22].find("Brillo") != std::string::npos);
  Settings::handleEnter();
  assert(Language::current() == Language::Id::FR);
  assert(M5Cardputer.Display.lines[82].find("Langue") != std::string::npos);
  Launcher::drawMenu();
  assert(M5Cardputer.Display.lines[54].find("Livres") != std::string::npos);
  Settings::handleEnter();
  assert(Language::current() == Language::Id::PT);
  Settings::handleDirection(Direction::Left);
  assert(Language::current() == Language::Id::FR);
  Language::load();
  assert(Language::current() == Language::Id::FR);

  assert(!Language::set(static_cast<Language::Id>(255)));
  assert(Language::current() == Language::Id::FR);
  Preferences preferences;
  assert(preferences.begin("cpos", false));
  assert(preferences.putUInt("language", 255) == sizeof(uint32_t));
  preferences.end();
  Language::load();
  assert(Language::current() == Language::Id::PT);
  assert(Language::hasError());
  assert(Language::set(Language::Id::PT));
  assert(!Language::hasError());
}
