#pragma once
#include <M5Cardputer.h>

// App Processos: memoria e CPU por processo; ; . escolhem, K para o processo
// selecionado (liberta a RAM dele), W liberta o Wi-Fi, R atualiza. Backspace volta ao menu.
namespace CardputerOS {
namespace Processes {
void open();
// Atualiza a CPU e o ecra a cada segundo (chamado pelo ciclo principal).
void update();
void processKeys(const Keyboard_Class::KeysState& keys);
}
}
