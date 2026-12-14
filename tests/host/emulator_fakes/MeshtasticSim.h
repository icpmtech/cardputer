// Meshtastic simulado para a variante "Mesh Kit" do emulador. Implementa a
// mesma interface que o adaptador real (CardputerOS/MeshtasticApp.cpp), com
// as mesmas verificacoes e mensagens de erro, mas sem radio: o estado e
// escolhido pelo comando MESH do emulador (ver emulator_server.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace MeshtasticSim {

// Cenarios:
//   noregion  arranque normal: regiao por definir (estado de fabrica)
//   ready     regiao EU_868, radio pronto, TX ativa, 3 nos
//   nocap     regiao definida mas sem CAP/radio (radio indisponivel)
//   txoff     radio pronto com TX desativada
//   down      core Meshtastic nao arrancou
//   wifi      Wi-Fi Meshtastic ativo (bloqueia a app Sabemos)
//   msg       chega uma mensagem de outro no (mantem o resto do estado)
//   dm        chega uma mensagem direta de RUI
//   node      aparece mais um no (ate 8)
// Devolve false se o nome nao existir.
bool apply(const std::string& scenario);

// Ultima mensagem colocada na fila pela app (vazia se nenhuma).
const std::string& lastQueued();
size_t queuedCount();
// Destino (0xFFFFFFFF = difusao) e canal da ultima mensagem enviada.
uint32_t lastQueuedTo();
unsigned lastQueuedChannel();
// Codigo da regiao LoRa (0 = por definir).
unsigned region();
void reset();

}  // namespace MeshtasticSim
