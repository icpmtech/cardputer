#include <cassert>
#include <cmath>
#include <cstring>
#include <SD.h>

#include "../../CardputerOS/MarketCache.h"
#include "../../CardputerOS/MarketFormat.cpp"
#include "../../CardputerOS/MarketCache.cpp"

int main() {
  using namespace CardputerOS;

  char path[32];
  MarketCache::buildPath("BRK-A", path, sizeof(path));
  assert(std::strcmp(path, "/mercado-BRK-A.txt") == 0);
  // Simbolos como indices (com '^') sao sanitizados para nomes validos em FAT32.
  MarketCache::buildPath("^GSPC", path, sizeof(path));
  assert(std::strcmp(path, "/mercado-_GSPC.txt") == 0);

  Market::Quote quote;
  std::snprintf(quote.symbol, sizeof(quote.symbol), "AAPL");
  std::snprintf(quote.name, sizeof(quote.name), "Apple Inc.");
  std::snprintf(quote.currency, sizeof(quote.currency), "USD");
  quote.price = 338.65;
  quote.changePercent = -0.814;
  quote.closeCount = 2;
  quote.closes[0] = 1.0;
  quote.closes[1] = 2.0;
  quote.valid = true;

  // Sem cartao: falha a gravar e a ler, sem inventar dados.
  assert(!MarketCache::save("AAPL", quote));
  Market::Quote missing;
  assert(!MarketCache::load("AAPL", missing));

  SD.present = true;
  // Depois de uma falha, o SdBus espera antes de tentar montar de novo.
  testMillis += 20000;
  assert(MarketCache::save("AAPL", quote));
  Market::Quote loaded;
  assert(MarketCache::load("AAPL", loaded));
  assert(std::strcmp(loaded.symbol, "AAPL") == 0);
  assert(std::strcmp(loaded.name, "Apple Inc.") == 0);
  assert(std::fabs(loaded.price - 338.65) < 1e-3);
  assert(loaded.closeCount == 2);

  // Uma segunda gravacao substitui a anterior em vez de a acrescentar.
  quote.price = 400.0;
  quote.closeCount = 1;
  quote.closes[0] = 9.0;
  assert(MarketCache::save("AAPL", quote));
  Market::Quote reloaded;
  assert(MarketCache::load("AAPL", reloaded));
  assert(std::fabs(reloaded.price - 400.0) < 1e-3);
  assert(reloaded.closeCount == 1);

  // Outro simbolo fica no seu proprio ficheiro.
  Market::Quote msft = quote;
  std::snprintf(msft.symbol, sizeof(msft.symbol), "MSFT");
  assert(MarketCache::save("MSFT", msft));
  Market::Quote loadedMsft;
  assert(MarketCache::load("MSFT", loadedMsft));
  assert(std::strcmp(loadedMsft.symbol, "MSFT") == 0);
  Market::Quote stillAapl;
  assert(MarketCache::load("AAPL", stillAapl));
  assert(std::strcmp(stillAapl.symbol, "AAPL") == 0);
}
