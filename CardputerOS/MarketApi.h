#pragma once
#include "MarketTypes.h"
#include "SabemosFeed.h"
#include <cstddef>

// Acesso por HTTPS aos dados publicos (nao oficiais) da Yahoo Finance:
// pesquisa de simbolos, cotacao com historico de fecho e noticias em RSS.
// So conhece transporte (pedidos HTTPS, cabecalhos, tempos limite); a
// leitura do JSON fica em MarketParser e o formato RSS e o mesmo que a app
// Sabemos ja usa (SabemosFeed::parseSabemosRss), reaproveitado aqui em vez
// de duplicado.
namespace CardputerOS {
namespace MarketApi {

enum class Error { None, NoWifi, RequestFailed, HttpError, TooLarge, ParseFailed };

const char* message(Error error);

// Codifica um texto para um parametro de URL (query string). Substitui
// espacos por '+' e caracteres fora de [A-Za-z0-9-._~] por %XX. Devolve o
// comprimento escrito; termina sempre com '\0'.
size_t encodeQueryParam(const char* input, char* out, size_t capacity);

// Pesquisa simbolos por nome ou ticker. Preenche "out" com ate "capacity"
// resultados e devolve quantos encontrou em "count".
Error search(const char* query, Market::SearchResult* out, size_t capacity, size_t& count);

// Cotacao e fecho diario do ultimo mes do simbolo indicado.
Error fetchQuote(const char* ticker, Market::Quote& out);

// Noticias recentes do simbolo (ate "capacity" itens).
Error fetchNews(const char* ticker, Sabemos::SabemosItem* out, size_t capacity, size_t& count);

}
}
