#include "MarketFormat.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace CardputerOS {
namespace MarketFormat {
namespace {

bool matchKey(const char* line, const char* key, const char*& value) {
  const size_t keyLength = std::strlen(key);
  if (std::strncmp(line, key, keyLength) != 0 || line[keyLength] != '=') return false;
  value = line + keyLength + 1;
  return true;
}

}

size_t serializeQuote(const Market::Quote& quote, char* buffer, size_t capacity) {
  if (!buffer || capacity == 0) return 0;
  const int header = std::snprintf(
    buffer, capacity,
    "schema=1\n"
    "symbol=%s\n"
    "name=%s\n"
    "currency=%s\n"
    "price=%.4f\n"
    "changePercent=%.4f\n"
    "dayHigh=%.4f\n"
    "dayLow=%.4f\n"
    "weekHigh52=%.4f\n"
    "weekLow52=%.4f\n"
    "volume=%.0f\n"
    "closes=",
    quote.symbol, quote.name, quote.currency, quote.price, quote.changePercent,
    quote.dayHigh, quote.dayLow, quote.weekHigh52, quote.weekLow52, quote.volume);
  if (header < 0) return 0;
  size_t length = static_cast<size_t>(header) < capacity ? static_cast<size_t>(header) : capacity - 1;
  for (size_t i = 0; i < quote.closeCount && length < capacity; ++i) {
    const int piece = std::snprintf(buffer + length, capacity - length, "%s%.4f",
                                    i ? "," : "", quote.closes[i]);
    if (piece <= 0) break;
    if (static_cast<size_t>(piece) >= capacity - length) { length = capacity - 1; break; }
    length += static_cast<size_t>(piece);
  }
  if (length < capacity - 1) {
    buffer[length++] = '\n';
  }
  if (length >= capacity) length = capacity - 1;
  buffer[length] = '\0';
  return length;
}

bool deserializeQuote(const char* buffer, size_t length, Market::Quote& quote) {
  quote = Market::Quote{};
  if (!buffer || length == 0) return false;
  bool sawSchema = false;
  size_t position = 0;
  while (position < length) {
    size_t end = position;
    while (end < length && buffer[end] != '\n') ++end;
    const size_t lineLength = end - position;
    char line[320];
    if (lineLength < sizeof(line)) {
      std::memcpy(line, buffer + position, lineLength);
      line[lineLength] = '\0';
      const char* value = nullptr;
      if (matchKey(line, "schema", value)) {
        sawSchema = std::strcmp(value, "1") == 0;
      } else if (matchKey(line, "symbol", value)) {
        std::snprintf(quote.symbol, sizeof(quote.symbol), "%s", value);
      } else if (matchKey(line, "name", value)) {
        std::snprintf(quote.name, sizeof(quote.name), "%s", value);
      } else if (matchKey(line, "currency", value)) {
        std::snprintf(quote.currency, sizeof(quote.currency), "%s", value);
      } else if (matchKey(line, "price", value)) {
        quote.price = std::atof(value);
      } else if (matchKey(line, "changePercent", value)) {
        quote.changePercent = std::atof(value);
      } else if (matchKey(line, "dayHigh", value)) {
        quote.dayHigh = std::atof(value);
      } else if (matchKey(line, "dayLow", value)) {
        quote.dayLow = std::atof(value);
      } else if (matchKey(line, "weekHigh52", value)) {
        quote.weekHigh52 = std::atof(value);
      } else if (matchKey(line, "weekLow52", value)) {
        quote.weekLow52 = std::atof(value);
      } else if (matchKey(line, "volume", value)) {
        quote.volume = std::atof(value);
      } else if (matchKey(line, "closes", value)) {
        quote.closeCount = 0;
        const char* cursor = value;
        while (*cursor && quote.closeCount < Market::MAX_CLOSES) {
          char* nextCursor = nullptr;
          const double parsed = std::strtod(cursor, &nextCursor);
          if (nextCursor == cursor) break;
          quote.closes[quote.closeCount++] = parsed;
          cursor = (*nextCursor == ',') ? nextCursor + 1 : nextCursor;
        }
      }
    }
    position = end + 1;
  }
  quote.valid = sawSchema && quote.symbol[0] != '\0';
  return quote.valid;
}

}
}
