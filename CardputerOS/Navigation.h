#pragma once

namespace CardputerOS {
enum class Screen {
  Menu, Library, Reader, Sensors, About, KeyboardTest, Sabemos, Meshtastic,
  Explorer, Settings, FirmwareInstall, WifiCsi
};

Screen currentScreen();
void setScreen(Screen screen);
void showMenu();
}
