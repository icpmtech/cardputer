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
    if (currentScreen() == Screen::KeyboardTest) {
      KeyboardTest::processKeyboardTestKeys(keys);
    } else if (currentScreen() == Screen::Sabemos) {
      Sabemos::processSabemosKeys(keys);
#ifndef CARDPUTER_OS_NO_MESH
    } else if (currentScreen() == Screen::Meshtastic) {
      if (pressed) MeshUi::processMeshtasticKeys(keys);
#endif
    } else if (pressed && keys.del) {
      handleBack();
    } else if (pressed && keys.enter) {
      handleEnter();
    } else if (pressed) {
      for (char key : keys.word) handleKey(key);
    }
  }
  Sensors::updateSensors();
  Sabemos::updateSabemos();
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  if (currentScreen() == Screen::WifiCsi) WifiCsi::update();
#endif
#ifdef CARDPUTER_GPS_EXPERIMENTAL
  if (currentScreen() == Screen::Gps) Gps::update();
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  FirmwareInstall::update();
#endif
#ifndef CARDPUTER_OS_NO_MESH
  MeshUi::update();
#endif
  delay(10);
}
