#pragma once

#include <M5Cardputer.h>
#include "Navigation.h"

namespace CardputerOS {
namespace Sabemos {
void openSabemos();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void openWifiSettings();
#endif
void updateSabemos();
void handleSabemosBack();
void processSabemosKeys(const Keyboard_Class::KeysState& keys);
void handleDirection(Direction direction);
}
}
