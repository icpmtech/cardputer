#pragma once
#include <M5Cardputer.h>

// App Voz (rodada A: so interface). Lista de contactos e ecra de chamada.
// A rodada B liga o transporte LoRa (RadioLib) e o codec2; aqui so ha ecra.
namespace CardputerOS {
namespace Voice {
void open();
void processKeys(const Keyboard_Class::KeysState& keys);
// Backspace: no ecra de chamada volta aos contactos; nos contactos devolve false (menu).
bool handleBack();
}
}
