#pragma once
#include <M5Cardputer.h>

#include "Navigation.h"

// App Voz: contactos e chamada. Transporte Wi-Fi: audio PCM 8 kHz pelo PC
// (tools/emulador/voz.js). LoRa + codec2 ainda por fazer.
namespace CardputerOS {
namespace Voice {
void open();
// Ao sair da app: liberta microfone e repoe o altifalante (sons das teclas).
void close();
void processKeys(const Keyboard_Class::KeysState& keys);
// Setas (; . ) escolhem qualquer contacto na lista (View::Contacts).
void handleDirection(Direction direction);
// Chamada em curso (transporte Wi-Fi): envia o microfone e toca o audio recebido.
void update();
// Backspace: no ecra de chamada volta aos contactos; nos contactos devolve false (menu).
bool handleBack();
}
}
