#pragma once

#include <M5Cardputer.h>

namespace CardputerOS {
namespace Sabemos {
void openSabemos();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void openWifiSettings();
#endif
void updateSabemos();
void handleSabemosBack();
void processSabemosKeys(const Keyboard_Class::KeysState& keys);
}
}
