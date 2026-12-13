#include "Settings.h"
#include "Ui.h"
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
#include "Sabemos.h"
#include "Navigation.h"
#endif
#include <M5Cardputer.h>

namespace CardputerOS {
namespace Settings {
using namespace Ui;
namespace {
int brightnessPercent = 100;
}
void drawSettings() {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  frame("DEFINICOES", "setas brilho W Wi-Fi BACK menu");
#else
  frame("DEFINICOES", "setas brilho BACKSPACE menu");
#endif
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 30);
  display.printf("Brilho: %d%%", brightnessPercent);
  display.setCursor(3, 50);
  display.print("Ajuste temporario; reinicia a 100%.");
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  display.setCursor(3, 70);
  display.print("W: configurar rede Wi-Fi");
#endif
}

void handleDirection(Direction direction) {
  if (direction == Direction::Left && brightnessPercent > 25) brightnessPercent -= 25;
  else if (direction == Direction::Right && brightnessPercent < 100) brightnessPercent += 25;
  else return;
  M5Cardputer.Display.setBrightness(brightnessPercent * 255 / 100);
  drawSettings();
}

void handleKey(char key) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (key == 'w') {
    setScreen(Screen::Sabemos);
    Sabemos::openWifiSettings();
    return;
  }
#else
  (void)key;
#endif
}

}
}
