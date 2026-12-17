#pragma once

#include "Navigation.h"

namespace CardputerOS {
namespace BleScanner {
void open(bool alreadyConfirmed = false);
void update();
void handleEnter();
void handleKey(char key);
void handleDirection(Direction direction);
bool close();
bool radioActive();
}
}
