#include <cassert>

#include "../../CardputerOS/Navigation.h"
#include "M5Cardputer.h"

void setup();
namespace CardputerOS {
void handleKey(char key);
void handleBack();
}

int main() {
  using namespace CardputerOS;
  setup();
  handleKey('d');
  assert(currentScreen() == Screen::Rf);
  assert(M5Cardputer.Display.lines[3].find("RF | ESPECTRO") != std::string::npos);
  handleKey('v');
  assert(M5Cardputer.Display.lines[3].find("RF | CASCATA") != std::string::npos);
  handleBack();
  assert(currentScreen() == Screen::Menu);
  handleKey('r');
  assert(currentScreen() == Screen::SubGhz);
  assert(M5Cardputer.Display.lines[3].find("SUB-GHZ") != std::string::npos);
  handleBack();
  assert(currentScreen() == Screen::Menu);
}
