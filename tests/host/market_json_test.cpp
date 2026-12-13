#include "../../CardputerOS/MarketJson.cpp"
#include <cassert>
#include <cmath>
#include <cstring>

int main() {
  using namespace CardputerOS::MarketJson;

  // findNumber: positivo, negativo, inteiro grande e "null".
  double value = 0;
  assert(findNumber("{\"price\":338.65}", "price", &value) && std::fabs(value - 338.65) < 1e-9);
  assert(findNumber("{\"changePercent\":-0.814}", "changePercent", &value) &&
         std::fabs(value + 0.814) < 1e-9);
  assert(findNumber("{\"price\":841420.0}", "price", &value) &&
         std::fabs(value - 841420.0) < 1e-6);
  assert(!findNumber("{\"price\":null}", "price", &value));
  assert(!findNumber("{\"other\":1}", "price", &value));

  bool flag = false;
  assert(findBool("{\"hasPrePostMarketData\":true}", "hasPrePostMarketData", &flag) && flag);
  assert(findBool("{\"isCMEFuture\":false}", "isCMEFuture", &flag) && !flag);
  assert(!findBool("{\"isCMEFuture\":1}", "isCMEFuture", &flag));

  // findString: simples, com escapes e com \u.
  char text[64] = {};
  assert(findString("{\"symbol\":\"AAPL\"}", "symbol", text, sizeof(text)) &&
         std::strcmp(text, "AAPL") == 0);
  assert(findString("{\"name\":\"Procter \\u0026 Gamble\"}", "name", text, sizeof(text)) &&
         std::strcmp(text, "Procter & Gamble") == 0);
  assert(findString("{\"name\":\"Say \\\"hi\\\"\"}", "name", text, sizeof(text)) &&
         std::strcmp(text, "Say \"hi\"") == 0);
  assert(!findString("{\"name\":123}", "name", text, sizeof(text)));
  // Um valor maior do que a capacidade fica truncado mas sempre com '\0'.
  char small[4] = {};
  assert(findString("{\"name\":\"Apple Inc.\"}", "name", small, sizeof(small)));
  assert(std::strlen(small) == 3);

  // findNumberArray: inclui "null" no meio sem quebrar as seguintes.
  double closes[8] = {};
  size_t count = findNumberArray("{\"close\":[1.5,null,2.25,-3.0]}", "close", closes, 8);
  assert(count == 3);
  assert(std::fabs(closes[0] - 1.5) < 1e-9);
  assert(std::fabs(closes[1] - 2.25) < 1e-9);
  assert(std::fabs(closes[2] + 3.0) < 1e-9);
  // Respeita a capacidade do destino.
  double limited[2] = {};
  assert(findNumberArray("{\"close\":[1,2,3]}", "close", limited, 2) == 2);
  assert(findNumberArray("{\"other\":1}", "close", closes, 8) == 0);

  // nthObject: separa objetos dentro de um array, ignorando chavetas em texto.
  const char* json =
    "{\"quotes\":[{\"symbol\":\"AAPL\",\"note\":\"a {b} c\"},{\"symbol\":\"MSFT\"}]}";
  size_t length = 0;
  const char* first = nthObject(json, "quotes", 0, &length);
  assert(first && length > 0);
  char buffer[128];
  std::memcpy(buffer, first, length);
  buffer[length] = '\0';
  assert(findString(buffer, "symbol", text, sizeof(text)) && std::strcmp(text, "AAPL") == 0);
  const char* second = nthObject(json, "quotes", 1, &length);
  assert(second);
  std::memcpy(buffer, second, length);
  buffer[length] = '\0';
  assert(findString(buffer, "symbol", text, sizeof(text)) && std::strcmp(text, "MSFT") == 0);
  assert(!nthObject(json, "quotes", 2, &length));
  assert(!nthObject(json, "missing", 0, &length));
}
