#include "ModuleRuntime.h"
#include "Navigation.h"
#include "SensorApps.h"
#include "Sound.h"
#include <M5Cardputer.h>

#ifndef CARDPUTER_MODULE_SCREEN
#error "CARDPUTER_MODULE_SCREEN must identify the sensor app"
#endif

namespace CardputerOS {
Screen currentScreen() { return Screen::CARDPUTER_MODULE_SCREEN; }
}

void setup() {
  if (!CardputerOS::ModuleRuntime::begin(
          CardputerOS::currentScreen() == CardputerOS::Screen::Level)) return;
  CardputerOS::Sound::begin();
  CardputerOS::SensorApps::open(CardputerOS::currentScreen());
}

void loop() {
  M5Cardputer.update();
  if (CardputerOS::ModuleRuntime::ready() && M5Cardputer.Keyboard.isChange() &&
      M5Cardputer.Keyboard.isPressed()) {
    const auto keys = M5Cardputer.Keyboard.keysState();
    if (keys.del) {
      CardputerOS::SensorApps::close();
      CardputerOS::ModuleRuntime::returnToOs();
    } else {
      for (char key : keys.word) {
        if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
        CardputerOS::SensorApps::handleKey(key);
      }
    }
  }
  if (CardputerOS::ModuleRuntime::ready()) {
    if (CardputerOS::currentScreen() == CardputerOS::Screen::Battery)
      CardputerOS::SensorApps::background();
    CardputerOS::SensorApps::update();
  }
  delay(10);
}
