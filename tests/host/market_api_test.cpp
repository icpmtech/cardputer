#include "../../CardputerOS/MarketApi.cpp"
#include <cassert>
#include <cstring>

int main() {
  using namespace CardputerOS::MarketApi;

  char out[64];
  assert(encodeQueryParam("AAPL", out, sizeof(out)) == 4);
  assert(std::strcmp(out, "AAPL") == 0);

  assert(encodeQueryParam("Apple Inc", out, sizeof(out)) == 9);
  assert(std::strcmp(out, "Apple+Inc") == 0);

  assert(encodeQueryParam("^GSPC", out, sizeof(out)) == 7);
  assert(std::strcmp(out, "%5EGSPC") == 0);

  assert(encodeQueryParam("BRK-A", out, sizeof(out)) == 5);
  assert(std::strcmp(out, "BRK-A") == 0);

  // Respeita a capacidade do destino sem ultrapassar o buffer.
  char small[5];
  const size_t written = encodeQueryParam("Apple Inc", small, sizeof(small));
  assert(written < sizeof(small));
  assert(small[written] == '\0');

  assert(std::strlen(message(CardputerOS::MarketApi::Error::NoWifi)) > 0);
  assert(std::strlen(message(CardputerOS::MarketApi::Error::None)) == 0);

  // Sem o ambiente Arduino, os pedidos de rede falham de forma previsivel,
  // sem travar nem inventar dados.
  CardputerOS::Market::SearchResult results[CardputerOS::Market::MAX_SEARCH_RESULTS];
  size_t count = 123;
  assert(search("AAPL", results, CardputerOS::Market::MAX_SEARCH_RESULTS, count) ==
         Error::RequestFailed);
  assert(count == 0);

  CardputerOS::Market::Quote quote;
  quote.valid = true;
  assert(fetchQuote("AAPL", quote) == Error::RequestFailed);
  assert(!quote.valid);

  CardputerOS::Sabemos::SabemosItem items[CardputerOS::Sabemos::MAX_SABEMOS_ITEMS];
  count = 123;
  assert(fetchNews("AAPL", items, CardputerOS::Sabemos::MAX_SABEMOS_ITEMS, count) ==
         Error::RequestFailed);
  assert(count == 0);
}
