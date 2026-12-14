#include "Settings.h"
#include "Ui.h"
#include "Sound.h"
#include "WifiVault.h"
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
#include "Sabemos.h"
#include "Navigation.h"
#endif
#include <M5Cardputer.h>
#include <cstdio>

namespace CardputerOS {
namespace Settings {
using namespace Ui;
namespace {
int brightnessPercent = 100;
// Opcoes da lista: cima/baixo escolhe, esquerda/direita (ou ENTER) altera.
enum Item { Brightness = 0, NavigationSound, QuoteSound, ITEM_COUNT };
int selectedItem = Brightness;
[[maybe_unused]] char settingsMessage[40] = {};

void drawItem(int item, int y, const char* label, const char* value) {
  const bool selected = item == selectedItem;
  auto& display = M5Cardputer.Display;
  display.setTextColor(selected ? UI_ACCENT : UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, y);
  display.printf("%s %s", selected ? ">" : " ", label);
  display.setCursor(160, y);
  display.printf("< %s >", value);
}

void changeSelected(bool increase) {
  if (selectedItem == Brightness) {
    if (increase && brightnessPercent < 100) brightnessPercent += 25;
    else if (!increase && brightnessPercent > 25) brightnessPercent -= 25;
    else return;
    M5Cardputer.Display.setBrightness(brightnessPercent * 255 / 100);
  } else if (selectedItem == NavigationSound) {
    Sound::setNavigationEnabled(!Sound::navigationEnabled());
  } else if (selectedItem == QuoteSound) {
    Sound::setQuotesEnabled(!Sound::quotesEnabled());
  }
}
}

void drawSettings() {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  frame("DEFINICOES", "setas mudar W Wi-Fi BACK menu");
#else
  frame("DEFINICOES", "setas mudar  BACKSPACE menu");
#endif
  auto& display = M5Cardputer.Display;
  char brightness[8];
  std::snprintf(brightness, sizeof(brightness), "%d%%", brightnessPercent);
  drawItem(Brightness, 26, "Brilho", brightness);
  drawItem(NavigationSound, 40, "Som ao navegar", Sound::navigationEnabled() ? "SIM" : "NAO");
  drawItem(QuoteSound, 54, "Som cotacoes/alertas", Sound::quotesEnabled() ? "SIM" : "NAO");
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 72);
  display.print("Brilho reinicia a 100%; o som fica");
  display.setCursor(3, 82);
  display.print("guardado no aparelho.");
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 96);
  display.print("W: configurar rede Wi-Fi");
  display.setCursor(3, 106);
  if (settingsMessage[0]) {
    display.setTextColor(UI_ACCENT, UI_BACKGROUND);
    display.print(settingsMessage);
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
  } else {
    display.print("E: esquecer redes guardadas");
  }
#endif
}

void handleDirection(Direction direction) {
  if (direction == Direction::Up) {
    if (selectedItem == 0) return;
    --selectedItem;
  } else if (direction == Direction::Down) {
    if (selectedItem + 1 >= ITEM_COUNT) return;
    ++selectedItem;
  } else {
    changeSelected(direction == Direction::Right);
  }
  drawSettings();
}

void handleEnter() {
  if (selectedItem == Brightness) return;
  changeSelected(true);
  drawSettings();
}

void handleKey(char key) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (key == 'e') {
    // Apaga o ficheiro cifrado e a chave da NVS: as palavras-passe guardadas
    // deixam de existir no aparelho e no cartao.
    const WifiVault::Result result = WifiVault::forgetAll();
    std::snprintf(settingsMessage, sizeof(settingsMessage), "%s",
                  result == WifiVault::Result::Ok ? "Redes guardadas apagadas."
                  : result == WifiVault::Result::NoCard ? "Chave apagada (sem microSD)."
                                                        : "Falha ao apagar no microSD.");
    drawSettings();
    return;
  }
  if (key == 'w') {
    settingsMessage[0] = '\0';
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
