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

inline const CannedResponse& pickResponse(const std::string& url) {
  const std::string lowerUrl = toLower(url);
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
  int readBytes(char* dst, size_t count) {
    const size_t toCopy = std::min(count, response->body.size() - position);
    std::memcpy(dst, response->body.data() + position, toCopy);
    position += toCopy;
    return static_cast<int>(toCopy);
  }
};

class HTTPClient {
 public:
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
