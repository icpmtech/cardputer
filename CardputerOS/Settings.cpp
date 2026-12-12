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
  frame("DEFINICOES", "FN+setas brilho W Wi-Fi BACK menu");
#else
  frame("DEFINICOES", "FN+setas brilho BACKSPACE menu");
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

void handleKey(char key) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (key == 'w') {
    setScreen(Screen::Sabemos);
    Sabemos::openWifiSettings();
    return;
  }
#endif
  if (key == 'a' && brightnessPercent > 25) brightnessPercent -= 25;
  else if (key == 'd' && brightnessPercent < 100) brightnessPercent += 25;
  else return;
  M5Cardputer.Display.setBrightness(brightnessPercent * 255 / 100);
  drawSettings();
}

}
}
