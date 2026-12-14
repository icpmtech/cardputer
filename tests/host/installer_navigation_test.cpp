#include <cassert>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Sound.cpp"
#include "../../CardputerOS/Launcher.cpp"
#include "../../CardputerOS/SabemosFeed.cpp"
#include "../../CardputerOS/WifiVault.cpp"
#include "../../CardputerOS/Sabemos.cpp"
#include "../../CardputerOS/KeyboardTest.cpp"
#include "../../CardputerOS/Sensors.cpp"
#include "../../CardputerOS/Storage.cpp"
#include "../../CardputerOS/Settings.cpp"
#include "../../CardputerOS/CardputerOS.cpp"

namespace CardputerOS {
namespace FirmwareInstall {
String selectedPath;
bool installedSelected = false;
void open(const String& path) {
  selectedPath = path;
  setScreen(Screen::FirmwareInstall);
}
void openInstalled() {
  installedSelected = true;
  setScreen(Screen::FirmwareInstall);
}
void handleKey(char) {}
void handleEnter() {}
bool handleBack() {
  Storage::returnToExplorer();
  return true;
}
void update() {}
}
}

int main() {
  using namespace CardputerOS;
  SD.present = true;
  SD.add("/", true);
  SD.add("/app.BIN", false, "firmware");
  SD.add("/read.txt", false, "texto");
  SD.add("/other.pdf", false, "nao suportado");
  setup();
  handleKey('6');
  assert(currentScreen() == Screen::Explorer);
  handleEnter();
  assert(currentScreen() == Screen::FirmwareInstall);
  assert(FirmwareInstall::selectedPath == "/app.BIN");
  handleBack();
  CardputerOS::handleDirection(CardputerOS::Direction::Down);
  handleEnter();
  assert(currentScreen() == Screen::Reader);
  handleBack();
  CardputerOS::handleDirection(CardputerOS::Direction::Down);
  handleEnter();
  assert(currentScreen() == Screen::Explorer);
  assert(M5Cardputer.Display.lines[105].find("Formato nao suportado") != std::string::npos);
  handleKey('i');
  assert(FirmwareInstall::installedSelected);
  assert(currentScreen() == Screen::FirmwareInstall);
}
