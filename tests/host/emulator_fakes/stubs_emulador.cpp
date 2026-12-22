// Emulador: stubs das apps que o emulador ainda nao simula (Voz, Tempo,
// Processos) e do MicroKernel. As funcoes existem para o link; nao fazem nada
// no ecra do emulador. As apps de radio (Localizador, Calculadora) sao reais.
#include <cstdlib>
#include "CardputerOS/MicroKernel.h"
#include "CardputerOS/Processes.h"
#include "CardputerOS/Tempo.h"
#include "CardputerOS/Voice.h"

namespace CardputerOS {

namespace MicroKernel {
void* alloc(Proc, size_t size) { return std::malloc(size); }
void release(void* pointer) { std::free(pointer); }
void setBudget(Proc, size_t) {}
Usage usage(Proc) { return Usage{0, 0, 0, 0, 0}; }
void setActive(Proc) {}
Proc active() { return Proc::Os; }
void addCpuMicros(Proc, uint32_t) {}
}  // namespace MicroKernel

namespace Processes {
void open() {}
void update() {}
void processKeys(const Keyboard_Class::KeysState&) {}
}  // namespace Processes

namespace Tempo {
void open() {}
void close() {}
void update() {}
void handleKey(char) {}
void handleEnter() {}
void handleDirection(Direction) {}
bool handleBack() { return false; }
}  // namespace Tempo

namespace Voice {
void open() {}
void close() {}
void update() {}
void processKeys(const Keyboard_Class::KeysState&) {}
void handleDirection(Direction) {}
bool handleBack() { return false; }
}  // namespace Voice

}  // namespace CardputerOS
