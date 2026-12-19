#pragma once
#include <cstddef>
#include <cstdint>

// Sons curtos da interface. Nao bloqueiam: o M5Unified toca-os numa tarefa
// propria. As escolhas (som ao navegar, som das cotacoes/alertas) ficam na
// memoria NVS do ESP32, para funcionarem mesmo sem microSD.
namespace CardputerOS {
namespace Sound {

void begin();
void suspend(bool suspended);

// Volume do altifalante para os sons da interface (Fn+= aumenta, Fn+- diminui).
// Fica guardado na NVS; a chamada de voz usa o volume maximo por si.
uint8_t volumeLevel();
void changeVolume(int delta);

bool navigationEnabled();
void setNavigationEnabled(bool enabled);
bool quotesEnabled();
void setQuotesEnabled(bool enabled);

// Interface (respeitam navigationEnabled()).
void navigate();
void select();
void back();

// Cotacoes e alertas (respeitam quotesEnabled()).
void quoteUp();
void quoteDown();
void quoteSame();
void alert();

// Mensagem Meshtastic recebida (respeita navigationEnabled()).
void message();

#ifndef ARDUINO
// Apenas para testes no PC: frequencias tocadas desde o ultimo clear.
const uint32_t* testTones(size_t& count);
void clearTestTones();
#endif

}
}
