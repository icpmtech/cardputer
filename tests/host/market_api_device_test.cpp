#include <cassert>
#include <cstring>

#include "../../CardputerOS/MarketApi.cpp"

namespace {
// Mesma amostra (recortada) usada em market_parser_test.cpp.
const char* CHART_JSON =
  "{\"chart\":{\"result\":[{\"meta\":{\"currency\":\"USD\",\"symbol\":\"BRK-A\","
  "\"regularMarketPrice\":841420.0,\"regularMarketChangePercent\":-0.395,"
  "\"fiftyTwoWeekHigh\":894950.0,\"fiftyTwoWeekLow\":698000.0,"
  "\"regularMarketDayHigh\":846165.56,\"regularMarketDayLow\":841489.9,"
  "\"longName\":\"Berkshire Hathaway Inc.\",\"shortName\":\"Berkshire Hathaway Inc.\"},"
  "\"timestamp\":[1,2,3,4,5],\"indicators\":{\"quote\":[{\"open\":[1,2,3,4,5],"
  "\"close\":[865565.0,866780.0,858317.0,844758.0,841420.0],\"volume\":[1,2,3,4,5],"
  "\"low\":[1,2,3,4,5],\"high\":[1,2,3,4,5]}],"
  "\"adjclose\":[{\"adjclose\":[865565.0,866780.0,858317.0,844758.0,841420.0]}]}}],"
  "\"error\":null}}";

const char* SEARCH_JSON =
  "{\"explains\":[],\"count\":1,\"quotes\":["
  "{\"exchange\":\"NMS\",\"shortname\":\"Berkshire Hathaway\",\"symbol\":\"BRK-A\","
  "\"longname\":\"Berkshire Hathaway Inc.\"}"
  "],\"news\":[]}";

const char* RSS_XML =
  "<?xml version=\"1.0\"?><rss><channel>"
  "<item><title>Berkshire reports results</title>"
  "<description>Summary text</description></item>"
  "</channel></rss>";

void resetScript() {
  fakeNetworkScript = FakeNetworkScript{};
  fakeNetworkCallCount = 0;
  wifiStatus = WL_CONNECTED;
}
}

int main() {
  using namespace CardputerOS;
  using namespace CardputerOS::MarketApi;

  // Cenario do bug relatado: HTTP 200 completo, mas a ligacao mantem-se
  // aberta ("keep-alive"), como a Yahoo Finance faz. Antes da correcao, o
  // pedido ficava preso a espera de mais dados ate ao tempo limite e
  // devolvia "Falha HTTP: 200" com o codigo da resposta que, na realidade,
  // tinha tido sucesso.
  resetScript();
  fakeNetworkScript.status = 200;
  fakeNetworkScript.body = CHART_JSON;
  fakeNetworkScript.bodyLength = std::strlen(CHART_JSON);
  fakeNetworkScript.reportedSize = static_cast<int>(fakeNetworkScript.bodyLength);
  fakeNetworkScript.staysConnectedForever = true;
  fakeNetworkScript.chunkSize = 37; // entrega aos poucos, como a rede real

  Market::Quote quote;
  int httpStatus = 0;
  const uint32_t before = testMillis;
  assert(fetchQuote("BRK-A", quote, httpStatus) == Error::None);
  assert(httpStatus == 200);
  assert(quote.valid);
  assert(std::strcmp(quote.symbol, "BRK-A") == 0);
  assert(std::strcmp(quote.name, "Berkshire Hathaway Inc.") == 0);
  assert(quote.closeCount == 5);
  // Nao deve ter avancado perto do tempo limite (8000 ms): confirma que
  // parou assim que o corpo completo chegou, nao por ter esgotado o tempo.
  assert(testMillis - before < 500);

  // Mesmo cenario para a pesquisa, que usa um corpo mais pequeno.
  resetScript();
  fakeNetworkScript.status = 200;
  fakeNetworkScript.body = SEARCH_JSON;
  fakeNetworkScript.bodyLength = std::strlen(SEARCH_JSON);
  fakeNetworkScript.reportedSize = static_cast<int>(fakeNetworkScript.bodyLength);
  fakeNetworkScript.staysConnectedForever = true;
  Market::SearchResult results[Market::MAX_SEARCH_RESULTS];
  size_t count = 0;
  httpStatus = 0;
  assert(search("BRK-A", results, Market::MAX_SEARCH_RESULTS, count, httpStatus) == Error::None);
  assert(httpStatus == 200);
  assert(count == 1);
  assert(std::strcmp(results[0].symbol, "BRK-A") == 0);

  // Noticias (RSS), tambem com ligacao persistente.
  resetScript();
  fakeNetworkScript.status = 200;
  fakeNetworkScript.body = RSS_XML;
  fakeNetworkScript.bodyLength = std::strlen(RSS_XML);
  fakeNetworkScript.reportedSize = static_cast<int>(fakeNetworkScript.bodyLength);
  fakeNetworkScript.staysConnectedForever = true;
  Sabemos::SabemosItem items[Sabemos::MAX_SABEMOS_ITEMS];
  count = 0;
  httpStatus = 0;
  assert(fetchNews("BRK-A", items, Sabemos::MAX_SABEMOS_ITEMS, count, httpStatus) == Error::None);
  assert(httpStatus == 200);
  assert(count == 1);
  assert(std::strcmp(items[0].title, "Berkshire reports results") == 0);

  // Tamanho desconhecido (resposta em bocados, sem Content-Length) com a
  // ligacao a fechar normalmente no fim: o caminho anterior continua a
  // funcionar.
  resetScript();
  fakeNetworkScript.status = 200;
  fakeNetworkScript.body = CHART_JSON;
  fakeNetworkScript.bodyLength = std::strlen(CHART_JSON);
  fakeNetworkScript.reportedSize = -1;
  fakeNetworkScript.staysConnectedForever = false;
  httpStatus = 0;
  assert(fetchQuote("BRK-A", quote, httpStatus) == Error::None);
  assert(quote.valid);

  // Erro HTTP real (por exemplo, simbolo nao encontrado): o codigo exato
  // chega ate quem chamou, em vez de uma mensagem generica.
  resetScript();
  fakeNetworkScript.status = 404;
  httpStatus = 0;
  assert(fetchQuote("INVALIDO", quote, httpStatus) == Error::HttpError);
  assert(httpStatus == 404);
  assert(!quote.valid);
  char formatted[80];
  formatMessage(Error::HttpError, httpStatus, formatted, sizeof(formatted));
  assert(std::strcmp(formatted, "Falha HTTP: 404") == 0);

  // Resposta maior do que o limite: nao tenta ler o corpo.
  resetScript();
  fakeNetworkScript.status = 200;
  fakeNetworkScript.reportedSize = MAX_BODY_BYTES + 10;
  httpStatus = 0;
  assert(fetchQuote("BRK-A", quote, httpStatus) == Error::TooLarge);

  // Sem Wi-Fi, nao chega a tentar a rede.
  resetScript();
  wifiStatus = 0;
  httpStatus = 123;
  assert(fetchQuote("BRK-A", quote, httpStatus) == Error::NoWifi);
  assert(httpStatus == 0);
  assert(fakeNetworkCallCount == 0);
}
