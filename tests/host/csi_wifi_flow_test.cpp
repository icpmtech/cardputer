#include <cassert>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/CsiSignal.cpp"
#include "../../CardputerOS/CsiPlaces.cpp"
#include "../../CardputerOS/WifiCsi.cpp"

namespace CardputerOS {
namespace AppStore {
bool testInstaller = false;
Screen testTarget = Screen::Menu;
bool installerMode() { return testInstaller; }
void restartWithoutMesh(Screen target) {
  testInstaller = true;
  testTarget = target;
}
}
namespace Sabemos {
int wifiSetupCalls = 0;
void openWifiSettingsFromCsi() { ++wifiSetupCalls; }
}
}

int main() {
  using namespace CardputerOS;
  WifiCsi::open();
  WifiCsi::handleKey('w');
  assert(M5Cardputer.Display.lines[30].find("Reiniciar sem Meshtastic?") != std::string::npos);
  WifiCsi::handleKey('n');
  assert(!AppStore::installerMode());
  assert(Sabemos::wifiSetupCalls == 0);

  WifiCsi::handleKey('w');
  WifiCsi::handleKey('y');
  assert(AppStore::installerMode());
  assert(AppStore::testTarget == Screen::WifiCsi);
  assert(Sabemos::wifiSetupCalls == 1);

  WifiCsi::handleKey('w');
  assert(Sabemos::wifiSetupCalls == 2);
}
