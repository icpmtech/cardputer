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
}
namespace MemoryManager {
Stats stats() { return {200000, 100000, wifi}; }
uint32_t releaseWifi() { wifi = false; return 0; }
}
}

int main() {
  using namespace CardputerOS;
  using namespace CardputerOS::BleScanner;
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
  assert(close());
  assert(!NimBLEDevice::initialized && installerLeft);

  testInitTask = nullptr;
  testNvsResult = 1;
  open(true);
  assert(!testInitTask);
  assert(M5Cardputer.Display.lines[35].find("NVS") != std::string::npos);
  assert(close());
  std::puts("PASS: BLE confirmation, restart, passive scan, pages and cleanup");
}
