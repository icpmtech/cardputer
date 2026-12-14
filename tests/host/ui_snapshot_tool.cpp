// Ferramenta de captura visual: conduz a app Mercado, atraves do simulador
// de rede (tests/host/market_network_fakes), por cenarios reais de uso e
// grava cada ecra como um JSON de comandos de desenho estruturados (ver
// TestDisplay::DrawOp em tests/host/fakes/M5Cardputer.h). O script Python
// scripts/Render-UiSnapshots.py converte esses JSON em imagens PNG, para
// revisao visual sem precisar do hardware.
//
// Uso: ui_snapshot_tool.exe <pasta-de-saida>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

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

namespace fs = std::filesystem;

// O "launcher" nao faz parte desta ferramenta; so precisamos de um alvo
// valido para o Fn+Backspace poder chamar.
namespace CardputerOS {
void showMenu() {}
}

namespace {

std::string jsonEscape(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (char c : text) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) continue;
        out += c;
    }
  }
  return out;
}

const char* opKindName(TestDisplay::DrawOp::Kind kind) {
  using Kind = TestDisplay::DrawOp::Kind;
  switch (kind) {
    case Kind::FillScreen: return "fillScreen";
    case Kind::Rect: return "rect";
    case Kind::RoundRect: return "roundRect";
    case Kind::Circle: return "circle";
    case Kind::Line: return "line";
    case Kind::Text: return "text";
  }
  return "unknown";
}

// Grava o ecra atual (M5Cardputer.Display) como JSON em <outDir>/<name>.json.
void capture(const fs::path& outDir, const char* name) {
  auto& display = M5Cardputer.Display;
  const fs::path path = outDir / (std::string(name) + ".json");
  std::ofstream file(path, std::ios::trunc);
  file << "{\n  \"name\": \"" << jsonEscape(name) << "\",\n";
  file << "  \"width\": " << display.width() << ",\n";
  file << "  \"height\": " << display.height() << ",\n";
  file << "  \"ops\": [\n";
  for (size_t i = 0; i < display.ops.size(); ++i) {
    const auto& op = display.ops[i];
    file << "    {\"kind\": \"" << opKindName(op.kind) << "\""
         << ", \"x\": " << op.x << ", \"y\": " << op.y
         << ", \"w\": " << op.width << ", \"h\": " << op.height
         << ", \"radius\": " << op.radius
         << ", \"x2\": " << op.x2 << ", \"y2\": " << op.y2
         << ", \"color\": " << op.color << ", \"bg\": " << op.bg
         << ", \"font\": " << op.font << ", \"size\": " << op.size
         << ", \"text\": \"" << jsonEscape(op.text) << "\"}";
    file << (i + 1 < display.ops.size() ? ",\n" : "\n");
  }
  file << "  ]\n}\n";
  std::printf("  gravado %s (%zu operacoes de desenho)\n", path.string().c_str(),
              display.ops.size());
}

void sendKeys(const Keyboard_Class::KeysState& keys) {
  CardputerOS::Market::processMarketKeys(keys);
}

void typeAndEnter(const char* text, bool pressEnter = true) {
  Keyboard_Class::KeysState keys;
  for (const char* p = text; *p; ++p) {
    keys.word = {*p};
    sendKeys(keys);
    keys = {};
    sendKeys(keys); // solta a tecla, como um evento real de teclado
  }
  if (pressEnter) {
    keys.enter = true;
    sendKeys(keys);
    keys = {};
    sendKeys(keys);
  }
}

void tapKey(char character) {
  Keyboard_Class::KeysState keys;
  keys.word = {character};
  sendKeys(keys);
  keys = {};
  sendKeys(keys);
}

void setScript(const char* body, int status = 200) {
  fakeNetworkScript = FakeNetworkScript{};
  fakeNetworkScript.status = status;
  fakeNetworkScript.body = body;
  fakeNetworkScript.bodyLength = std::strlen(body);
  fakeNetworkScript.reportedSize = static_cast<int>(fakeNetworkScript.bodyLength);
  fakeNetworkScript.staysConnectedForever = true;
}

// Amostras recortadas da Yahoo Finance (mesmo formato validado em
// market_api_device_test.cpp e market_live_device_test.cpp).
const char* SEARCH_THREE_RESULTS =
  "{\"explains\":[],\"count\":3,\"quotes\":["
  "{\"exchange\":\"NMS\",\"shortname\":\"Apple Inc.\",\"symbol\":\"AAPL\",\"longname\":\"Apple Inc.\"},"
  "{\"exchange\":\"NMS\",\"shortname\":\"Microsoft Corp.\",\"symbol\":\"MSFT\",\"longname\":\"Microsoft Corporation\"},"
  "{\"exchange\":\"NMS\",\"shortname\":\"Alphabet Inc.\",\"symbol\":\"GOOGL\",\"longname\":\"Alphabet Inc.\"}"
  "],\"news\":[]}";

const char* SEARCH_NO_RESULTS = "{\"explains\":[],\"count\":0,\"quotes\":[],\"news\":[]}";

const char* CHART_UP =
  "{\"chart\":{\"result\":[{\"meta\":{\"currency\":\"USD\",\"symbol\":\"AAPL\","
  "\"regularMarketPrice\":227.63,\"regularMarketChangePercent\":1.84,"
  "\"fiftyTwoWeekHigh\":260.10,\"fiftyTwoWeekLow\":164.08,"
  "\"regularMarketDayHigh\":228.20,\"regularMarketDayLow\":223.95,"
  "\"regularMarketVolume\":52184300,"
  "\"longName\":\"Apple Inc.\",\"shortName\":\"Apple Inc.\"},"
  "\"timestamp\":[1,2,3,4,5],\"indicators\":{\"quote\":[{\"open\":[1,2,3,4,5],"
  "\"close\":[218.3,220.1,223.8,225.4,227.63],\"volume\":[1,2,3,4,5],"
  "\"low\":[1,2,3,4,5],\"high\":[1,2,3,4,5]}],"
  "\"adjclose\":[{\"adjclose\":[218.3,220.1,223.8,225.4,227.63]}]}}],\"error\":null}}";

const char* CHART_DOWN =
  "{\"chart\":{\"result\":[{\"meta\":{\"currency\":\"USD\",\"symbol\":\"MSFT\","
  "\"regularMarketPrice\":398.12,\"regularMarketChangePercent\":-2.37,"
  "\"fiftyTwoWeekHigh\":468.35,\"fiftyTwoWeekLow\":385.58,"
  "\"regularMarketDayHigh\":407.90,\"regularMarketDayLow\":396.40,"
  "\"regularMarketVolume\":23541200,"
  "\"longName\":\"Microsoft Corporation\",\"shortName\":\"Microsoft Corp.\"},"
  "\"timestamp\":[1,2,3,4,5],\"indicators\":{\"quote\":[{\"open\":[1,2,3,4,5],"
  "\"close\":[419.5,414.2,408.9,402.1,398.12],\"volume\":[1,2,3,4,5],"
  "\"low\":[1,2,3,4,5],\"high\":[1,2,3,4,5]}],"
  "\"adjclose\":[{\"adjclose\":[419.5,414.2,408.9,402.1,398.12]}]}}],\"error\":null}}";

}  // namespace

int main(int argc, char** argv) {
  using namespace CardputerOS;
  const fs::path outDir = argc > 1 ? fs::path(argv[1]) : fs::path(".pio/ui-snapshots/json");
  fs::create_directories(outDir);
  std::printf("Capturas de ecra da app Mercado em: %s\n", outDir.string().c_str());

  wifiStatus = WL_CONNECTED;

  // 1) Ecra inicial de pesquisa, vazio.
  Market::open();
  capture(outDir, "01-pesquisa-vazia");

  // 2) Texto escrito, antes de pesquisar.
  typeAndEnter("AAPL", /*pressEnter=*/false);
  capture(outDir, "02-pesquisa-texto");

  // 3) Varios resultados de pesquisa.
  setScript(SEARCH_THREE_RESULTS);
  Keyboard_Class::KeysState enterKey;
  enterKey.enter = true;
  sendKeys(enterKey);
  sendKeys({});
  Market::update(); // aplica o resultado (a tarefa ja terminou)
  assert(Market::phase == Market::Phase::Results);
  assert(Market::resultCount == 3);
  CardputerOS::Market::handleDirection(CardputerOS::Direction::Down); // seleciona o segundo resultado (MSFT), como a seta para baixo faria
  capture(outDir, "03-resultados");

  // 4) Pesquisa sem resultados.
  Market::close();
  Market::open();
  setScript(SEARCH_NO_RESULTS);
  typeAndEnter("ZZZINEXISTENTE");
  Market::update();
  assert(Market::phase == Market::Phase::Results);
  assert(Market::resultCount == 0);
  capture(outDir, "04-resultados-vazio");

  // 5) Detalhe com subida (verde) e volume formatado: valida a correcao do
  // bug "HTTP 200" (keep-alive) e do ecra preto (pilha das tarefas).
  Market::close();
  Market::open();
  setScript(SEARCH_THREE_RESULTS);
  typeAndEnter("AAPL");
  Market::update();
  setScript(CHART_UP);
  sendKeys(enterKey); // escolhe o 1o resultado (AAPL)
  sendKeys({});
  Market::update();
  assert(Market::phase == Market::Phase::Detail);
  assert(!Market::quoteFromCache);
  capture(outDir, "05-detalhe-subida");

  // 6) Detalhe com descida (vermelho).
  setScript(CHART_DOWN);
  Market::startDetail("MSFT");
  Market::update();
  assert(Market::phase == Market::Phase::Detail);
  capture(outDir, "06-detalhe-descida");

  // 7) Lista de noticias: a tarefa de detalhe volta a ler o mesmo guiao
  // para noticias (RSS nao corresponde, fica vazio); injetamos amostras
  // reais para mostrar o ecra tal como fica com noticias validas.
  Market::newsCount = 3;
  std::snprintf(Market::news[0].title, sizeof(Market::news[0].title),
                "%s", "Microsoft anuncia resultados trimestrais acima do esperado");
  std::snprintf(Market::news[1].title, sizeof(Market::news[1].title),
                "%s", "Analistas reveem alvo de preco apos anuncio de IA");
  std::snprintf(Market::news[2].title, sizeof(Market::news[2].title),
                "%s", "Azure cresce dois digitos no ultimo trimestre");
  std::snprintf(Market::news[1].description, sizeof(Market::news[1].description), "%s",
                "Varias casas de investimento subiram o preco-alvo da accao depois de a "
                "empresa ter apresentado novas funcionalidades de IA no Office e no Azure. "
                "O consenso aponta agora para uma valorizacao de cerca de 12% nos proximos "
                "doze meses, com risco ligado aos custos dos centros de dados.");
  std::snprintf(Market::news[1].author, sizeof(Market::news[1].author), "%s", "Reuters");
  tapKey('n');
  assert(Market::showNews);
  capture(outDir, "07-detalhe-noticias");
  // 7b) Seta para baixo escolhe a segunda noticia; ENTER abre o artigo.
  CardputerOS::Market::handleDirection(CardputerOS::Direction::Down);
  capture(outDir, "07b-noticias-selecao");
  sendKeys(enterKey);
  sendKeys({});
  assert(Market::newsArticleOpen);
  capture(outDir, "07c-noticia-artigo");
  CardputerOS::Market::handleDirection(CardputerOS::Direction::Down);
  capture(outDir, "07d-noticia-artigo-rolado");
  Keyboard_Class::KeysState backKey;
  backKey.del = true;
  sendKeys(backKey); // artigo -> lista
  sendKeys({});
  sendKeys(backKey); // lista -> cotacao
  sendKeys({});
  assert(!Market::showNews);

  // 8) Modo "ao vivo" ligado: mostra o indicador "AUTO Xs".
  tapKey('l');
  assert(Market::liveMode);
  capture(outDir, "08-detalhe-ao-vivo");
  tapKey('l');

  // 8b) Alertas de preco (MSFT a 398.12): alvo abaixo e alvo acima do preco.
  SD.present = true;
  tapKey('a');
  assert(Market::phase == Market::Phase::AlertInput);
  typeAndEnter("390", /*pressEnter=*/false);
  capture(outDir, "08b-alerta-entrada");
  typeAndEnter("");
  typeAndEnter("400.5", /*pressEnter=*/false);
  capture(outDir, "08c-alerta-acima");
  typeAndEnter("");
  capture(outDir, "08d-alerta-guardado");
  sendKeys(backKey); // campo vazio: volta a cotacao
  sendKeys({});
  assert(Market::phase == Market::Phase::Detail);
  capture(outDir, "08e-detalhe-com-alertas");
  // 8f) Nova cotacao acima do alvo: o alerta dispara (aviso no ecra + som).
  std::string above(CHART_DOWN);
  for (size_t at = above.find("398.12"); at != std::string::npos; at = above.find("398.12")) {
    above.replace(at, 6, "401.20");
  }
  setScript(above.c_str());
  Market::startDetail("MSFT");
  Market::update();
  assert(Market::phase == Market::Phase::Detail);
  assert(std::strstr(Market::alertBanner, "ALERTA MSFT") != nullptr);
  capture(outDir, "08f-alerta-disparado");
  SD.present = false;

  // 9) Sem Wi-Fi.
  Market::close();
  Market::open();
  wifiStatus = 0;
  typeAndEnter("AAPL");
  assert(Market::phase == Market::Phase::NoWifi);
  capture(outDir, "09-sem-wifi");
  wifiStatus = WL_CONNECTED;

  // 10) Erro real da rede (por exemplo, simbolo nao encontrado), sem cache.
  Market::close();
  Market::open();
  setScript("", 404);
  typeAndEnter("INVALIDO");
  Market::update();
  assert(Market::phase == Market::Phase::Error);
  capture(outDir, "10-erro");

  std::printf("Concluido: %d pedidos de rede simulados ao todo.\n", fakeNetworkCallCount);
  return 0;
}
