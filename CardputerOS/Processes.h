#pragma once
#include <M5Cardputer.h>

// App Processos: mostra a memoria por processo do micro-kernel e permite
// libertar o Wi-Fi (W) e atualizar (R). Backspace volta ao menu.
namespace CardputerOS {
namespace Processes {
void open();
void processKeys(const Keyboard_Class::KeysState& keys);
}
}
