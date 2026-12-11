#include <cassert>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Launcher.cpp"
#include "../../CardputerOS/SabemosFeed.cpp"
#include "../../CardputerOS/Sabemos.cpp"
#include "../../CardputerOS/KeyboardTest.cpp"
#include "../../CardputerOS/Sensors.cpp"
#include "../../CardputerOS/Storage.cpp"
#include "../../CardputerOS/Settings.cpp"
#include "../../CardputerOS/CsiSignal.cpp"
#include "../../CardputerOS/WifiCsi.cpp"
#include "../../CardputerOS/CardputerOS.cpp"

int main() {
  using namespace CardputerOS;
  setup();
  handleKey('8');
  assert(currentScreen() == Screen::WifiCsi);
  assert(M5Cardputer.Display.lines[25].find("CSI requer o Cardputer") !=
         std::string::npos);
  handleBack();
  assert(currentScreen() == Screen::Menu);
  handleKey('6');
  assert(currentScreen() == Screen::Explorer);
}
