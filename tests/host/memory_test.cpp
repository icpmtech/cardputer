// Testes da gestao de memoria: regra para desligar o Wi-Fi quando nenhuma
// app o usa (MemoryManager::shouldRelease), sem hardware.
#include <cassert>
#include <cstdio>

#include "../../CardputerOS/Navigation.h"

namespace CardputerOS {
namespace {
Screen testScreen = Screen::Menu;
}
Screen currentScreen() { return testScreen; }
void setScreen(Screen screen) { testScreen = screen; }
void showMenu() { testScreen = Screen::Menu; }
namespace AppStore {
bool busy() { return false; }
void releaseCache() {}
}  // namespace AppStore
namespace Sabemos {
bool busy() { return false; }
}  // namespace Sabemos
}  // namespace CardputerOS

#include "../../CardputerOS/MemoryManager.cpp"

using namespace CardputerOS;

int main() {
  using MemoryManager::shouldRelease;
  // Wi-Fi desligado: nada a fazer.
  assert(!shouldRelease(false, false, false, 60000));
  // Wi-Fi ligado e numa app que o usa: fica.
  assert(!shouldRelease(true, true, false, 60000));
  // Transferencia em curso (inUse): fica, mesmo parada no menu.
  assert(!shouldRelease(true, true, false, 0));
  // Meshtastic com o Wi-Fi configurado: nunca mexer.
  assert(!shouldRelease(true, false, true, 60000));
  // Saiu da app ha pouco: espera o tempo de cortesia.
  assert(!shouldRelease(true, false, false, 2999));
  // Passado o tempo: desliga.
  assert(shouldRelease(true, false, false, 3000));
  assert(MemoryManager::needsWifi(Screen::Sabemos));
  assert(MemoryManager::needsWifi(Screen::Market));
  assert(!MemoryManager::needsWifi(Screen::Menu));
  assert(!MemoryManager::needsWifi(Screen::Gps));

  // update(): sair da Sabemos para o menu desliga depois do tempo de espera.
  testScreen = Screen::Sabemos;
  MemoryManager::update(Screen::Sabemos, 1000, false);
  testScreen = Screen::Menu;
  MemoryManager::update(Screen::Menu, 2000, false);  // ainda dentro da cortesia
  MemoryManager::update(Screen::Menu, 5000, false);
  std::puts("PASS: gestao de memoria (Wi-Fi desliga apos uso)");
  return 0;
}
