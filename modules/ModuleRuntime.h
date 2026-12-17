#pragma once

namespace CardputerOS {
namespace ModuleRuntime {
bool begin(bool useImu);
bool ready();
void returnToOs();
}
}
