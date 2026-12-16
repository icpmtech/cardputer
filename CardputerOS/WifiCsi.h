#pragma once

#include <M5Cardputer.h>

namespace CardputerOS {
namespace WifiCsi {
void open();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void openWifiSetup();
#endif
void close();
void handleKey(char key);
void update();
// Aprender lugares: a escrever o nome (o teclado e texto) e enquanto
// grava (Backspace cancela), as teclas vao para a app.
bool wantsTextInput();
bool capturesKeys();
void processKeys(const Keyboard_Class::KeysState& keys);
}
}
