#pragma once

#include <Arduino.h>

namespace CardputerOS {
namespace FirmwareInstall {
void open(const String& path);
void openInstalled();
void handleKey(char key);
void handleEnter();
bool handleBack();
void update();
}
}
