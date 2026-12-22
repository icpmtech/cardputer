#include "Launcher.h"
#include "Ui.h"
#include "Language.h"
#include <M5Cardputer.h>

namespace CardputerOS {
namespace Launcher {
using namespace Ui;
namespace {
struct AppEntry {
  const char* name;
  Screen screen;
  char shortcut;
  // Tecla enviada a app depois de abrir (atalhos para uma vista: Ouvir e
  // Raposa abrem a Sub-GHz ja na Sintonia). 0 = nenhuma.
  char launchKey;
  uint16_t color;
};
constexpr AppEntry APPS[] = {
  {"Biblioteca", Screen::Library, '1', 0, 0xFACB},
  {"Sensores", Screen::Sensors, '2', 0, 0x5C5F},
  {"Sobre", Screen::About, '3', 0, 0xB7EB},
  {"Teclado", Screen::KeyboardTest, '4', 0, 0xFADC},
  {"Sabemos", Screen::Sabemos, '5', 0, 0x5FFB},
#ifndef CARDPUTER_OS_NO_MESH
  {"Meshtastic", Screen::Meshtastic, '6', 0, 0xFD8B},
  {"microSD", Screen::Explorer, '7', 0, 0xA3FF},
  {"Definicoes", Screen::Settings, '8', 0, 0x67EB},
  {"Audio Lab", Screen::Meshtastic, 'v', 'v', 0xFAD1},
#else
  {"microSD", Screen::Explorer, '6', 0, 0xA3FF},
  {"Definicoes", Screen::Settings, '7', 0, 0x67EB},
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  {"Mercado", Screen::Market, 'm', 0, 0x5DFF},
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
  {"Tempo", Screen::Tempo, 't', 0, 0xEFEB},
#endif
  {"Localizador", Screen::HamLocator, 'q', 0, 0x07E0},
  {"Calculadora RF", Screen::HamCalc, 'e', 0, 0x07E0},
#ifdef CARDPUTER_GPS_EXPERIMENTAL
#ifdef CARDPUTER_OS_NO_MESH
  {"GPS", Screen::Gps, '9', 0, 0xD2DF},
#else
  {"GPS", Screen::Gps, 'g', 0, 0xD2DF},
#endif
#endif
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
#ifdef CARDPUTER_OS_NO_MESH
  {"Wi-Fi CSI", Screen::WifiCsi, '8', 0, 0x5FF5},
#else
  {"Wi-Fi CSI", Screen::WifiCsi, 'c', 0, 0x5FF5},
#endif
#endif
#ifdef CARDPUTER_BLE_SCANNER
  {"BLE Busca", Screen::BleScanner, 'j', 0, 0xD5FF},
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  {"Sub-GHz", Screen::SubGhz, 'r', 0, 0xFBEB},
  {"Ouvir", Screen::SubGhz, 'o', 'o', 0x7C1F},
  {"Raposa", Screen::SubGhz, 'x', 'c', 0x97EB},
  {"Radioamador", Screen::SubGhz, 'h', 'l', 0xFAD8},
  {"RF", Screen::Rf, 'd', 0, 0x5FBF},
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  {"Apps", Screen::Apps, 'a', 0, 0xFE8B},
#endif
  // Uma app por sensor (a app Sensores fica como vista geral).
  {"Nivel", Screen::Level, 'n', 0, 0xA2DF},
  {"Som", Screen::SoundMeter, 's', 0, 0x5FEE},
  {"Bateria", Screen::Battery, 'b', 0, 0xFACD},
  {"Ultrassom", Screen::Ultrasonic, 'u', 0, 0x5CFF},
  {"Pesquisa", Screen::Search, 'p', 0, 0xCFEB},
  {"Processos", Screen::Processes, 'k', 0, 0x7BDF},
  {"Voz", Screen::Voice, 'z', 0, 0x05BF},
};
constexpr int APP_COUNT = sizeof(APPS) / sizeof(APPS[0]);
constexpr int PAGE_SIZE = 6;
constexpr int PAGE_COUNT = (APP_COUNT + PAGE_SIZE - 1) / PAGE_SIZE;

int menuItem = 0;

const char* appName(const AppEntry& app) {
  if (app.launchKey == 'o') return Language::text("Ouvir", "Listen", "Escuchar", "Ecouter");
  if (app.launchKey == 'c') return Language::text("Raposa", "Fox hunt", "Zorro", "Renard");
  if (app.launchKey == 'l') return Language::text("Radioamador", "Ham radio", "Radioaf.", "Radioam.");
  switch (app.screen) {
    case Screen::Library: return Language::text("Biblioteca", "Library", "Biblioteca", "Livres");
    case Screen::Sensors: return Language::text("Sensores", "Sensors", "Sensores", "Capteurs");
    case Screen::About: return Language::text("Sobre", "About", "Acerca", "A propos");
    case Screen::KeyboardTest: return Language::text("Teclado", "Keyboard", "Teclado", "Clavier");
    case Screen::Settings: return Language::text("Definicoes", "Settings", "Ajustes", "Reglages");
    case Screen::Market: return Language::text("Mercado", "Market", "Mercado", "Marche");
    case Screen::Tempo: return Language::text("Tempo", "Weather", "Tiempo", "Meteo");
    case Screen::Level: return Language::text("Nivel", "Level", "Nivel", "Niveau");
    case Screen::SoundMeter: return Language::text("Som", "Sound", "Sonido", "Son");
    case Screen::Battery: return Language::text("Bateria", "Battery", "Bateria", "Batterie");
    case Screen::Ultrasonic: return Language::text("Ultrassom", "Ultrasound", "Ultrason.", "Ultrasons");
    case Screen::Search: return Language::text("Pesquisa", "Search", "Buscar", "Recherche");
    case Screen::Processes: return Language::text("Processos", "Processes", "Procesos", "Processus");
    case Screen::Voice: return Language::text("Voz", "Voice", "Voz", "Voix");
    case Screen::BleScanner: return Language::text("BLE Busca", "BLE Scan", "BLE Busca", "BLE Rech.");
    default: return app.name;
  }
}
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
  } else if (APPS[appIndex].launchKey == 'v') {
    display.fillRoundRect(x + 5, y + 1, 6, 9, 3, color);
    display.drawLine(x + 3, y + 7, x + 3, y + 10, color);
    display.drawLine(x + 13, y + 7, x + 13, y + 10, color);
    display.drawLine(x + 3, y + 10, x + 8, y + 13, color);
    display.drawLine(x + 13, y + 10, x + 8, y + 13, color);
    display.fillRect(x + 7, y + 12, 2, 3, color);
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
  } else if (APPS[appIndex].screen == Screen::BleScanner) {
    display.drawLine(x + 8, y + 1, x + 8, y + 15, color);
    display.drawLine(x + 8, y + 1, x + 13, y + 5, color);
    display.drawLine(x + 13, y + 5, x + 3, y + 12, color);
    display.drawLine(x + 3, y + 4, x + 13, y + 11, color);
    display.drawLine(x + 13, y + 11, x + 8, y + 15, color);
  } else if (APPS[appIndex].screen == Screen::Gps) {
    display.drawCircle(x + 8, y + 7, 6, color);
    display.fillRect(x + 7, y + 1, 2, 13, color);
    display.fillRect(x + 2, y + 6, 12, 2, color);
  } else if (APPS[appIndex].launchKey == 'o') {
    // Altifalante com ondas (Ouvir FM/AM).
    display.fillRect(x + 1, y + 5, 4, 6, color);
    display.drawLine(x + 5, y + 5, x + 9, y + 1, color);
    display.drawLine(x + 5, y + 10, x + 9, y + 14, color);
    display.drawLine(x + 9, y + 1, x + 9, y + 14, color);
    display.drawLine(x + 12, y + 5, x + 12, y + 10, color);
    display.drawLine(x + 15, y + 3, x + 15, y + 12, color);
  } else if (APPS[appIndex].launchKey == 'c') {
    // Alvo (caca a raposa).
    display.drawCircle(x + 8, y + 8, 7, color);
    display.drawCircle(x + 8, y + 8, 4, color);
    display.fillRect(x + 7, y + 7, 3, 3, color);
  } else if (APPS[appIndex].launchKey == 'l') {
    // Radio portatil (antena, corpo e grelha do altifalante).
    display.fillRect(x + 4, y, 2, 6, color);
    display.fillRoundRect(x + 3, y + 5, 10, 11, 2, color);
    display.fillRect(x + 5, y + 7, 6, 3, background);
    display.fillRect(x + 5, y + 11, 6, 1, background);
    display.fillRect(x + 5, y + 13, 6, 1, background);
  } else if (APPS[appIndex].screen == Screen::Tempo) {
    // Sol atras de uma nuvem.
    display.drawCircle(x + 5, y + 5, 3, color);
    display.drawLine(x + 5, y, x + 5, y + 1, color);
    display.drawLine(x, y + 5, x + 1, y + 5, color);
    display.drawLine(x + 1, y + 1, x + 2, y + 2, color);
    display.drawLine(x + 9, y + 1, x + 8, y + 2, color);
    display.fillRoundRect(x + 4, y + 8, 12, 6, 3, color);
    display.fillRoundRect(x + 7, y + 5, 6, 5, 2, color);
  } else if (APPS[appIndex].screen == Screen::SubGhz || APPS[appIndex].screen == Screen::Rf) {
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
  } else if (APPS[appIndex].screen == Screen::Level) {
    // Nivel de bolha: tubo com bolha ao centro.
    display.drawRect(x + 1, y + 5, 15, 7, color);
    display.fillRoundRect(x + 6, y + 6, 5, 5, 2, color);
    display.drawLine(x + 5, y + 3, x + 5, y + 13, color);
    display.drawLine(x + 11, y + 3, x + 11, y + 13, color);
  } else if (APPS[appIndex].screen == Screen::SoundMeter) {
    // Microfone.
    display.fillRoundRect(x + 5, y + 1, 6, 9, 3, color);
    display.drawLine(x + 3, y + 7, x + 3, y + 9, color);
    display.drawLine(x + 13, y + 7, x + 13, y + 9, color);
    display.drawLine(x + 3, y + 10, x + 7, y + 12, color);
    display.drawLine(x + 13, y + 10, x + 9, y + 12, color);
    display.fillRect(x + 7, y + 12, 2, 3, color);
    display.fillRect(x + 4, y + 14, 8, 1, color);
  } else if (APPS[appIndex].screen == Screen::Battery) {
    display.drawRect(x + 1, y + 4, 13, 8, color);
    display.fillRect(x + 14, y + 6, 2, 4, color);
    display.fillRect(x + 3, y + 6, 6, 4, color);
  } else if (APPS[appIndex].screen == Screen::Ultrasonic) {
    // Dois transdutores (os "olhos" do Ranger) e ondas.
    display.drawCircle(x + 4, y + 8, 3, color);
    display.drawCircle(x + 12, y + 8, 3, color);
    display.drawLine(x + 2, y + 2, x + 14, y + 2, color);
    display.drawLine(x + 4, y + 14, x + 12, y + 14, color);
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
  frame("CARDPUTER OS", Language::text("setas mover  ENTER abrir", "arrows move  ENTER open",
                                     "flechas mover ENTER abrir", "fleches bouger ENTER ouvrir"));
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(8, 23);
  display.printf(Language::text("Aplicacoes %d/%d | Q/E pagina", "Apps %d/%d | Q/E page",
                                "Apps %d/%d | Q/E pagina", "Apps %d/%d | Q/E page"),
                 menuItem / PAGE_SIZE + 1, PAGE_COUNT);
  const int first = (menuItem / 6) * 6;
  for (int i = first; i < APP_COUNT && i < first + 6; ++i) {
    const int position = i - first;
    const int x = 4 + (position % 3) * 78;
    const int y = 33 + (position / 3) * 36;
    const uint16_t background = menuItem == i ? APPS[i].color : UI_TILE;
    display.fillRoundRect(x, y, 76, 32, 7, background);
    // Marcador do cartao selecionado: traco claro (antes era da cor do fundo
    // e parecia um defeito de desenho no espelho do aparelho).
    if (menuItem == i) display.fillRoundRect(x + 3, y + 5, 3, 12, 1, UI_TEXT);
    drawAppIcon(i, x + 30, y + 2,
                menuItem == i ? UI_BACKGROUND : APPS[i].color, background);
    display.setTextColor(menuItem == i ? UI_BACKGROUND : UI_TEXT, background);
    display.setCursor(x + 2, y + 21);
    display.print(APPS[i].shortcut);
    display.print(' ');
    display.print(appName(APPS[i]));
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(8, 104);
  display.print(Language::text("Numero/letra: acesso rapido", "Number/letter: shortcut",
                               "Numero/letra: acceso rapido", "Chiffre/lettre: raccourci"));
}

Screen selectedScreen() { return APPS[menuItem].screen; }

char selectedLaunchKey() { return APPS[menuItem].launchKey; }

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
    int page = menuItem / PAGE_SIZE + (key == 'e' ? 1 : PAGE_COUNT - 1);
    menuItem = (page % PAGE_COUNT) * PAGE_SIZE;
  } else {
    return false;
  }
  drawMenu();
  return false;
}
}
}
