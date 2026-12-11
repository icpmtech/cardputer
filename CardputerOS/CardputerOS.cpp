#include "Navigation.h"
#include "Launcher.h"
#include "Ui.h"
#include "Storage.h"
#include "Sensors.h"
#include "KeyboardTest.h"
#include "Sabemos.h"
#include "MeshUi.h"
#include "Settings.h"
#include "BoardPins.h"
#include "MeshtasticApp.h"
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
  display.print("Wi-Fi: Sabemos; LoRa: Meshtastic.");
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
    } else if (screen == Screen::Meshtastic) {
      MeshUi::open();
    } else if (screen == Screen::Explorer) {
      Storage::openExplorer();
    } else if (screen == Screen::Settings) {
      Settings::drawSettings();
    } else {
      drawAbout();
    }
  } else if (screen == Screen::Library || screen == Screen::Explorer) {
    Storage::handleEnter();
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
  } else if (screen == Screen::Meshtastic) {
    MeshUi::handleMeshtasticKey(key);
  }
}

void handleBack() {
  if (screen == Screen::Sabemos) {
    Sabemos::handleSabemosBack();
  } else if (screen == Screen::Meshtastic) {
    MeshUi::close();
    showMenu();
  } else if (screen == Screen::Library || screen == Screen::Reader ||
             screen == Screen::Explorer) {
    if (!Storage::handleBack()) showMenu();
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
  SPI.begin(CardputerOS::BoardPins::SD_SCK, CardputerOS::BoardPins::SD_MISO,
            CardputerOS::BoardPins::SD_MOSI, CardputerOS::BoardPins::SD_CS);
  MeshtasticApp::begin();
  CardputerOS::Launcher::drawMenu();
}

void loop() {
  using namespace CardputerOS;
  M5Cardputer.update();
  MeshtasticApp::update();
  if (M5Cardputer.Keyboard.isChange()) {
    const bool pressed = M5Cardputer.Keyboard.isPressed();
    Keyboard_Class::KeysState keys = M5Cardputer.Keyboard.keysState();
    if (currentScreen() == Screen::KeyboardTest) {
      KeyboardTest::processKeyboardTestKeys(keys);
    } else if (currentScreen() == Screen::Sabemos) {
      Sabemos::processSabemosKeys(keys);
    } else if (currentScreen() == Screen::Meshtastic) {
      if (pressed) MeshUi::processMeshtasticKeys(keys);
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
  MeshUi::update();
  delay(10);
}
