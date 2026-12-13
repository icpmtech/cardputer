#pragma once
#include "MarketTypes.h"
#include <cstddef>

// Grava e le a ultima cotacao de cada simbolo no microSD, em
// /mercado-<SIMBOLO>.txt. So conhece armazenamento: a conversao para texto
// fica em MarketFormat (responsabilidade unica), e a origem dos dados fica
// em MarketApi.
namespace CardputerOS {
namespace MarketCache {

// Calcula o caminho usado para um simbolo (exposto para testes).
void buildPath(const char* ticker, char* path, size_t capacity);

// Substitui o ficheiro do simbolo pela cotacao atual. false se o cartao
// nao estiver disponivel ou a escrita falhar.
bool save(const char* ticker, const Market::Quote& quote);

// Le a ultima cotacao guardada do simbolo. false se nao existir cartao,
// ficheiro ou os dados nao forem validos.
bool load(const char* ticker, Market::Quote& quote);

}
}
