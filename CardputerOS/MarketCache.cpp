#include "MarketCache.h"
#include "MarketFormat.h"
#include "BoardPins.h"
#include "SdBus.h"
#include <SD.h>
#include <SPI.h>
#include <cctype>
#include <cstdio>

namespace CardputerOS {
namespace MarketCache {
namespace {
constexpr size_t BUFFER_CAPACITY = 900;
constexpr uint32_t SD_CLOCK_HZ = 25000000;
}

void buildPath(const char* ticker, char* path, size_t capacity) {
  char sanitized[13] = {};
  size_t written = 0;
  for (size_t i = 0; ticker && ticker[i] && written < sizeof(sanitized) - 1; ++i) {
    const unsigned char c = static_cast<unsigned char>(ticker[i]);
    const bool allowed = std::isalnum(c) || c == '.' || c == '-';
    sanitized[written++] = allowed ? static_cast<char>(std::toupper(c)) : '_';
  }
  sanitized[written] = '\0';
  if (!written) std::snprintf(sanitized, sizeof(sanitized), "ticker");
  std::snprintf(path, capacity, "/mercado-%s.txt", sanitized);
}

bool save(const char* ticker, const Market::Quote& quote) {
  char path[32];
  buildPath(ticker, path, sizeof(path));
  if (!SD.begin(BoardPins::SD_CS, SdBus::bus(), SD_CLOCK_HZ) || SD.cardType() == CARD_NONE) {
    return false;
  }
  File file = SD.open(path, FILE_WRITE);
  if (!file || file.isDirectory()) return false;
  char buffer[BUFFER_CAPACITY];
  const size_t length = MarketFormat::serializeQuote(quote, buffer, sizeof(buffer));
  const size_t written = file.write(reinterpret_cast<const uint8_t*>(buffer), length);
  file.flush();
  const bool writeError = file.getWriteError() != 0;
  file.close();
  return length > 0 && written == length && !writeError;
}

bool load(const char* ticker, Market::Quote& quote) {
  char path[32];
  buildPath(ticker, path, sizeof(path));
  if (!SD.begin(BoardPins::SD_CS, SdBus::bus(), SD_CLOCK_HZ) || SD.cardType() == CARD_NONE) {
    return false;
  }
  File file = SD.open(path, FILE_READ);
  if (!file || file.isDirectory()) return false;
  char buffer[BUFFER_CAPACITY];
  size_t length = 0;
  while (length + 1 < sizeof(buffer) && file.available()) {
    const int character = file.read();
    if (character < 0) break;
    buffer[length++] = static_cast<char>(character);
  }
  buffer[length] = '\0';
  file.close();
  return MarketFormat::deserializeQuote(buffer, length, quote);
}

}
}
