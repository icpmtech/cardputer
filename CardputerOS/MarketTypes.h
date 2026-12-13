#pragma once
#include <cstddef>

// Dados partilhados pela app Mercado. Nenhum tipo aqui depende do Arduino,
// de HTTP ou do microSD: mantem a camada de dados independente de onde vem
// a informacao ou de onde fica guardada (principio de inversao de
// dependencias aplicado de forma simples a um firmware sem classes virtuais).
namespace CardputerOS {
namespace Market {

constexpr size_t TICKER_CAPACITY = 12;
constexpr size_t NAME_CAPACITY = 48;
constexpr size_t CURRENCY_CAPACITY = 8;
constexpr size_t MAX_CLOSES = 32;
constexpr size_t MAX_SEARCH_RESULTS = 6;

// Cotacao e historico recente de um instrumento (acao, ETF, indice).
struct Quote {
  char symbol[TICKER_CAPACITY] = {};
  char name[NAME_CAPACITY] = {};
  char currency[CURRENCY_CAPACITY] = {};
  double price = 0;
  double changePercent = 0;
  double dayHigh = 0;
  double dayLow = 0;
  double weekHigh52 = 0;
  double weekLow52 = 0;
  double volume = 0;
  double closes[MAX_CLOSES] = {};
  size_t closeCount = 0;
  bool valid = false;
};

// Resultado de uma pesquisa por nome ou simbolo.
struct SearchResult {
  char symbol[TICKER_CAPACITY] = {};
  char name[NAME_CAPACITY] = {};
};

}
}
