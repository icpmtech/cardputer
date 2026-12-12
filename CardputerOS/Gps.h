#pragma once
#include <cstdint>

namespace CardputerOS {
namespace Gps {
bool freshPosition(bool valid, uint32_t age);
void open();
void close();
void update();
}
}
