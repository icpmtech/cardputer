#pragma once
#include <cstdint>
#include <M5Cardputer.h>

namespace CardputerOS {
namespace Gps {
bool freshPosition(bool valid, uint32_t age);
void open();
void close();
void update();
// M: alterna entre a posicao e o mapa de Portugal (/mapa-portugal.bin); +/-: zoom no mapa.
void processKeys(const Keyboard_Class::KeysState& keys);
}
}
