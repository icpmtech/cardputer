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
#include "../../CardputerOS/Gps.cpp"
#include "../../CardputerOS/CardputerOS.cpp"

int main() {
  using namespace CardputerOS;
  assert(!Gps::freshPosition(false, 0));
  assert(Gps::freshPosition(true, 5000));
  assert(!Gps::freshPosition(true, 5001));
  setup();
  handleKey('9');
  assert(currentScreen() == Screen::Gps);
  assert(M5Cardputer.Display.lines[25].find("GPS requer o CAP") != std::string::npos);
  assert(M5Cardputer.Display.lines[96].find("nao disponiveis") != std::string::npos);
  handleBack();
  assert(currentScreen() == Screen::Menu);
}
