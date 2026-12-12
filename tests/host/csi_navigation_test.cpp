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
  CardputerOS::WifiCsi::errorText[0] = '\0';
  CardputerOS::WifiCsi::running = true;
  CardputerOS::WifiCsi::draw();
  assert(M5Cardputer.Display.circles == 3);
  assert(M5Cardputer.Display.lines[86].find("SEM posicao") != std::string::npos);
  assert(M5Cardputer.Display.lines[98].find("identificacao") != std::string::npos);
  handleBack();
  assert(currentScreen() == Screen::Menu);
  handleKey('6');
  assert(currentScreen() == Screen::Explorer);
}
