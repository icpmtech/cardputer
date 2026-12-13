#pragma once

#include "Navigation.h"

namespace CardputerOS {
namespace Storage {
void openLibrary();
void openExplorer();
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
void returnToExplorer();
#endif
void handleKey(char key);
void handleDirection(Direction direction);
void handleEnter();
bool handleBack();
}
}
