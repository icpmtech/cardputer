#pragma once

#include "Navigation.h"

namespace CardputerOS {
namespace Settings {
void drawSettings();
void handleKey(char key);
void handleEnter();
void handleDirection(Direction direction);
bool handleBack();
void showMeshPreferenceError();
void openMeshSetting();
}
}
