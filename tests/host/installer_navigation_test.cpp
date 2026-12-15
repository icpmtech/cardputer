#include <cassert>
#include <cstdio>
#include <string>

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
namespace AppStore {
bool busy() { return false; }
int opened = 0;
void open() {
  ++opened;
  setScreen(Screen::Apps);
}
void returnHere() {}
void handleKey(char) {}
void handleEnter() {}
bool handleBack() { return false; }
void handleDirection(Direction) {}
void update() {}
bool takeInstallerBoot() { return false; }
bool installerMode() { return false; }
Screen bootTarget() { return Screen::Apps; }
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

  // Criar pasta: N, escrever, BACKSPACE apaga a ultima letra, ENTER cria.
  handleBack();
  assert(currentScreen() == Screen::Explorer);
  handleKey('n');
  assert(M5Cardputer.Display.lines[45].find("Nome: _") != std::string::npos);
  for (char c : std::string("Jogos x")) handleKey(c);
  handleBack();  // apaga o 'x'
  assert(M5Cardputer.Display.lines[45].find("Nome: jogos__") != std::string::npos);
  handleBack();  // apaga o '_'
  handleEnter();
  assert(SD.files.count("/jogos") && SD.files["/jogos"]->directory);
  assert(M5Cardputer.Display.lines[105].find("Pasta criada") != std::string::npos);
  // Seta e teclas nao mexem na lista durante a confirmacao de apagar.
  handleKey('d');
  assert(M5Cardputer.Display.lines[44].find("jogos") != std::string::npos);
  handleKey('n');
  assert(SD.files.count("/jogos"));
  // Pasta com conteudo: recusada.
  SD.add("/jogos/a.txt", false, "x");
  handleKey('d');
  handleKey('y');
  assert(SD.files.count("/jogos"));
  assert(M5Cardputer.Display.lines[105].find("nao esta vazia") != std::string::npos);
  SD.remove("/jogos/a.txt");
  handleKey('d');
  handleKey('y');
  assert(!SD.files.count("/jogos"));
  assert(M5Cardputer.Display.lines[105].find("Apagado") != std::string::npos);
  // Apagar ficheiro e cancelar com BACKSPACE.
  handleKey('d');
  handleBack();
  assert(currentScreen() == Screen::Explorer);
  handleKey('n');
  handleBack();  // nome vazio: sai sem criar
  assert(M5Cardputer.Display.lines[105].find("Apagado") != std::string::npos);
  // Menu: A abre a app Apps; BACKSPACE (handleBack devolve false) volta ao menu.
  handleBack();
  handleBack();
  assert(currentScreen() == Screen::Menu);
  handleKey('a');
  assert(currentScreen() == Screen::Apps && AppStore::opened == 1);
  handleBack();
  assert(currentScreen() == Screen::Menu);
  std::puts("PASS explorador: instalar BIN, criar pasta e apagar; menu Apps");
}
