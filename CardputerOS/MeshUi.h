#pragma once

#include <M5Cardputer.h>

namespace CardputerOS {
namespace MeshUi {
void open();
void handleMeshtasticKey(char key);
void processMeshtasticKeys(const Keyboard_Class::KeysState& keys);
void update();
void close();
}
}
