#pragma once

namespace CardputerOS {
namespace Storage {
void openLibrary();
void openExplorer();
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
void returnToExplorer();
#endif
void handleKey(char key);
void handleEnter();
bool handleBack();
}
}
