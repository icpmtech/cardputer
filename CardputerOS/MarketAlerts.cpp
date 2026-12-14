#include "MarketAlerts.h"
#include "SdBus.h"
#include "DebugLog.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace CardputerOS {
namespace MarketAlerts {
namespace {
PriceAlert alerts[MAX_ALERTS] = {};
size_t alertCount = 0;
bool loaded = false;
constexpr size_t FILE_CAPACITY = MAX_ALERTS * 64 + 32;

bool sameSymbol(const char* a, const char* b) {
  return a && b && strcasecmp(a, b) == 0;
}

PriceAlert* findMutable(const char* symbol) {
  for (size_t i = 0; i < alertCount; ++i) {
    if (sameSymbol(alerts[i].symbol, symbol)) return &alerts[i];
  }
  return nullptr;
}

void removeAt(size_t index) {
  for (size_t i = index; i + 1 < alertCount; ++i) alerts[i] = alerts[i + 1];
  if (alertCount) --alertCount;
  alerts[alertCount] = PriceAlert{};
}
}

size_t serialize(const PriceAlert* list, size_t count, char* buffer, size_t capacity) {
  if (!buffer || !capacity) return 0;
  size_t written = 0;
  buffer[0] = '\0';
  const int header = std::snprintf(buffer, capacity, "cardputer-alertas v1\n");
  if (header < 0 || static_cast<size_t>(header) >= capacity) return 0;
  written = static_cast<size_t>(header);
  for (size_t i = 0; i < count; ++i) {
    const PriceAlert& alert = list[i];
    if (!alert.symbol[0] || (alert.above <= 0 && alert.below <= 0)) continue;
    const int length = std::snprintf(buffer + written, capacity - written,
                                     "%s;%.6g;%.6g;%d%d\n", alert.symbol, alert.above,
                                     alert.below, alert.aboveTriggered ? 1 : 0,
                                     alert.belowTriggered ? 1 : 0);
    if (length < 0 || written + static_cast<size_t>(length) >= capacity) break;
    written += static_cast<size_t>(length);
  }
  return written;
}

size_t parse(const char* text, PriceAlert* list, size_t capacity) {
  if (!text || !list || !capacity) return 0;
  if (std::strncmp(text, "cardputer-alertas v1\n", 21) != 0) return 0;
  size_t count = 0;
  const char* line = text + 21;
  while (*line && count < capacity) {
    const char* end = std::strchr(line, '\n');
    const size_t length = end ? static_cast<size_t>(end - line) : std::strlen(line);
    char row[64];
    if (length && length < sizeof(row)) {
      std::memcpy(row, line, length);
      row[length] = '\0';
      char* fields[4] = {};
      size_t fieldCount = 0;
      char* cursor = row;
      fields[fieldCount++] = cursor;
      while (*cursor && fieldCount < 4) {
        if (*cursor == ';') {
          *cursor = '\0';
          fields[fieldCount++] = cursor + 1;
        }
        ++cursor;
      }
      if (fieldCount == 4 && fields[0][0] &&
          std::strlen(fields[0]) < Market::TICKER_CAPACITY) {
        PriceAlert alert;
        std::snprintf(alert.symbol, sizeof(alert.symbol), "%s", fields[0]);
        alert.above = std::strtod(fields[1], nullptr);
        alert.below = std::strtod(fields[2], nullptr);
        alert.aboveTriggered = fields[3][0] == '1';
        alert.belowTriggered = fields[3][0] && fields[3][1] == '1';
        if (alert.above < 0) alert.above = 0;
        if (alert.below < 0) alert.below = 0;
        if (alert.above > 0 || alert.below > 0) list[count++] = alert;
      }
    }
    if (!end) break;
    line = end + 1;
  }
  return count;
}

bool load(bool force) {
  if (loaded && !force) return true;
  if (!SdBus::mount()) return false;
  loaded = true;
  alertCount = 0;
  if (!SD.exists(ALERTS_PATH)) return true;
  File file = SD.open(ALERTS_PATH, FILE_READ);
  if (!file || file.isDirectory()) {
    CPOS_LOGE("alertas", "nao foi possivel abrir %s", ALERTS_PATH);
    return false;
  }
  static char text[FILE_CAPACITY];
  size_t length = 0;
  while (length + 1 < sizeof(text) && file.available()) {
    const int character = file.read();
    if (character < 0) break;
    text[length++] = static_cast<char>(character);
  }
  file.close();
  text[length] = '\0';
  alertCount = parse(text, alerts, MAX_ALERTS);
  return true;
}

bool save() {
  if (!SdBus::mount()) {
    CPOS_LOGW("alertas", "microSD indisponivel: alertas so em memoria");
    return false;
  }
  static char text[FILE_CAPACITY];
  const size_t length = serialize(alerts, alertCount, text, sizeof(text));
  File file = SD.open(ALERTS_PATH, FILE_WRITE);
  if (!file || file.isDirectory()) {
    CPOS_LOGE("alertas", "nao foi possivel gravar %s", ALERTS_PATH);
    return false;
  }
  const size_t written = file.write(reinterpret_cast<const uint8_t*>(text), length);
  file.flush();
  const bool writeError = file.getWriteError() != 0;
  file.close();
  if (written != length || writeError) {
    CPOS_LOGE("alertas", "escrita incompleta em %s", ALERTS_PATH);
    return false;
  }
  return true;
}

const PriceAlert* find(const char* symbol) { return findMutable(symbol); }

bool set(const char* symbol, double target, double currentPrice, bool& above) {
  above = target > currentPrice;
  if (!symbol || !symbol[0] || target <= 0 || target == currentPrice ||
      std::strlen(symbol) >= Market::TICKER_CAPACITY) {
    return false;
  }
  PriceAlert* alert = findMutable(symbol);
  if (!alert) {
    if (alertCount >= MAX_ALERTS) return false;
    alert = &alerts[alertCount++];
    *alert = PriceAlert{};
    std::snprintf(alert->symbol, sizeof(alert->symbol), "%s", symbol);
  }
  if (above) {
    alert->above = target;
    alert->aboveTriggered = false;
  } else {
    alert->below = target;
    alert->belowTriggered = false;
  }
  return true;
}

bool clear(const char* symbol) {
  for (size_t i = 0; i < alertCount; ++i) {
    if (sameSymbol(alerts[i].symbol, symbol)) {
      removeAt(i);
      return true;
    }
  }
  return false;
}

size_t count() { return alertCount; }

const PriceAlert& at(size_t index) {
  static const PriceAlert empty;
  return index < alertCount ? alerts[index] : empty;
}

Hit check(const char* symbol, double price) {
  PriceAlert* alert = findMutable(symbol);
  if (!alert || price <= 0) return Hit::None;
  if (alert->above > 0 && !alert->aboveTriggered && price >= alert->above) {
    alert->aboveTriggered = true;
    return Hit::Above;
  }
  if (alert->below > 0 && !alert->belowTriggered && price <= alert->below) {
    alert->belowTriggered = true;
    return Hit::Below;
  }
  return Hit::None;
}

#ifndef ARDUINO
void resetForTest() {
  for (PriceAlert& alert : alerts) alert = PriceAlert{};
  alertCount = 0;
  loaded = false;
}
#endif

}
}
