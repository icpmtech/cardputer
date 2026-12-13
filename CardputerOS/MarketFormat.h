#pragma once
#include "MarketTypes.h"
#include <cstddef>

// Conversao entre Market::Quote e o texto guardado no microSD. Puro: nao
// acede a ficheiros, para poder ser testado sem SD real.
namespace CardputerOS {
namespace MarketFormat {

// Escreve a cotacao em "buffer" (chave=valor por linha). Devolve o
// comprimento escrito (sem contar o '\0' final, sempre presente).
size_t serializeQuote(const Market::Quote& quote, char* buffer, size_t capacity);

// Le de volta uma cotacao escrita por serializeQuote. false se o texto nao
// tiver o cabecalho esperado ou faltar o simbolo.
bool deserializeQuote(const char* buffer, size_t length, Market::Quote& quote);

}
}
