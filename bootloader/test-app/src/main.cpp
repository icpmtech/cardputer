#include <M5Cardputer.h>

void setup() {
  auto config = M5.config();
  M5Cardputer.begin(config, true);
  M5Cardputer.Display.setRotation(0);
  M5Cardputer.Display.fillScreen(TFT_BLACK);
  M5Cardputer.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5Cardputer.Display.setCursor(5, 15);
  M5Cardputer.Display.print("APP DE TESTE");
  M5Cardputer.Display.setCursor(5, 35);
  M5Cardputer.Display.print("Prima RST para voltar ao Lite.");
}

void loop() {
  M5Cardputer.update();
  delay(10);
}
