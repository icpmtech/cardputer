#include "../../CardputerOS/MarketFormat.cpp"
#include <cassert>
#include <cmath>
#include <cstring>

int main() {
  using namespace CardputerOS;
  Market::Quote quote;
  std::snprintf(quote.symbol, sizeof(quote.symbol), "AAPL");
  std::snprintf(quote.name, sizeof(quote.name), "Apple Inc.");
  std::snprintf(quote.currency, sizeof(quote.currency), "USD");
  quote.price = 338.65;
  quote.changePercent = -0.814;
  quote.dayHigh = 342.353;
  quote.dayLow = 338.17;
  quote.weekHigh52 = 360.83;
  quote.weekLow52 = 243.42;
  quote.volume = 41328814;
  quote.closeCount = 4;
  quote.closes[0] = 354.88;
  quote.closes[1] = 356.27;
  quote.closes[2] = 352.78;
  quote.closes[3] = 338.65;
  quote.valid = true;

  char buffer[900];
  const size_t length = MarketFormat::serializeQuote(quote, buffer, sizeof(buffer));
  assert(length > 0 && length < sizeof(buffer));
  assert(buffer[length] == '\0');

  Market::Quote restored;
  assert(MarketFormat::deserializeQuote(buffer, length, restored));
  assert(restored.valid);
  assert(std::strcmp(restored.symbol, "AAPL") == 0);
  assert(std::strcmp(restored.name, "Apple Inc.") == 0);
  assert(std::strcmp(restored.currency, "USD") == 0);
  assert(std::fabs(restored.price - 338.65) < 1e-3);
  assert(std::fabs(restored.changePercent + 0.814) < 1e-3);
  assert(std::fabs(restored.dayHigh - 342.353) < 1e-3);
  assert(std::fabs(restored.weekHigh52 - 360.83) < 1e-3);
  assert(std::fabs(restored.volume - 41328814) < 1.0);
  assert(restored.closeCount == 4);
  assert(std::fabs(restored.closes[0] - 354.88) < 1e-3);
  assert(std::fabs(restored.closes[3] - 338.65) < 1e-3);

  // Texto sem "schema=1" nao e aceite como cache valida.
  Market::Quote invalid;
  assert(!MarketFormat::deserializeQuote("symbol=AAPL\n", 12, invalid));
  assert(!invalid.valid);
  assert(!MarketFormat::deserializeQuote(nullptr, 0, invalid));
  assert(!MarketFormat::deserializeQuote("", 0, invalid));

  // Um destino minusculo trunca mas nunca estoura o buffer.
  char tiny[16];
  const size_t tinyLength = MarketFormat::serializeQuote(quote, tiny, sizeof(tiny));
  assert(tinyLength < sizeof(tiny));
  assert(tiny[tinyLength] == '\0');
}
