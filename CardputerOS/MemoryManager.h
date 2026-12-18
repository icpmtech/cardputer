#pragma once
#include <cstdint>
#include "Navigation.h"

// Memoria do aparelho (heap) entre as apps. O Wi-Fi ocupa ~50 KB do heap
// quando liga; sem este modulo ficava ligado depois de sair da Sabemos e
// deixava o resto do OS sem memoria. Aqui:
//  - o Wi-Fi desliga-se sozinho ~3 s depois de a ultima app que o usa fechar;
//  - Definicoes > Memoria livre: liberta o Wi-Fi e as caches agora.
namespace CardputerOS {
namespace MemoryManager {

struct Stats {
  uint32_t freeHeap;      // bytes livres no heap de 8 bits
  uint32_t largestBlock;  // maior bloco contiguo (o que o TLS/Wi-Fi precisam)
  bool wifiOn;            // o controlador Wi-Fi esta ligado
};
Stats stats();

// Apps que usam o Wi-Fi (Sabemos, Mercado, Tempo, CSI, Apps).
bool needsWifi(Screen screen);

// Regra pura (testada no PC): desligar o Wi-Fi?
// wifiOn: o controlador esta ligado; inUse: ecra de Wi-Fi ou transferencia
// em curso; ownedByMesh: o Meshtastic tem o Wi-Fi ligado (nao mexer).
// idleMs: tempo desde a ultima utilizacao.
bool shouldRelease(bool wifiOn, bool inUse, bool ownedByMesh, uint32_t idleMs);

// Chamada a cada ciclo: aplica a regra acima. appBusy: uma transferencia
// de Wi-Fi em curso (Sabemos, Apps) - calculada por quem conhece as apps.
void update(Screen screen, uint32_t nowMs, bool appBusy);

// Desliga o Wi-Fi se estiver ligado. Devolve os bytes livres ganhos.
uint32_t releaseWifi();

// Acao do utilizador (Definicoes, L): desliga o Wi-Fi. Devolve bytes ganhos.
uint32_t releaseAll();

// Bloco contiguo reservado para o Wi-Fi/TLS: reservar no arranque (antes do
// Meshtastic); libertar antes de ligar o Wi-Fi; reservar outra vez ao desligar.
void reserveForWifi();

// Linha de memoria no registo (funciona na build de producao, sem espelho):
// heap livre, maior bloco contiguo e minimo historico desde o arranque.
void logMemory(const char* where);
uint32_t releaseReserveForWifi();

}  // namespace MemoryManager
}  // namespace CardputerOS
