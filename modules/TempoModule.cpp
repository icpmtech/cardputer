#include "ModuleRuntime.h"
#include "ModuleKeys.h"
#include "Navigation.h"
#include "Sabemos.h"
#include "SdBus.h"
#include "Tempo.h"
#include <M5Cardputer.h>

namespace CardputerOS {
Screen currentScreen() { return Screen::Tempo; }
}

void setup() {
  using namespace CardputerOS;
  if (!ModuleRuntime::begin(false)) return;
  SdBus::begin();
  Tempo::open();
}

void loop() {
  using namespace CardputerOS;
  M5Cardputer.update();
  if (ModuleRuntime::ready()) {
    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
      const auto keys = M5Cardputer.Keyboard.keysState();
      if (keys.del) {
        if (!Tempo::handleBack()) {
          Tempo::close();
          ModuleRuntime::returnToOs();
        }
      } else if (keys.enter) {
        Tempo::handleEnter();
      } else {
        for (char key : keys.word) {
          Direction direction;
          if (ModuleKeys::direction(key, direction)) Tempo::handleDirection(direction);
          else {
            if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
            Tempo::handleKey(key);
          }
        }
      }
    }
    if (ModuleRuntime::ready()) {
      Sabemos::updateAutoConnect();
      Tempo::update();
    }
  }
  delay(10);
}
