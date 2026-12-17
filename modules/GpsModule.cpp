#include "ModuleRuntime.h"
#include "Navigation.h"
#include "Gps.h"
#include <M5Cardputer.h>

namespace CardputerOS {
Screen currentScreen() { return Screen::Gps; }
}

void setup() {
  using namespace CardputerOS;
  if (!ModuleRuntime::begin(false)) return;
  Gps::open();
}

void loop() {
  using namespace CardputerOS;
  M5Cardputer.update();
  if (ModuleRuntime::ready()) {
    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed() &&
        M5Cardputer.Keyboard.keysState().del) {
      Gps::close();
      ModuleRuntime::returnToOs();
    }
    if (ModuleRuntime::ready()) Gps::update();
  }
  delay(10);
}
