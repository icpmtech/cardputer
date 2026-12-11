#pragma once

#include <M5Cardputer.h>

namespace CardputerOS {
namespace KeyboardTest {
void clearKeyboardText();
void drawKeyboardTest();
void processKeyboardTestKeys(const Keyboard_Class::KeysState& keys);
}
}
