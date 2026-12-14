#include "Launcher.h"
#include "Ui.h"
#include <M5Cardputer.h>

namespace CardputerOS {
namespace Launcher {
using namespace Ui;
namespace {
struct AppEntry {
  const char* name;
  Screen screen;
  char shortcut;
};
constexpr AppEntry APPS[] = {
  {"Biblioteca", Screen::Library, '1'},
  {"Sensores", Screen::Sensors, '2'},
  {"Sobre", Screen::About, '3'},
  {"Teclado", Screen::KeyboardTest, '4'},
  {"Sabemos", Screen::Sabemos, '5'},
#ifndef CARDPUTER_OS_NO_MESH
  {"Meshtastic", Screen::Meshtastic, '6'},
  {"microSD", Screen::Explorer, '7'},
  {"Definicoes", Screen::Settings, '8'},
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  {"Mercado", Screen::Market, 'm'},
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  {"Sub-GHz", Screen::SubGhz, 'r'},
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  {"Apps", Screen::Apps, 'a'},
#endif
#else
  {"microSD", Screen::Explorer, '6'},
  {"Definicoes", Screen::Settings, '7'},
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  {"Wi-Fi CSI", Screen::WifiCsi, '8'},
#endif
#ifdef CARDPUTER_GPS_EXPERIMENTAL
  {"GPS", Screen::Gps, '9'},
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  {"Mercado", Screen::Market, 'm'},
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  {"Sub-GHz", Screen::SubGhz, 'r'},
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  {"Apps", Screen::Apps, 'a'},
#endif
#endif
};
constexpr int APP_COUNT = sizeof(APPS) / sizeof(APPS[0]);

int menuItem = 0;
}
void drawAppIcon(int appIndex, int x, int y, uint16_t color, uint16_t background) {
  auto& display = M5Cardputer.Display;
  if (appIndex == 0) {
    display.fillRoundRect(x + 1, y + 2, 7, 11, 2, color);
    display.fillRoundRect(x + 8, y + 2, 7, 11, 2, color);
    display.fillRect(x + 7, y + 3, 2, 9, background);
    display.fillRect(x + 3, y + 5, 3, 1, background);
    display.fillRect(x + 10, y + 5, 3, 1, background);
  } else if (appIndex == 1) {
    display.drawCircle(x + 8, y + 8, 7, color);
    display.drawLine(x + 2, y + 8, x + 5, y + 8, color);
    display.drawLine(x + 5, y + 8, x + 7, y + 4, color);
    display.drawLine(x + 7, y + 4, x + 9, y + 11, color);
    display.drawLine(x + 9, y + 11, x + 11, y + 8, color);
    display.drawLine(x + 11, y + 8, x + 14, y + 8, color);
  } else if (appIndex == 2) {
    display.drawCircle(x + 8, y + 8, 7, color);
    display.fillRect(x + 7, y + 4, 2, 2, color);
    display.fillRect(x + 7, y + 7, 2, 5, color);
  } else if (appIndex == 3) {
    for (int row = 0; row < 3; ++row) {
      for (int column = 0; column < 4; ++column) {
        display.fillRoundRect(x + column * 4, y + 2 + row * 4, 3, 3, 1,
                              color);
      }
    }
  } else if (appIndex == 4) {
    display.fillRoundRect(x + 2, y + 1, 12, 13, 2, color);
    display.fillRect(x + 4, y + 4, 8, 1, background);
    display.fillRect(x + 4, y + 7, 5, 1, background);
    display.fillRect(x + 4, y + 10, 7, 1, background);
  } else if (APPS[appIndex].screen == Screen::Meshtastic) {
    display.fillRoundRect(x + 7, y + 2, 3, 3, 1, color);
    display.fillRoundRect(x + 7, y + 7, 3, 7, 1, color);
    display.fillRect(x + 3, y + 4, 2, 2, color);
    display.fillRect(x + 12, y + 4, 2, 2, color);
  } else if (APPS[appIndex].screen == Screen::Explorer) {
    display.fillRoundRect(x + 2, y + 2, 12, 12, 2, color);
    display.fillRect(x + 2, y + 2, 4, 3, background);
    for (int pin = 0; pin < 3; ++pin) {
      display.fillRect(x + 7 + pin * 2, y + 3, 1, 3, background);
    }
  } else if (APPS[appIndex].screen == Screen::WifiCsi) {
    display.drawCircle(x + 8, y + 8, 7, color);
    display.drawCircle(x + 8, y + 8, 4, color);
    display.drawLine(x + 8, y + 8, x + 12, y + 3, color);
  } else if (APPS[appIndex].screen == Screen::Gps) {
    display.drawCircle(x + 8, y + 7, 6, color);
    display.fillRect(x + 7, y + 1, 2, 13, color);
    display.fillRect(x + 2, y + 6, 12, 2, color);
  } else if (APPS[appIndex].screen == Screen::SubGhz) {
    // Antena com ondas.
    display.fillRect(x + 7, y + 6, 2, 9, color);
    display.drawCircle(x + 8, y + 5, 2, color);
    display.drawLine(x + 3, y + 1, x + 3, y + 9, color);
    display.drawLine(x + 13, y + 1, x + 13, y + 9, color);
  } else if (APPS[appIndex].screen == Screen::Apps) {
    // Caixa com seta para baixo (instalar).
    display.drawRect(x + 1, y + 8, 14, 7, color);
    display.fillRect(x + 7, y + 1, 2, 8, color);
    display.drawLine(x + 4, y + 6, x + 8, y + 10, color);
    display.drawLine(x + 11, y + 6, x + 7, y + 10, color);
  } else if (APPS[appIndex].screen == Screen::Market) {
    display.fillRect(x + 2, y + 9, 3, 5, color);
    display.fillRect(x + 7, y + 5, 3, 9, color);
    display.fillRect(x + 12, y + 1, 3, 13, color);
  } else {
    display.fillRect(x + 2, y + 3, 12, 2, color);
    display.fillRect(x + 2, y + 8, 12, 2, color);
    display.fillRect(x + 5, y + 1, 2, 6, color);
    display.fillRect(x + 10, y + 6, 2, 6, color);
  }
}

void drawMenu() {
  frame("CARDPUTER OS", "setas mover  ENTER abrir");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(8, 23);
  display.printf("Aplicacoes  %d/2  |  Q/E pagina", menuItem / 6 + 1);
  const int first = (menuItem / 6) * 6;
  for (int i = first; i < APP_COUNT && i < first + 6; ++i) {
    const int position = i - first;
    const int x = 4 + (position % 3) * 78;
    const int y = 33 + (position / 3) * 36;
    const uint16_t background = menuItem == i ? UI_ACCENT : UI_TILE;
    display.fillRoundRect(x, y, 76, 32, 7, background);
    // Marcador do cartao selecionado: traco claro (antes era da cor do fundo
    // e parecia um defeito de desenho no espelho do aparelho).
    if (menuItem == i) display.fillRoundRect(x + 3, y + 5, 3, 12, 1, UI_TEXT);
    drawAppIcon(i, x + 30, y + 2,
                menuItem == i ? UI_BACKGROUND : UI_ACCENT, background);
    display.setTextColor(menuItem == i ? UI_BACKGROUND : UI_TEXT, background);
    display.setCursor(x + 2, y + 21);
    display.print(APPS[i].shortcut);
    display.print(' ');
    display.print(APPS[i].name);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(8, 104);
#if defined(CARDPUTER_MARKET_EXPERIMENTAL) && defined(CARDPUTER_SUBGHZ_EXPERIMENTAL) && \
    !defined(CARDPUTER_OS_NO_MESH)
  display.print("1-8, M, R: acesso rapido");
#elif defined(CARDPUTER_MARKET_EXPERIMENTAL) && !defined(CARDPUTER_OS_NO_MESH)
  display.print("1-8, M: acesso rapido");
#elif defined(CARDPUTER_MARKET_EXPERIMENTAL) && defined(CARDPUTER_SUBGHZ_EXPERIMENTAL)
  display.print("1-9, M, R: acesso rapido");
#elif defined(CARDPUTER_MARKET_EXPERIMENTAL)
  display.print("1-9, M: acesso rapido");
#elif defined(CARDPUTER_GPS_EXPERIMENTAL)
  display.print("1-9: acesso rapido");
#elif defined(CARDPUTER_WIFI_CSI_EXPERIMENTAL) || !defined(CARDPUTER_OS_NO_MESH)
  display.print("1-8: acesso rapido");
#else
  display.print("1-7: acesso rapido");
#endif
}

Screen selectedScreen() { return APPS[menuItem].screen; }

void handleDirection(Direction direction) {
  const int first = (menuItem / 6) * 6;
  const int position = menuItem - first;
  const int column = position % 3;
  int next = menuItem;
  if (direction == Direction::Left && column > 0) --next;
  if (direction == Direction::Right && column < 2 && menuItem + 1 < APP_COUNT) ++next;
  if (direction == Direction::Up) {
    if (position >= 3) next -= 3;
    else if (first >= 6) next = first - 3 + column;
  }
  if (direction == Direction::Down) {
    if (position < 3 && menuItem + 3 < first + 6 && menuItem + 3 < APP_COUNT) {
      next += 3;
    } else if (first + 6 < APP_COUNT) {
      const int last = APP_COUNT - 1;
      next = first + 6 + column;
      if (next > last) next = last;
    }
  }
  if (next != menuItem) {
    menuItem = next;
    drawMenu();
  }
}

bool handleKey(char key) {
  for (int i = 0; i < APP_COUNT; ++i) {
    if (key == APPS[i].shortcut) {
      menuItem = i;
      return true;
    }
  }
  if (key == 'q' || key == 'e') {
    menuItem = menuItem < 6 ? 6 : 0;
  } else {
    return false;
  }
  drawMenu();
  return false;
}
}
}
