#pragma once

#include <M5Cardputer.h>

namespace CardputerOS {
namespace Sabemos {
void openSabemos();
void updateSabemos();
void handleSabemosBack();
void processSabemosKeys(const Keyboard_Class::KeysState& keys);
}
}
