#include "ModuleRuntime.h"
#include "KeyboardTest.h"
#include "Navigation.h"
#include <M5Cardputer.h>

namespace CardputerOS {
Screen currentScreen() { return Screen::KeyboardTest; }
void showMenu() { ModuleRuntime::returnToOs(); }
}

void setup() {
  using namespace CardputerOS;
  if (!ModuleRuntime::begin(false)) return;
  KeyboardTest::clearKeyboardText();
  KeyboardTest::drawKeyboardTest();
}

void loop() {
  using namespace CardputerOS;
  M5Cardputer.update();
  if (ModuleRuntime::ready() && M5Cardputer.Keyboard.isChange()) {
    KeyboardTest::processKeyboardTestKeys(M5Cardputer.Keyboard.keysState());
  }
  delay(10);
}
