#pragma once

#include <M5Cardputer.h>
#include "Navigation.h"

namespace CardputerOS {
namespace MeshUi {
void open();
void openAudio();
void handleMeshtasticKey(char key);
void handleDirection(Direction direction);
void processMeshtasticKeys(const Keyboard_Class::KeysState& keys);
void update();
void close();
// Ao escrever uma mensagem ou nome, ; , . / sao texto e nao setas.
bool wantsTextInput();
}
}
