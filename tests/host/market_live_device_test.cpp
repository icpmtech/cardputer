#include <cassert>
#include <cstring>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Sound.cpp"
#include "../../CardputerOS/MarketJson.cpp"
#include "../../CardputerOS/MarketParser.cpp"
#include "../../CardputerOS/MarketFormat.cpp"
#include "../../CardputerOS/MarketCache.cpp"
#include "../../CardputerOS/MarketAlerts.cpp"
#include "../../CardputerOS/MarketApi.cpp"
#include "../../CardputerOS/SabemosFeed.cpp"
#include "../../CardputerOS/Market.cpp"

// O "launcher" nao faz parte deste teste; so precisamos de um alvo valido
// para o Fn+Backspace e o Backspace vazio da pesquisa poderem chamar.
namespace CardputerOS {
void showMenu() {}
}

namespace {
// Mesma amostra (recortada, com volume) de
// https://query1.finance.yahoo.com/v8/finance/chart/BRK-A?range=5d&interval=1d
const char* CHART_JSON =
  "{\"chart\":{\"result\":[{\"meta\":{\"currency\":\"USD\",\"symbol\":\"BRK-A\","
  "\"regularMarketPrice\":841420.0,\"regularMarketChangePercent\":-0.395,"
  "\"fiftyTwoWeekHigh\":894950.0,\"fiftyTwoWeekLow\":698000.0,"
  "\"regularMarketDayHigh\":846165.56,\"regularMarketDayLow\":841489.9,"
  "\"regularMarketVolume\":41328814,"
  "\"longName\":\"Berkshire Hathaway Inc.\",\"shortName\":\"Berkshire Hathaway Inc.\"},"
  "\"timestamp\":[1,2,3,4,5],\"indicators\":{\"quote\":[{\"open\":[1,2,3,4,5],"
  "\"close\":[865565.0,866780.0,858317.0,844758.0,841420.0],\"volume\":[1,2,3,4,5],"
  "\"low\":[1,2,3,4,5],\"high\":[1,2,3,4,5]}],"
  "\"adjclose\":[{\"adjclose\":[865565.0,866780.0,858317.0,844758.0,841420.0]}]}}],"
  "\"error\":null}}";

const char* SEARCH_JSON =
  "{\"explains\":[],\"count\":1,\"quotes\":["
  "{\"exchange\":\"NYQ\",\"shortname\":\"Berkshire Hathaway\",\"symbol\":\"BRK-A\","
  "\"longname\":\"Berkshire Hathaway Inc.\"}"
  "],\"news\":[]}";

void sendKeys(const Keyboard_Class::KeysState& keys) {
  CardputerOS::Market::processMarketKeys(keys);
}

void typeAndEnter(const char* text) {
  Keyboard_Class::KeysState keys;
  for (const char* p = text; *p; ++p) {
    keys.word = {*p};
    sendKeys(keys);
    keys = {};
    sendKeys(keys); // solta a tecla, como um evento real de teclado
  }
  keys.enter = true;
  sendKeys(keys);
  keys = {};
  sendKeys(keys);
}

void setScript(const char* body) {
  fakeNetworkScript = FakeNetworkScript{};
  fakeNetworkScript.status = 200;
  fakeNetworkScript.body = body;
  fakeNetworkScript.bodyLength = std::strlen(body);
  fakeNetworkScript.reportedSize = static_cast<int>(fakeNetworkScript.bodyLength);
  fakeNetworkScript.staysConnectedForever = true;
}
}

int main() {
  using namespace CardputerOS;
  wifiStatus = WL_CONNECTED;

  Market::open();
  setScript(SEARCH_JSON);
  typeAndEnter("BRK-A");
  Market::update(); // aplica o resultado da pesquisa (tarefa ja terminou)
  assert(Market::phase == Market::Phase::Results);
  assert(Market::resultCount == 1);

  setScript(CHART_JSON);
  Keyboard_Class::KeysState keys;
  keys.enter = true;
  sendKeys(keys);
  keys = {};
  sendKeys(keys);
  Market::update(); // aplica a cotacao (tarefa ja terminou)
  assert(Market::phase == Market::Phase::Detail);
  assert(std::strcmp(Market::quote.symbol, "BRK-A") == 0);
  assert(std::fabs(Market::quote.volume - 41328814.0) < 1.0);
  assert(!Market::liveMode);

  // O volume aparece formatado de forma compacta no ecra.
  assert(M5Cardputer.Display.lines[94].find("Vol: 41.3M") != std::string::npos);

  // Ligar o modo automatico (L): o primeiro pedido acontece de imediato.
  const int callsBeforeLive = fakeNetworkCallCount;
  keys = {};
  keys.word = {'l'};
  sendKeys(keys);
  assert(Market::liveMode);
  assert(fakeNetworkCallCount == callsBeforeLive + 1); // startLiveFetch() chamou de imediato
  assert(M5Cardputer.Display.lines[32].find("AUTO") != std::string::npos);

  // Antes do intervalo passar, nao faz outro pedido.
  testMillis += 1000;
  Market::update();
  assert(fakeNetworkCallCount == callsBeforeLive + 1);

  // Passado o intervalo, atualiza sozinho.
  testMillis += Market::LIVE_REFRESH_INTERVAL_MS;
  Market::update();
  assert(fakeNetworkCallCount == callsBeforeLive + 2);
  assert(Market::phase == Market::Phase::Detail); // continua no mesmo ecra

  // Desligar o modo automatico impede novos pedidos, mesmo passado o tempo.
  keys = {};
  keys.word = {'l'};
  sendKeys(keys);
  assert(!Market::liveMode);
  const int callsAfterOff = fakeNetworkCallCount;
  testMillis += Market::LIVE_REFRESH_INTERVAL_MS * 2;
  Market::update();
  assert(fakeNetworkCallCount == callsAfterOff);

  // Atualizar manualmente (R) o mesmo simbolo nao desliga o modo automatico
  // se ja estiver ligado.
  keys = {};
  keys.word = {'l'};
  sendKeys(keys);
  assert(Market::liveMode);
  const int callsAfterSecondOn = fakeNetworkCallCount;
  keys = {};
  keys.word = {'r'};
  sendKeys(keys);
  assert(fakeNetworkCallCount == callsAfterSecondOn + 2); // cotacao + noticias (atualizacao manual)
  assert(Market::phase == Market::Phase::Loading);
  Market::update(); // aplica a atualizacao manual (tarefa ja terminou)
  assert(Market::phase == Market::Phase::Detail);
  assert(Market::liveMode); // atualizacao manual do mesmo simbolo preserva o modo automatico

  // Sair para a pesquisa desliga a app (close()); reabrir (open()) comeca
  // sempre com o modo automatico desligado.
  keys = {};
  keys.del = true;
  sendKeys(keys);
  assert(Market::phase == Market::Phase::SearchInput);
  Market::close();
  Market::open();
  assert(!Market::liveMode);
}
