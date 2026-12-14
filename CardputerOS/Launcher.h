#pragma once

#include "Navigation.h"

namespace CardputerOS {
namespace Launcher {
void drawMenu();
bool handleKey(char key);
void handleDirection(Direction direction);
Screen selectedScreen();
// Tecla a enviar a app depois de a abrir (0 = nenhuma).
char selectedLaunchKey();
}
}
