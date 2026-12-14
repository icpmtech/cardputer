#pragma once

#include <Arduino.h>
#include "Navigation.h"

namespace CardputerOS {
namespace FirmwareInstall {
// Abre um .bin do microSD (so a app ou imagem completa) para instalar na
// particao ota_1. BACKSPACE volta ao ecra `origin`.
void open(const String& path);
void open(const String& path, Screen origin);
void openInstalled();
void openInstalled(Screen origin);
// "nome versao" da app em ota_1; false se nao houver.
bool installedName(char* out, size_t capacity);
void handleKey(char key);
void handleEnter();
bool handleBack();
void update();
}
}
