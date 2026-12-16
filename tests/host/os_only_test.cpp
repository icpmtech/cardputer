#include <cassert>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Sound.cpp"
#include "../../CardputerOS/Launcher.cpp"
#include "../../CardputerOS/SabemosFeed.cpp"
#include "../../CardputerOS/WifiVault.cpp"
#include "../../CardputerOS/Sabemos.cpp"
#include "../../CardputerOS/Pesquisa.cpp"
#include "../../CardputerOS/KeyboardTest.cpp"
#include "../../CardputerOS/Sensors.cpp"
#include "../../CardputerOS/SensorApps.cpp"
#include "../../CardputerOS/MemoryManager.cpp"
#include "../../CardputerOS/Storage.cpp"
#include "../../CardputerOS/Settings.cpp"
#include "../../CardputerOS/CardputerOS.cpp"

int main() {
  using namespace CardputerOS;
  setup();
  assert(M5Cardputer.Display.lines[90].find("microSD") != std::string::npos);
  assert(M5Cardputer.Display.lines[90].find("Meshtastic") == std::string::npos);

  auto hasSdIcon = [](int color) {
    for (const auto& rect : M5Cardputer.Display.roundedRects) {
      if (rect.x == 192 && rect.y == 73 && rect.width == 12 &&
          rect.height == 12 && rect.color == color) return true;
    }
    return false;
  };
  assert(hasSdIcon(Launcher::APPS[5].color));
  assert(Launcher::handleKey('6'));
  Launcher::drawMenu();
  assert(hasSdIcon(Ui::UI_BACKGROUND));

  handleKey('e');
  assert(Launcher::selectedScreen() == Screen::Settings);
  handleKey('d');
  assert(Launcher::selectedScreen() == Screen::Settings);
  handleKey('a');
  assert(Launcher::selectedScreen() == Screen::Settings);
  handleKey('q');
  assert(Launcher::selectedScreen() == Screen::Library);

  handleKey('6');
  assert(currentScreen() == Screen::Explorer);
  handleBack();
  handleKey('7');
  assert(currentScreen() == Screen::Settings);
  handleBack();
  handleKey('8');
  assert(currentScreen() == Screen::Menu);
  handleKey('5');
  assert(currentScreen() == Screen::Sabemos);
  assert(M5Cardputer.Display.lines[82].find("Teclado integrado") != std::string::npos);
  handleBack();
  handleKey('3');
  assert(currentScreen() == Screen::About);
  assert(M5Cardputer.Display.lines[59].find("Sem LoRa") != std::string::npos);
}
