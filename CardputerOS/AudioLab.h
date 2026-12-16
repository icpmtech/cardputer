#pragma once

#include <cstddef>
#include <cstdint>

namespace CardputerOS {
namespace AudioLab {

enum class State : uint8_t { Idle, Recording, Ready, Playing, Error };

bool record();
bool play();
void update();
void stop();
State state();
unsigned progress();
const char* message();
const char* filename();

}
}
