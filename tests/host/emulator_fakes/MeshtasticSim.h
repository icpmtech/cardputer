// Meshtastic simulado para a variante "Mesh Kit" do emulador. Implementa a
// mesma interface que o adaptador real (CardputerOS/MeshtasticApp.cpp), com
// as mesmas verificacoes e mensagens de erro, mas sem radio: o estado e
// escolhido pelo comando MESH do emulador (ver emulator_server.cpp).
#pragma once

#include <cstddef>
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
//   node      aparece mais um no (ate 8)
// Devolve false se o nome nao existir.
bool apply(const std::string& scenario);

// Ultima mensagem colocada na fila pela app (vazia se nenhuma).
const std::string& lastQueued();
size_t queuedCount();
void reset();

}  // namespace MeshtasticSim
