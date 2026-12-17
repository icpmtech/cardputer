#include "ModuleRuntime.h"
#include "Navigation.h"
#include "Sensors.h"
#include "Ui.h"
#include <M5Cardputer.h>

namespace CardputerOS {
Screen currentScreen() { return Screen::Sensors; }
}

void setup() {
  using namespace CardputerOS;
  if (!ModuleRuntime::begin(true)) return;
  Ui::frame("SENSORES", "BACKSPACE: menu");
  Sensors::updateSensors(true);
}

void loop() {
  using namespace CardputerOS;
  M5Cardputer.update();
  if (ModuleRuntime::ready()) {
    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed() &&
        M5Cardputer.Keyboard.keysState().del) {
      ModuleRuntime::returnToOs();
    }
    if (ModuleRuntime::ready()) Sensors::updateSensors();
  }
  delay(10);
}
