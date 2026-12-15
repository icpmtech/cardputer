#include <cassert>
#include <cstring>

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
  using namespace CardputerOS::Sabemos;
  setup();
  handleKey('7');
  assert(currentScreen() == Screen::Settings);
  handleKey('w');
  assert(currentScreen() == Screen::Sabemos);
  assert(sabemosPhase == SabemosPhase::Error);
  handleBack();
  assert(currentScreen() == Screen::Settings);

  setScreen(Screen::Sabemos);
  wifiSettingsOnly = true;
  sabemosPhase = SabemosPhase::Networks;
  wifiNetworkCount = 2;
  selectedWifiNetwork = 0;
  std::strcpy(wifiNetworks[0].ssid, "Primeira");
  std::strcpy(wifiNetworks[1].ssid, "RedeSelecionada");
  Keyboard_Class::KeysState keys;
  CardputerOS::handleDirection(CardputerOS::Direction::Down);
  assert(selectedWifiNetwork == 1);
  keys = {};
  keys.fn = true;
  keys.word = {';'};
  processKeys(keys, true);
  assert(selectedWifiNetwork == 0);
  keys = {};
  processKeys(keys, false);
  keys.fn = true;
  keys.word = {'.'};
  processKeys(keys, true);
  assert(selectedWifiNetwork == 1);
  keys = {};
  processKeys(keys, false);
  keys = {};
  keys.enter = true;
  processSabemosKeys(keys);
  assert(sabemosPhase == SabemosPhase::EnterPassword);
  assert(std::strcmp(wifiSsid, "RedeSelecionada") == 0);
  keys = {};
  keys.word = {'s', 'e', 'g', 'r', 'e', 'd', 'o'};
  processSabemosKeys(keys);
  assert(M5Cardputer.Display.lines[43].find("segredo") != std::string::npos);
  assert(M5Cardputer.Display.lines[66].find("texto visivel") != std::string::npos);
  keys = {};
  keys.tab = true;
  processSabemosKeys(keys);
  assert(M5Cardputer.Display.lines[43].find("*******") != std::string::npos);
  processSabemosKeys(keys);
  assert(M5Cardputer.Display.lines[43].find("segredo") != std::string::npos);
  keys = {};
  keys.fn = true;
  keys.del = true;
  processSabemosKeys(keys);
  assert(currentScreen() == Screen::Settings);
  assert(sabemosInputLength == 0 && sabemosInput[0] == '\0');

  setScreen(Screen::Sabemos);
  wifiSettingsOnly = true;
  sabemosPhase = SabemosPhase::Networks;
  keys = {};
  keys.word = {'m'};
  processSabemosKeys(keys);
  assert(sabemosPhase == SabemosPhase::EnterSsid);
  keys.word = {'O', 'c', 'u', 'l', 't', 'a'};
  processSabemosKeys(keys);
  keys = {};
  keys.enter = true;
  processSabemosKeys(keys);
  assert(std::strcmp(wifiSsid, "Oculta") == 0);
  assert(sabemosPhase == SabemosPhase::EnterPassword);
  assert(showWifiPassword);
}
