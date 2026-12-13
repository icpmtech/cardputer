#pragma once
#include "MarketTypes.h"
#include <cstddef>

// Traduz a forma concreta das respostas da Yahoo Finance para os tipos
// partilhados em MarketTypes.h. So conhece texto JSON: nao faz pedidos de
// rede nem acede ao microSD (responsabilidade unica), o que permite testar
// esta logica no PC com amostras reais gravadas em teste.
namespace CardputerOS {
namespace MarketParser {

// JSON de .../v8/finance/chart/<ticker>. false se nao tiver um preco valido.
bool parseChartQuote(const char* json, Market::Quote& out);

// JSON de .../v1/finance/search?q=... Devolve quantos resultados preencheu.
size_t parseSearchResults(const char* json, Market::SearchResult* out, size_t capacity);

}
}
