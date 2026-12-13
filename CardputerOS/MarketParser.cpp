#include "MarketParser.h"
#include "MarketJson.h"
#include <cstdio>
#include <cstring>

namespace CardputerOS {
namespace MarketParser {
namespace {
constexpr size_t OBJECT_BUFFER_CAPACITY = 800;
}

bool parseChartQuote(const char* json, Market::Quote& out) {
  out = Market::Quote{};
  if (!json) return false;
  double price = 0;
  if (!MarketJson::findNumber(json, "regularMarketPrice", &price)) return false;
  out.price = price;
  MarketJson::findString(json, "symbol", out.symbol, sizeof(out.symbol));
  if (!MarketJson::findString(json, "longName", out.name, sizeof(out.name))) {
    MarketJson::findString(json, "shortName", out.name, sizeof(out.name));
  }
  MarketJson::findString(json, "currency", out.currency, sizeof(out.currency));
  MarketJson::findNumber(json, "regularMarketChangePercent", &out.changePercent);
  MarketJson::findNumber(json, "regularMarketDayHigh", &out.dayHigh);
  MarketJson::findNumber(json, "regularMarketDayLow", &out.dayLow);
  MarketJson::findNumber(json, "fiftyTwoWeekHigh", &out.weekHigh52);
  MarketJson::findNumber(json, "fiftyTwoWeekLow", &out.weekLow52);
  MarketJson::findNumber(json, "regularMarketVolume", &out.volume);
  out.closeCount = MarketJson::findNumberArray(json, "close", out.closes, Market::MAX_CLOSES);
  out.valid = true;
  return true;
}

size_t parseSearchResults(const char* json, Market::SearchResult* out, size_t capacity) {
  if (!json || !out || capacity == 0) return 0;
  size_t count = 0;
  for (size_t index = 0; count < capacity; ++index) {
    size_t length = 0;
    const char* object = MarketJson::nthObject(json, "quotes", index, &length);
    if (!object) break;
    if (length >= OBJECT_BUFFER_CAPACITY) length = OBJECT_BUFFER_CAPACITY - 1;
    char buffer[OBJECT_BUFFER_CAPACITY];
    std::memcpy(buffer, object, length);
    buffer[length] = '\0';

    char symbol[Market::TICKER_CAPACITY] = {};
    if (!MarketJson::findString(buffer, "symbol", symbol, sizeof(symbol)) || !symbol[0]) {
      continue;
    }
    Market::SearchResult& result = out[count];
    std::snprintf(result.symbol, sizeof(result.symbol), "%s", symbol);
    if (!MarketJson::findString(buffer, "longname", result.name, sizeof(result.name)) ||
        !result.name[0]) {
      if (!MarketJson::findString(buffer, "shortname", result.name, sizeof(result.name)) ||
          !result.name[0]) {
        std::snprintf(result.name, sizeof(result.name), "%s", symbol);
      }
    }
    ++count;
  }
  return count;
}

}
}
