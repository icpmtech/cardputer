#pragma once

#include <cstdint>

namespace CardputerOS {
namespace AudioLabWifi {

enum class State : uint8_t { Idle, Sending, Success, Error };

bool start(const char* path, const char* address, const char* token, uint16_t port = 4182);
void update();
void stop();
State state();
const char* message();
unsigned progress();

}
}
