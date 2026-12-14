#pragma once
#include "MarketTypes.h"
#include <cstddef>

// Alertas de preco por simbolo, guardados no microSD em
// /mercado-alertas.txt (uma linha por simbolo: SIMBOLO;acima;abaixo;flags).
// Cada simbolo tem no maximo um alerta "acima de" e um "abaixo de"; 0 = sem
// alerta. Um alerta dispara uma vez e fica marcado ate ser redefinido.
namespace CardputerOS {
namespace MarketAlerts {

constexpr size_t MAX_ALERTS = 16;
constexpr const char* ALERTS_PATH = "/mercado-alertas.txt";

struct PriceAlert {
  char symbol[Market::TICKER_CAPACITY] = {};
  double above = 0;
  double below = 0;
  bool aboveTriggered = false;
  bool belowTriggered = false;
};

enum class Hit { None, Above, Below };

// --- Formato (puro, testavel sem SD) ---
size_t serialize(const PriceAlert* alerts, size_t count, char* buffer, size_t capacity);
size_t parse(const char* text, PriceAlert* alerts, size_t capacity);

// --- Estado em memoria + microSD ---
// Le os alertas do cartao (uma vez; repete so se force). false sem cartao.
bool load(bool force = false);
// Grava todos os alertas. false se o cartao falhar (os alertas ficam em memoria).
bool save();
const PriceAlert* find(const char* symbol);
// Define um alerta. A direcao e escolhida pelo preco atual: alvo acima do
// preco atual = alerta "acima de"; abaixo = "abaixo de". false se a lista
// estiver cheia ou o alvo for invalido.
bool set(const char* symbol, double target, double currentPrice, bool& above);
bool clear(const char* symbol);
size_t count();
const PriceAlert& at(size_t index);
// Verifica um preco recebido. Marca e devolve o alerta que disparou.
Hit check(const char* symbol, double price);

#ifndef ARDUINO
void resetForTest();
#endif

}
}
