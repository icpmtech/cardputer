#pragma once

// Simulador de rede do emulador interativo: sem WiFiClientSecure real nem
// ligacao a Internet, escolhe uma resposta "enlatada" consoante o pedido
// (endereco completo), para varios simbolos e o feed do Sabemos
// responderem de forma realista e consistente, sem depender de uma rede
// real disponivel neste ambiente.
#include <Arduino.h>
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include "../tempo_fixtures.h"

constexpr int HTTP_CODE_OK = 200;
enum followRedirects_t {
  HTTPC_DISABLE_FOLLOW_REDIRECTS,
  HTTPC_STRICT_FOLLOW_REDIRECTS,
  HTTPC_FORCE_FOLLOW_REDIRECTS
};

struct WiFiClientSecure;

struct CannedResponse {
  int status = 200;
  std::string body;
};

inline int fakeNetworkCallCount = 0;
inline std::string lastRequestedUrl;

namespace EmulatorData {

inline std::string toLower(const std::string& text) {
  std::string out = text;
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

// Amostras recortadas (mesmo formato validado em market_api_device_test.cpp)
// para quatro simbolos conhecidos, de modo a que o emulador responda de
// forma realista sem precisar de Internet.
inline const CannedResponse CHART_AAPL{200,
  "{\"chart\":{\"result\":[{\"meta\":{\"currency\":\"USD\",\"symbol\":\"AAPL\","
  "\"regularMarketPrice\":227.63,\"regularMarketChangePercent\":1.84,"
  "\"fiftyTwoWeekHigh\":260.10,\"fiftyTwoWeekLow\":164.08,"
  "\"regularMarketDayHigh\":228.20,\"regularMarketDayLow\":223.95,"
  "\"regularMarketVolume\":52184300,"
  "\"longName\":\"Apple Inc.\",\"shortName\":\"Apple Inc.\"},"
  "\"timestamp\":[1,2,3,4,5],\"indicators\":{\"quote\":[{\"open\":[1,2,3,4,5],"
  "\"close\":[218.3,220.1,223.8,225.4,227.63],\"volume\":[1,2,3,4,5],"
  "\"low\":[1,2,3,4,5],\"high\":[1,2,3,4,5]}],"
  "\"adjclose\":[{\"adjclose\":[218.3,220.1,223.8,225.4,227.63]}]}}],\"error\":null}}"};

inline const CannedResponse CHART_MSFT{200,
  "{\"chart\":{\"result\":[{\"meta\":{\"currency\":\"USD\",\"symbol\":\"MSFT\","
  "\"regularMarketPrice\":398.12,\"regularMarketChangePercent\":-2.37,"
  "\"fiftyTwoWeekHigh\":468.35,\"fiftyTwoWeekLow\":385.58,"
  "\"regularMarketDayHigh\":407.90,\"regularMarketDayLow\":396.40,"
  "\"regularMarketVolume\":23541200,"
  "\"longName\":\"Microsoft Corporation\",\"shortName\":\"Microsoft Corp.\"},"
  "\"timestamp\":[1,2,3,4,5],\"indicators\":{\"quote\":[{\"open\":[1,2,3,4,5],"
  "\"close\":[419.5,414.2,408.9,402.1,398.12],\"volume\":[1,2,3,4,5],"
  "\"low\":[1,2,3,4,5],\"high\":[1,2,3,4,5]}],"
  "\"adjclose\":[{\"adjclose\":[419.5,414.2,408.9,402.1,398.12]}]}}],\"error\":null}}"};

inline const CannedResponse CHART_GOOGL{200,
  "{\"chart\":{\"result\":[{\"meta\":{\"currency\":\"USD\",\"symbol\":\"GOOGL\","
  "\"regularMarketPrice\":176.84,\"regularMarketChangePercent\":0.62,"
  "\"fiftyTwoWeekHigh\":201.42,\"fiftyTwoWeekLow\":130.67,"
  "\"regularMarketDayHigh\":177.90,\"regularMarketDayLow\":174.80,"
  "\"regularMarketVolume\":31029800,"
  "\"longName\":\"Alphabet Inc.\",\"shortName\":\"Alphabet Inc.\"},"
  "\"timestamp\":[1,2,3,4,5],\"indicators\":{\"quote\":[{\"open\":[1,2,3,4,5],"
  "\"close\":[171.2,173.0,174.6,175.9,176.84],\"volume\":[1,2,3,4,5],"
  "\"low\":[1,2,3,4,5],\"high\":[1,2,3,4,5]}],"
  "\"adjclose\":[{\"adjclose\":[171.2,173.0,174.6,175.9,176.84]}]}}],\"error\":null}}"};

inline const CannedResponse CHART_BRKA{200,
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
  "\"error\":null}}"};

inline const CannedResponse SEARCH_AAPL{200,
  "{\"explains\":[],\"count\":1,\"quotes\":["
  "{\"exchange\":\"NMS\",\"shortname\":\"Apple Inc.\",\"symbol\":\"AAPL\",\"longname\":\"Apple Inc.\"}"
  "],\"news\":[]}"};
inline const CannedResponse SEARCH_MSFT{200,
  "{\"explains\":[],\"count\":1,\"quotes\":["
  "{\"exchange\":\"NMS\",\"shortname\":\"Microsoft Corp.\",\"symbol\":\"MSFT\",\"longname\":\"Microsoft Corporation\"}"
  "],\"news\":[]}"};
inline const CannedResponse SEARCH_GOOGL{200,
  "{\"explains\":[],\"count\":1,\"quotes\":["
  "{\"exchange\":\"NMS\",\"shortname\":\"Alphabet Inc.\",\"symbol\":\"GOOGL\",\"longname\":\"Alphabet Inc.\"}"
  "],\"news\":[]}"};
inline const CannedResponse SEARCH_BRKA{200,
  "{\"explains\":[],\"count\":1,\"quotes\":["
  "{\"exchange\":\"NYQ\",\"shortname\":\"Berkshire Hathaway\",\"symbol\":\"BRK-A\","
  "\"longname\":\"Berkshire Hathaway Inc.\"}"
  "],\"news\":[]}"};
inline const CannedResponse SEARCH_EMPTY{200, "{\"explains\":[],\"count\":0,\"quotes\":[],\"news\":[]}"};

inline const CannedResponse NEWS_AAPL{200,
  "<?xml version=\"1.0\"?><rss><channel>"
  "<item><title>Apple anuncia nova atualizacao de software</title>"
  "<description>Resumo</description></item>"
  "<item><title>Vendas do iPhone superam expectativas no trimestre</title>"
  "<description>Resumo</description></item>"
  "<item><title>Analistas reveem alvo de preco da Apple em alta</title>"
  "<description>Resumo</description></item>"
  "</channel></rss>"};
inline const CannedResponse NEWS_MSFT{200,
  "<?xml version=\"1.0\"?><rss><channel>"
  "<item><title>Microsoft anuncia resultados trimestrais acima do esperado</title>"
  "<description>Resumo</description></item>"
  "<item><title>Azure cresce dois digitos no ultimo trimestre</title>"
  "<description>Resumo</description></item>"
  "</channel></rss>"};
inline const CannedResponse NEWS_GOOGL{200,
  "<?xml version=\"1.0\"?><rss><channel>"
  "<item><title>Alphabet investe mais em infraestrutura de IA</title>"
  "<description>Resumo</description></item>"
  "</channel></rss>"};
inline const CannedResponse NEWS_BRKA{200,
  "<?xml version=\"1.0\"?><rss><channel>"
  "<item><title>Berkshire reporta resultados trimestrais</title>"
  "<description>Resumo</description></item>"
  "</channel></rss>"};
inline const CannedResponse NEWS_EMPTY{200, "<?xml version=\"1.0\"?><rss><channel></channel></rss>"};

inline const CannedResponse SABEMOS_FEED{200,
  "<?xml version=\"1.0\"?><rss><channel>"
  "<item><title>Emulador Cardputer OS: galeria de testes publicada</title>"
  "<description>Resumo</description></item>"
  "<item><title>App Mercado ganha modo de cotacao ao vivo</title>"
  "<description>Resumo</description></item>"
  "<item><title>Bug do HTTP 200 com ligacao persistente foi corrigido</title>"
  "<description>Resumo</description></item>"
  "</channel></rss>"};

inline const CannedResponse NOT_FOUND{404, ""};

inline const CannedResponse& pickChart(const std::string& lowerUrl) {
  if (lowerUrl.find("/chart/aapl") != std::string::npos) return CHART_AAPL;
  if (lowerUrl.find("/chart/msft") != std::string::npos) return CHART_MSFT;
  if (lowerUrl.find("/chart/googl") != std::string::npos) return CHART_GOOGL;
  if (lowerUrl.find("/chart/brk-a") != std::string::npos) return CHART_BRKA;
  return NOT_FOUND;
}

inline const CannedResponse& pickSearch(const std::string& lowerUrl) {
  if (lowerUrl.find("apple") != std::string::npos || lowerUrl.find("aapl") != std::string::npos)
    return SEARCH_AAPL;
  if (lowerUrl.find("microsoft") != std::string::npos || lowerUrl.find("msft") != std::string::npos)
    return SEARCH_MSFT;
  if (lowerUrl.find("google") != std::string::npos || lowerUrl.find("alphabet") != std::string::npos ||
      lowerUrl.find("googl") != std::string::npos)
    return SEARCH_GOOGL;
  if (lowerUrl.find("berkshire") != std::string::npos || lowerUrl.find("brk") != std::string::npos)
    return SEARCH_BRKA;
  return SEARCH_EMPTY;
}

inline const CannedResponse& pickNews(const std::string& lowerUrl) {
  if (lowerUrl.find("s=aapl") != std::string::npos) return NEWS_AAPL;
  if (lowerUrl.find("s=msft") != std::string::npos) return NEWS_MSFT;
  if (lowerUrl.find("s=googl") != std::string::npos) return NEWS_GOOGL;
  if (lowerUrl.find("s=brk-a") != std::string::npos) return NEWS_BRKA;
  return NEWS_EMPTY;
}

// App Apps: catalogo M5Burner recortado (mesmo formato da API real, campos
// que o leitor usa e alguns que ignora) e imagens de firmware geradas.
inline const CannedResponse M5BURNER_CATALOG{200,
  "[{\"_id\":\"a1\",\"name\":\"M5Launcher Cardputer & ADV\",\"description\":\"Launcher\","
  "\"category\":\"cardputer\",\"tags\":[],\"author\":\"bmorcelli\",\"download\":128210,"
  "\"versions\":[{\"version\":\"2.9.1\",\"file\":\"launcher.bin\",\"published\":true}]},"
  "{\"name\":\"Bruce for Cardputer & ADV\",\"category\":\"cardputer\",\"author\":\"owner\","
  "\"download\":119181,\"versions\":[{\"version\":\"1.16.1\",\"file\":\"bruce.bin\","
  "\"published\":true,\"change_log\":\"{x}\"}]},"
  "{\"name\":\"Outro aparelho\",\"category\":\"stickc\",\"author\":\"x\",\"download\":999999,"
  "\"versions\":[{\"version\":\"1\",\"file\":\"x.bin\",\"published\":true}]},"
  "{\"name\":\"UIFlow2.0\",\"category\":\"cardputer\",\"author\":\"M5Stack\",\"download\":48309,"
  "\"versions\":[{\"version\":\"v2.5.5\",\"file\":\"uiflow.bin\",\"published\":true}]},"
  "{\"name\":\"Doom for Cardputer\",\"category\":\"cardputer\",\"author\":\"romalik\","
  "\"download\":39228,\"versions\":[{\"version\":\"0.1\",\"file\":\"doom.bin\",\"published\":true}]},"
  "{\"name\":\"Cardputer-Adv User Demo\",\"category\":\"cardputer\",\"author\":\"M5Stack\","
  "\"download\":24890,\"versions\":[{\"version\":\"v0.3\",\"file\":\"demo.bin\",\"published\":true}]}]"};

inline void putLe32(std::string& image, size_t at, uint32_t value) {
  for (int i = 0; i < 4; ++i) image[at + i] = static_cast<char>(value >> (8 * i));
}

// Imagem completa (bootloader + tabela + app ESP32-S3 em 0x10000) com uma
// app de `appBytes` bytes, como as do CDN do M5Burner.
inline std::string mergedFirmware(const char* project, const char* version, uint32_t appBytes) {
  std::string image(0x10000, static_cast<char>(0xFF));
  image[0] = static_cast<char>(0xE9);
  image[0x8000] = static_cast<char>(0xAA);
  image[0x8001] = 0x50;
  image[0x8002] = 0;
  image[0x8003] = 0;
  putLe32(image, 0x8004, 0x10000);
  putLe32(image, 0x8008, 0x600000);
  std::string app(24, '\0');
  app[0] = static_cast<char>(0xE9);
  app[1] = 1;
  app[12] = 9;
  app[23] = 1;
  const uint32_t segment = appBytes > 128 ? appBytes - 80 : 64;
  app.resize(24 + 8 + segment, 'a');
  putLe32(app, 24, 0x3C000020);
  putLe32(app, 28, segment);
  std::memset(&app[32], 0, 80);
  putLe32(app, 32, 0xABCD5432);
  std::memcpy(&app[32 + 16], version, std::strlen(version));
  std::memcpy(&app[32 + 48], project, std::strlen(project));
  const size_t end = (app.size() + 1 + 15) & ~static_cast<size_t>(15);
  app.resize(end + 32, 'h');
  return image + app;
}

inline const CannedResponse& pickFirmware(const std::string& lowerUrl) {
  // A app do Bruce real tem ~4,3 MB: nao cabe na particao ota_1 (3,2 MB).
  static const CannedResponse BRUCE{200, mergedFirmware("bruce", "1.16.1", 4498720)};
  static const CannedResponse DEMO{200, mergedFirmware("cardputer-adv", "v0.3", 2624944)};
  static const CannedResponse SMALL{200, mergedFirmware("app", "1.0", 300000)};
  if (lowerUrl.find("/bruce.bin") != std::string::npos) return BRUCE;
  if (lowerUrl.find("/demo.bin") != std::string::npos) return DEMO;
  if (lowerUrl.find("/x.bin") != std::string::npos) return NOT_FOUND;
  return SMALL;
}

// Respostas reais do IPMA (tests/host/tempo_fixtures.h): a mesma previsao
// para todos os locais e a lista completa de avisos.
inline const CannedResponse IPMA_PREVISAO{200, IPMA_PREVISAO_LISBOA};
inline const CannedResponse IPMA_AVISOS_RESPONSE{200, IPMA_AVISOS};

inline const CannedResponse& pickResponse(const std::string& url) {
  const std::string lowerUrl = toLower(url);
  if (lowerUrl.find("api.ipma.pt/open-data/forecast/meteorology/cities/daily/") != std::string::npos)
    return IPMA_PREVISAO;
  if (lowerUrl.find("api.ipma.pt/open-data/forecast/warnings/warnings_www.json") != std::string::npos)
    return IPMA_AVISOS_RESPONSE;
  if (lowerUrl.find("m5burner-api.m5stack.com/api/firmware") != std::string::npos)
    return M5BURNER_CATALOG;
  if (lowerUrl.find("m5burner-cdn.m5stack.com/firmware/") != std::string::npos)
    return pickFirmware(lowerUrl);
  if (lowerUrl.find("/finance/search") != std::string::npos) return pickSearch(lowerUrl);
  if (lowerUrl.find("/finance/chart/") != std::string::npos) return pickChart(lowerUrl);
  if (lowerUrl.find("/rss/2.0/headline") != std::string::npos) return pickNews(lowerUrl);
  if (lowerUrl.find("sabemos.app/rss.xml") != std::string::npos) return SABEMOS_FEED;
  return NOT_FOUND;
}

}  // namespace EmulatorData

struct WiFiClient {
  const CannedResponse* response = &EmulatorData::NOT_FOUND;
  size_t position = 0;
  size_t available() {
    return response->body.size() > position ? response->body.size() - position : 0;
  }
  int read(uint8_t* dst, size_t count) { return readBytes(reinterpret_cast<char*>(dst), count); }
  bool connected() const { return position < response->body.size(); }
  int readBytes(char* dst, size_t count) {
    const size_t toCopy = std::min(count, response->body.size() - position);
    std::memcpy(dst, response->body.data() + position, toCopy);
    position += toCopy;
    return static_cast<int>(toCopy);
  }
};

class HTTPClient {
 public:
  bool begin(WiFiClient&, const char* url) {
    ++fakeNetworkCallCount;
    lastRequestedUrl = url ? url : "";
    selected_ = &EmulatorData::pickResponse(lastRequestedUrl);
    stream_ = WiFiClient{};
    stream_.response = selected_;
    return true;
  }
  bool begin(WiFiClientSecure&, const char* url) {
    ++fakeNetworkCallCount;
    lastRequestedUrl = url ? url : "";
    selected_ = &EmulatorData::pickResponse(lastRequestedUrl);
    stream_ = WiFiClient{};
    stream_.response = selected_;
    return true;
  }
  void addHeader(const char*, const char*) {}
  void setFollowRedirects(followRedirects_t) {}
  void setTimeout(uint32_t) {}
  void useHTTP10(bool) {}
  void setUserAgent(const char*) {}
  int GET() { return selected_->status; }
  int getSize() { return static_cast<int>(selected_->body.size()); }
  static String errorToString(int code) { return String(code == -1 ? "connection refused" : "erro HTTP"); }
  String getString() { return String(selected_->body.c_str()); }
  WiFiClient* getStreamPtr() { return &stream_; }
  bool connected() { return stream_.position < stream_.response->body.size(); }
  void end() {}

 private:
  const CannedResponse* selected_ = &EmulatorData::NOT_FOUND;
  WiFiClient stream_;
};
