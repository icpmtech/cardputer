#include "Navigation.h"
#include "Launcher.h"
#include "Ui.h"
#include "Storage.h"
#include "Sensors.h"
#include "KeyboardTest.h"
#include "Sabemos.h"
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshUi.h"
#include "MeshtasticApp.h"
#endif
#include "Settings.h"
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
#include "FirmwareInstall.h"
#endif
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
#include "WifiCsi.h"
#endif
#ifdef CARDPUTER_GPS_EXPERIMENTAL
#include "Gps.h"
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
#include "Market.h"
#endif
#include "BoardPins.h"
#include "SdBus.h"
#include <M5Cardputer.h>
#include <SPI.h>

namespace CardputerOS {
namespace {
Screen screen = Screen::Menu;
}

Screen currentScreen() { return screen; }
void setScreen(Screen next) { screen = next; }
void showMenu() {
  screen = Screen::Menu;
  Launcher::drawMenu();
}

void drawAbout() {
  Ui::frame("SOBRE", "BACKSPACE: menu");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 27);
  display.print("Cardputer OS - v0.3");
  display.setCursor(3, 43);
  display.print("Apps: livros, sensores, teclado.");
  display.setCursor(3, 59);
#ifdef CARDPUTER_OS_NO_MESH
  display.print("Wi-Fi: Sabemos. Sem Meshtastic.");
#else
  display.print("Wi-Fi: Sabemos; LoRa: Meshtastic.");
#endif
}

void handleEnter() {
  if (screen == Screen::Menu) {
    screen = Launcher::selectedScreen();
    if (screen == Screen::Library) {
      Storage::openLibrary();
    } else if (screen == Screen::Sensors) {
      Ui::frame("SENSORES", "BACKSPACE: menu");
      Sensors::updateSensors(true);
    } else if (screen == Screen::KeyboardTest) {
      KeyboardTest::clearKeyboardText();
      KeyboardTest::drawKeyboardTest();
    } else if (screen == Screen::Sabemos) {
      Sabemos::openSabemos();
#ifndef CARDPUTER_OS_NO_MESH
    } else if (screen == Screen::Meshtastic) {
      MeshUi::open();
#endif
    } else if (screen == Screen::Explorer) {
      Storage::openExplorer();
    } else if (screen == Screen::Settings) {
      Settings::drawSettings();
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
    } else if (screen == Screen::WifiCsi) {
      WifiCsi::open();
#endif
#ifdef CARDPUTER_GPS_EXPERIMENTAL
    } else if (screen == Screen::Gps) {
      Gps::open();
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
    } else if (screen == Screen::Market) {
      Market::open();
#endif
    } else {
      drawAbout();
    }
  } else if (screen == Screen::Library || screen == Screen::Explorer) {
    Storage::handleEnter();
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  } else if (screen == Screen::FirmwareInstall) {
    FirmwareInstall::handleEnter();
#endif
  }
}

void handleKey(char key) {
  if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
  if (screen == Screen::Menu) {
    if (Launcher::handleKey(key)) handleEnter();
  } else if (screen == Screen::Library || screen == Screen::Explorer ||
             screen == Screen::Reader) {
    Storage::handleKey(key);
  } else if (screen == Screen::Settings) {
    Settings::handleKey(key);
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  } else if (screen == Screen::WifiCsi) {
    WifiCsi::handleKey(key);
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  } else if (screen == Screen::FirmwareInstall) {
    FirmwareInstall::handleKey(key);
#endif
#ifndef CARDPUTER_OS_NO_MESH
  } else if (screen == Screen::Meshtastic) {
    MeshUi::handleMeshtasticKey(key);
#endif
  }
}

void handleBack() {
  if (screen == Screen::Sabemos) {
    Sabemos::handleSabemosBack();
#ifndef CARDPUTER_OS_NO_MESH
  } else if (screen == Screen::Meshtastic) {
    MeshUi::close();
    showMenu();
#endif
  } else if (screen == Screen::Library || screen == Screen::Reader ||
             screen == Screen::Explorer) {
    if (!Storage::handleBack()) showMenu();
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  } else if (screen == Screen::WifiCsi) {
    WifiCsi::close();
    showMenu();
#endif
#ifdef CARDPUTER_GPS_EXPERIMENTAL
  } else if (screen == Screen::Gps) {
    Gps::close();
    showMenu();
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  } else if (screen == Screen::FirmwareInstall) {
    if (!FirmwareInstall::handleBack()) showMenu();
#endif
  } else if (screen != Screen::Menu) {
    showMenu();
  }
}

void handleDirection(Direction direction) {
  if (screen == Screen::Menu) {
    Launcher::handleDirection(direction);
  } else if (screen == Screen::Library || screen == Screen::Explorer) {
    if (direction == Direction::Up) Storage::handleKey('w');
    if (direction == Direction::Down) Storage::handleKey('s');
  } else if (screen == Screen::Reader) {
    if (direction == Direction::Left) Storage::handleKey('a');
    if (direction == Direction::Right) Storage::handleKey('d');
  } else if (screen == Screen::Settings) {
    if (direction == Direction::Left) Settings::handleKey('a');
    if (direction == Direction::Right) Settings::handleKey('d');
  } else if (screen == Screen::Sabemos) {
    Sabemos::handleDirection(direction);
#ifndef CARDPUTER_OS_NO_MESH
  } else if (screen == Screen::Meshtastic) {
    MeshUi::handleDirection(direction);
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  } else if (screen == Screen::Market) {
    Market::handleDirection(direction);
#endif
  }
}

bool arrowKey(char key, Direction& direction, uint8_t& bit) {
  switch (key) {
    case ';': case ':': direction = Direction::Up; bit = 1; return true;
    case '.': case '>': direction = Direction::Down; bit = 2; return true;
    case ',': case '<': direction = Direction::Left; bit = 4; return true;
    case '/': case '?': direction = Direction::Right; bit = 8; return true;
    default: return false;
  }
}

void processKeys(const Keyboard_Class::KeysState& keys, bool pressed) {
  static uint8_t heldArrows = 0;
  if (screen == Screen::KeyboardTest) {
    heldArrows = 0;
    KeyboardTest::processKeyboardTestKeys(keys);
    return;
  }
  Keyboard_Class::KeysState filtered = keys;
  filtered.word.clear();
  uint8_t present = 0;
  for (char key : keys.word) {
    Direction direction = Direction::Up;
    uint8_t bit = 0;
    if (arrowKey(key, direction, bit)) {
      present |= bit;
      if (keys.fn || (heldArrows & bit)) {
        if (keys.fn && !(heldArrows & bit) && !keys.del && !keys.enter) {
          handleDirection(direction);
        }
        heldArrows |= bit;
        continue;
      }
    }
    filtered.word.push_back(key);
  }
  heldArrows &= present;

  if (screen == Screen::Sabemos) {
    Sabemos::processSabemosKeys(filtered);
#ifndef CARDPUTER_OS_NO_MESH
  } else if (screen == Screen::Meshtastic) {
    if (pressed) MeshUi::processMeshtasticKeys(filtered);
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  } else if (screen == Screen::Market) {
    Market::processMarketKeys(filtered);
#endif
  } else if (pressed && filtered.del) {
    handleBack();
  } else if (pressed && filtered.enter) {
    handleEnter();
  } else if (pressed) {
    for (char key : filtered.word) handleKey(key);
  }
}
}

void setup() {
  auto config = M5.config();
  config.internal_imu = true;
  config.external_imu = false;
  M5Cardputer.begin(config, true);
  M5Cardputer.Display.setRotation(0);
  M5Cardputer.Display.setBrightness(255);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setTextFont(1);
  CardputerOS::SdBus::begin();
#ifndef CARDPUTER_OS_NO_MESH
  MeshtasticApp::begin();
#endif
  CardputerOS::Launcher::drawMenu();
}

void loop() {
  using namespace CardputerOS;
  M5Cardputer.update();
#ifndef CARDPUTER_OS_NO_MESH
  MeshtasticApp::update();
#endif
  if (M5Cardputer.Keyboard.isChange()) {
    const bool pressed = M5Cardputer.Keyboard.isPressed();
    Keyboard_Class::KeysState keys = M5Cardputer.Keyboard.keysState();
    processKeys(keys, pressed);
  }
  Sensors::updateSensors();
  Sabemos::updateSabemos();
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  if (currentScreen() == Screen::WifiCsi) WifiCsi::update();
#endif
#ifdef CARDPUTER_GPS_EXPERIMENTAL
  if (currentScreen() == Screen::Gps) Gps::update();
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  if (currentScreen() == Screen::Market) Market::update();
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  FirmwareInstall::update();
#endif
#ifndef CARDPUTER_OS_NO_MESH
  MeshUi::update();
#endif
  delay(10);
}
