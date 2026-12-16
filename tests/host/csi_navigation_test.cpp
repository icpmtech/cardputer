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
#include "../../CardputerOS/CsiSignal.cpp"
#include "../../CardputerOS/CsiPlaces.cpp"
#include "../../CardputerOS/WifiCsi.cpp"
#include "../../CardputerOS/CardputerOS.cpp"

int main() {
  using namespace CardputerOS;
  setup();
  handleKey('8');
  assert(currentScreen() == Screen::WifiCsi);
  assert(M5Cardputer.Display.lines[49].find("CSI requer o Cardputer") !=
         std::string::npos);
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  handleKey('w');
  assert(currentScreen() == Screen::Sabemos);
  assert(CardputerOS::Sabemos::wifiReturnToCsi);
  handleBack();
  assert(currentScreen() == Screen::WifiCsi);
  assert(!CardputerOS::Sabemos::wifiReturnToCsi);
  handleKey('w');
  CardputerOS::Sabemos::sabemosPhase = CardputerOS::Sabemos::SabemosPhase::WifiReady;
  CardputerOS::Sabemos::drawSabemos();
  assert(M5Cardputer.Display.lines[120].find("BACKSPACE: Wi-Fi CSI") != std::string::npos);
  handleBack();
  assert(currentScreen() == Screen::WifiCsi);
#endif
  CardputerOS::WifiCsi::errorText[0] = '\0';
  CardputerOS::WifiCsi::running = true;
  CardputerOS::WifiCsi::draw();
  assert(M5Cardputer.Display.lines[105].find("Pessoas: so movimento") != std::string::npos);
  handleBack();
  assert(currentScreen() == Screen::Menu);
  handleKey('6');
  assert(currentScreen() == Screen::Explorer);
}
