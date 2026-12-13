#include "../../CardputerOS/MarketParser.cpp"
#include "../../CardputerOS/MarketJson.cpp"
#include <cassert>
#include <cmath>
#include <cstring>

namespace {
// Amostra real (recortada) de
// https://query1.finance.yahoo.com/v8/finance/chart/BRK-A?range=5d&interval=1d
// Inclui "adjclose" de propósito: confirma que a extracao de "close" nao
// confunde as duas chaves.
const char* CHART_JSON =
  "{\"chart\":{\"result\":[{\"meta\":{\"currency\":\"USD\",\"symbol\":\"BRK-A\","
  "\"regularMarketPrice\":841420.0,\"regularMarketChangePercent\":-0.395,"
  "\"fiftyTwoWeekHigh\":894950.0,\"fiftyTwoWeekLow\":698000.0,"
  "\"regularMarketDayHigh\":846165.56,\"regularMarketDayLow\":841489.9,"
  "\"regularMarketVolume\":123,"
  "\"longName\":\"Berkshire Hathaway Inc.\",\"shortName\":\"Berkshire Hathaway Inc.\"},"
  "\"timestamp\":[1,2,3,4,5],\"indicators\":{\"quote\":[{\"open\":[1,2,3,4,5],"
  "\"close\":[865565.0,866780.0,858317.0,844758.0,841420.0],\"volume\":[1,2,3,4,5],"
  "\"low\":[1,2,3,4,5],\"high\":[1,2,3,4,5]}],"
  "\"adjclose\":[{\"adjclose\":[865565.0,866780.0,858317.0,844758.0,841420.0]}]}}],"
  "\"error\":null}}";

// Amostra real (recortada) de
// https://query1.finance.yahoo.com/v1/finance/search?q=AAPL&quotesCount=5
const char* SEARCH_JSON =
  "{\"explains\":[],\"count\":3,\"quotes\":["
  "{\"exchange\":\"NMS\",\"shortname\":\"Apple Inc.\",\"symbol\":\"AAPL\","
  "\"longname\":\"Apple Inc.\"},"
  "{\"exchange\":\"NGM\",\"shortname\":\"Direxion Daily AAPL Bull 2X ETF\","
  "\"symbol\":\"AAPU\"},"
  "{\"exchange\":\"BTS\",\"symbol\":\"AAPW\"}"
  "],\"news\":[]}";
}

int main() {
  using namespace CardputerOS;
  Market::Quote quote;
  assert(MarketParser::parseChartQuote(CHART_JSON, quote));
  assert(quote.valid);
  assert(std::strcmp(quote.symbol, "BRK-A") == 0);
  assert(std::strcmp(quote.name, "Berkshire Hathaway Inc.") == 0);
  assert(std::strcmp(quote.currency, "USD") == 0);
  assert(std::fabs(quote.price - 841420.0) < 1e-6);
  assert(std::fabs(quote.changePercent + 0.395) < 1e-9);
  assert(std::fabs(quote.weekHigh52 - 894950.0) < 1e-6);
  assert(std::fabs(quote.weekLow52 - 698000.0) < 1e-6);
  assert(std::fabs(quote.volume - 123.0) < 1e-6);
  assert(quote.closeCount == 5);
  assert(std::fabs(quote.closes[0] - 865565.0) < 1e-6);
  assert(std::fabs(quote.closes[4] - 841420.0) < 1e-6);

  assert(!MarketParser::parseChartQuote("{\"chart\":{\"result\":null}}", quote));
  assert(!quote.valid);
  assert(!MarketParser::parseChartQuote(nullptr, quote));

  Market::SearchResult results[Market::MAX_SEARCH_RESULTS];
  const size_t count = MarketParser::parseSearchResults(SEARCH_JSON, results,
                                                         Market::MAX_SEARCH_RESULTS);
  assert(count == 3);
  assert(std::strcmp(results[0].symbol, "AAPL") == 0);
  assert(std::strcmp(results[0].name, "Apple Inc.") == 0);
  assert(std::strcmp(results[1].symbol, "AAPU") == 0);
  assert(std::strcmp(results[1].name, "Direxion Daily AAPL Bull 2X ETF") == 0);
  // Sem shortname/longname: usa o proprio simbolo como nome.
  assert(std::strcmp(results[2].symbol, "AAPW") == 0);
  assert(std::strcmp(results[2].name, "AAPW") == 0);

  // Respeita a capacidade do destino.
  Market::SearchResult limited[2];
  assert(MarketParser::parseSearchResults(SEARCH_JSON, limited, 2) == 2);

  assert(MarketParser::parseSearchResults("{\"quotes\":[]}", results,
                                          Market::MAX_SEARCH_RESULTS) == 0);
}
