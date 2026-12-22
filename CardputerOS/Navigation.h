#pragma once

namespace CardputerOS {
enum class Screen {
  Menu, Library, Reader, Sensors, About, KeyboardTest, Sabemos, Meshtastic,
  Explorer, Settings, FirmwareInstall, WifiCsi, Gps, Market, SubGhz, Apps, Tempo,
  Level, SoundMeter, Battery, Ultrasonic, Search, Rf, BleScanner, Processes, Voice,
  HamLocator, HamCalc
};
enum class Direction { Up, Down, Left, Right };

Screen currentScreen();
void setScreen(Screen screen);
void showMenu();
}
