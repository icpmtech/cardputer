#include <cassert>
#include <cstdio>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/BleScanner.cpp"

namespace {
bool installer = false;
bool transfer = false;
bool wifi = true;
bool restartRequested = false;
bool installerLeft = false;
CardputerOS::Screen target = CardputerOS::Screen::Apps;
}
namespace CardputerOS {
void showMenu() {}
namespace AppStore {
bool installerMode() { return installer; }
bool busy() { return transfer; }
void restartWithoutMesh(Screen next) { restartRequested = true; target = next; }
Screen bootTarget() { return target; }
void leaveInstallerMode() { installerLeft = true; }
}
namespace Sabemos {
bool busy() { return transfer; }
void cancelAutoConnect() {}
}
namespace MemoryManager {
Stats stats() { return {200000, 100000, wifi}; }
uint32_t releaseWifi() { wifi = false; return 0; }
}
}

int main() {
  using namespace CardputerOS;
  using namespace CardputerOS::BleScanner;
  const char* titles[] = {"PROCURA BLE", "BLE SCANNER", "BUSQUEDA BLE", "RECHERCHE BLE"};
  const char* warnings[] = {"Wi-Fi sera desligado.", "Wi-Fi will be turned off.",
                            "Se apagara el Wi-Fi.", "Wi-Fi sera desactive."};
  for (int i = 0; i < 4; ++i) {
    assert(Language::set(static_cast<Language::Id>(i)));
    open();
    assert(M5Cardputer.Display.lines[3] == titles[i]);
    assert(M5Cardputer.Display.lines[29] == warnings[i]);
  }
  assert(Language::set(Language::Id::PT));
  open();
  assert(wifi && !restartRequested && !testInitTask);
  assert(M5Cardputer.Display.lines[29].find("Wi-Fi") != std::string::npos);
  handleEnter();
  assert(restartRequested && target == Screen::BleScanner && wifi);

  installer = true;
  open(true);
  assert(!wifi && testInitTask && !close());
  testInitTask(nullptr);
  update();
  assert(NimBLEDevice::scan.scanning && !NimBLEDevice::scan.active);
  assert(NimBLEDevice::scan.maxResults == 0);
  for (int i = 0; i < 4; ++i) {
    NimBLEAdvertisedDevice device;
    device.address.bytes[0] = static_cast<uint8_t>(i);
    device.name = "Teste";
    NimBLEDevice::scan.callback->onResult(&device);
  }
  testMillis = 500;
  update();
  assert(M5Cardputer.Display.lines[23].find("4") != std::string::npos);
  handleDirection(Direction::Down);
  assert(M5Cardputer.Display.lines[23].find("2/2") != std::string::npos);
  handleKey('v');
  assert(M5Cardputer.Display.lines[58].find("ficticio") != std::string::npos);
  assert(M5Cardputer.Display.circles >= 6);
  handleKey('v');
  assert(M5Cardputer.Display.lines[50].find("recolher") != std::string::npos);
  testMillis = 2500;
  update();
  assert(M5Cardputer.Display.lines[22].find("temporal") != std::string::npos);
  assert(M5Cardputer.Display.linesDrawn > 0);
  handleKey('v');
  assert(M5Cardputer.Display.lines[23].find("2/2") != std::string::npos);
  assert(!close() && ESP.restarts == 1 && NimBLEDevice::initialized);
  assert(!installerLeft);
  NimBLEDevice::initialized = false;
  NimBLEDevice::scan = NimBLEScan{};

  testInitTask = nullptr;
  testNvsResult = 1;
  open(true);
  assert(!testInitTask);
  assert(M5Cardputer.Display.lines[35].find("NVS") != std::string::npos);
  assert(close());

  testNvsResult = ESP_OK;
  target = Screen::Apps;
  installerLeft = false;
  transfer = true;
  wifi = true;
  open();
  handleEnter();
  assert(wifi && M5Cardputer.Display.lines[35].find("Transferencia") != std::string::npos);
  assert(close() && !installerLeft);
  transfer = false;

  NimBLEDevice::scan = NimBLEScan{};
  NimBLEDevice::scan.startOk = false;
  open(true);
  testInitTask(nullptr);
  update();
  assert(M5Cardputer.Display.lines[35].find("Falha") != std::string::npos);
  assert(!close() && ESP.restarts == 2);
  NimBLEDevice::initialized = false;

  NimBLEDevice::scan = NimBLEScan{};
  open(true);
  testInitTask(nullptr);
  update();
  assert(!close() && ESP.restarts == 3);
  std::puts("PASS: BLE confirmation, scan, visualizations and safe restart");
}
