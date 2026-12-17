#include "ModuleKeys.h"
#include "ModuleRuntime.h"
#include "Navigation.h"
#include "SdBus.h"
#include "Sound.h"
#include "SubGhz.h"
#include <M5Cardputer.h>

#ifndef CARDPUTER_MODULE_RF
#define CARDPUTER_MODULE_RF 0
#endif

#ifndef CARDPUTER_MODULE_LAUNCH_KEY
#define CARDPUTER_MODULE_LAUNCH_KEY 0
#endif

namespace CardputerOS {
Screen currentScreen() { return CARDPUTER_MODULE_RF ? Screen::Rf : Screen::SubGhz; }
}

void setup() {
  using namespace CardputerOS;
  if (!ModuleRuntime::begin(false)) return;
  SdBus::begin();
  Sound::begin();
  SubGhz::open(CARDPUTER_MODULE_RF);
  if (CARDPUTER_MODULE_LAUNCH_KEY) SubGhz::handleKey(CARDPUTER_MODULE_LAUNCH_KEY);
}

void loop() {
  using namespace CardputerOS;
  M5Cardputer.update();
  if (ModuleRuntime::ready()) {
    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
      const auto keys = M5Cardputer.Keyboard.keysState();
      if (keys.del) {
        if (!SubGhz::handleBack()) {
          SubGhz::close();
          ModuleRuntime::returnToOs();
        }
      } else if (keys.enter) {
        SubGhz::handleEnter();
      } else {
        const bool input = SubGhz::wantsTextInput();
        for (char key : keys.word) {
          Direction direction;
          if (!input && ModuleKeys::direction(key, direction)) SubGhz::handleDirection(direction);
          else {
            if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
            SubGhz::handleKey(key);
          }
        }
      }
    }
    if (ModuleRuntime::ready()) SubGhz::update();
  }
  delay(10);
}
