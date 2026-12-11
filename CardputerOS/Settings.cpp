#include "Settings.h"
#include "Ui.h"
#include <M5Cardputer.h>

namespace CardputerOS {
namespace Settings {
using namespace Ui;
namespace {
int brightnessPercent = 100;
}
void drawSettings() {
  frame("DEFINICOES", "A/D brilho  BACKSPACE menu");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 30);
  display.printf("Brilho: %d%%", brightnessPercent);
  display.setCursor(3, 50);
  display.print("Ajuste temporario; reinicia a 100%.");
}

void handleKey(char key) {
  if (key == 'a' && brightnessPercent > 25) brightnessPercent -= 25;
  else if (key == 'd' && brightnessPercent < 100) brightnessPercent += 25;
  else return;
  M5Cardputer.Display.setBrightness(brightnessPercent * 255 / 100);
  drawSettings();
}

}
}
