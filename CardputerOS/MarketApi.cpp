#include "MarketApi.h"
#include "MemoryManager.h"
#include "DebugLog.h"
#include "MarketParser.h"
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#ifdef ARDUINO
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#endif

namespace CardputerOS {
namespace MarketApi {
namespace {
// Cotacao: a serie de 1 mes em JSON ocupa pouco; 24 KB falhavam no heap
// fragmentado (bloco livre de 24564 B), por isso o buffer e de 16 KB.
constexpr size_t MAX_BODY_BYTES = 16384;
constexpr uint32_t HTTP_TIMEOUT_MS = 8000;
constexpr const char* USER_AGENT = "Mozilla/5.0 (CardputerOS Mercado)";

// Buffer da resposta so durante o pedido. Eram buffers estaticos (48 KB no
// total) que ficavam sempre reservados; com o core Meshtastic essa memoria
// faz falta no arranque (a tabela de nos nao cabia e o ESP32 reiniciava).
struct BodyBuffer {
  // A reserva de Wi-Fi (36 KB) ocupa o bloco contiguo que o pedido precisa:
  // liberta-se durante o pedido e volta a criar-se depois (ver MemoryManager).
  explicit BodyBuffer(size_t bytes)
    : data(nullptr), size(0) {
    MemoryManager::releaseReserveForWifi();
    data = static_cast<char*>(std::malloc(bytes));
    size = data ? bytes : 0;
#ifdef ARDUINO
    if (!data) {
      CPOS_LOGW("mercado", "buffer de %u B falhou: maior bloco %u B, heap livre %u B",
                static_cast<unsigned>(bytes),
                static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)),
                static_cast<unsigned>(ESP.getFreeHeap()));
    }
#endif
  }
  ~BodyBuffer() {
    std::free(data);
    MemoryManager::reserveForWifi();
  }
  BodyBuffer(const BodyBuffer&) = delete;
  BodyBuffer& operator=(const BodyBuffer&) = delete;
  char* data;
  size_t size;
};

// Raiz publica "DigiCert Global Root G2", valida para query1.finance.yahoo.com
// e feeds.finance.yahoo.com (confirmado na cadeia de certificados dos dois
// servidores). Obtida diretamente do servidor, nao copiada de outro projeto.
#ifdef ARDUINO
const char MARKET_ROOT_CA[] =
  "-----BEGIN CERTIFICATE-----\n"
  "MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh\n"
  "MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3\n"
  "d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH\n"
  "MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT\n"
  "MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j\n"
  "b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG\n"
  "9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI\n"
  "2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx\n"
  "1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ\n"
  "q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz\n"
  "tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ\n"
  "vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP\n"
  "BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV\n"
  "5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY\n"
  "1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4\n"
  "NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG\n"
  "Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91\n"
  "8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe\n"
  "pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl\n"
  "MrY=\n"
  "-----END CERTIFICATE-----\n";
#endif
}

#ifdef ARDUINO
const char* digicertGlobalRootG2() { return MARKET_ROOT_CA; }
#else
const char* digicertGlobalRootG2() { return ""; }
#endif

const char* message(Error error) {
  switch (error) {
    case Error::None: return "";
    case Error::NoWifi: return "Sem Wi-Fi ligado.";
    case Error::RequestFailed: return "Nao foi possivel iniciar HTTPS.";
    case Error::HttpError: return "Falha HTTP.";
    case Error::TooLarge: return "Resposta maior do que o limite.";
    case Error::ParseFailed: return "Resposta invalida ou inesperada.";
    case Error::NoMemory: return "Sem memoria para o pedido.";
  }
  return "Erro desconhecido.";
}

void formatMessage(Error error, int httpStatus, char* out, size_t capacity) {
  if (!out || capacity == 0) return;
  if (error == Error::HttpError) {
    if (httpStatus < 0) {
      std::snprintf(out, capacity, "Falha de ligacao (codigo %d).", httpStatus);
    } else {
      std::snprintf(out, capacity, "Falha HTTP: %d", httpStatus);
    }
  } else {
    std::snprintf(out, capacity, "%s", message(error));
  }
}

size_t encodeQueryParam(const char* input, char* out, size_t capacity) {
  if (!out || capacity == 0) return 0;
  size_t written = 0;
  for (size_t i = 0; input && input[i] && written + 1 < capacity; ++i) {
    const unsigned char c = static_cast<unsigned char>(input[i]);
    const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                            (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~';
    if (unreserved) {
      out[written++] = static_cast<char>(c);
    } else if (c == ' ') {
      out[written++] = '+';
    } else if (written + 3 < capacity) {
      written += static_cast<size_t>(
        std::snprintf(out + written, capacity - written, "%%%02X", c));
    } else {
      break;
    }
  }
  out[written] = '\0';
  return written;
}

#ifdef ARDUINO
namespace {

// Pedido HTTPS simples: devolve o corpo em "body" (ate "capacity"-1 bytes)
// e o codigo HTTP em "status". Fecha sempre a ligacao antes de sair.
// allowPartial: em vez de recusar uma resposta maior do que o buffer, le o
// que couber (usado no RSS de noticias, onde os itens completos lidos chegam).
// Proxy LAN (tools/emulador/server.js): o Mercado pede aqui os dados do Yahoo
// em HTTP simples. O TLS no aparelho falhava por falta de memoria contigua
// (esp-sha: Failed to allocate buf memory); o proxy faz o HTTPS no PC.
#ifndef MARKET_PROXY_BASE
#define MARKET_PROXY_BASE "http://calatolo.sabemos.app"
#endif

Error httpsGetWith(HTTPClient& http, char* body, size_t capacity, int& status,
                   bool allowPartial);

// Converte https://host/... em <proxy>/sabemos/feed?u=<url codificado>.
bool marketProxyUrl(const char* url, char* out, size_t size) {
  if (std::strncmp(url, "https://", 8) != 0) return false;
  size_t used = std::snprintf(out, size, "%s/sabemos/feed?u=", MARKET_PROXY_BASE);
  for (const char* c = url; *c && used + 4 < size; ++c) {
    const unsigned char ch = static_cast<unsigned char>(*c);
    if (std::isalnum(ch) || ch == '-' || ch == '.' || ch == '_' || ch == '~') {
      out[used++] = static_cast<char>(ch);
    } else {
      used += std::snprintf(out + used, size - used, "%%%02X", ch);
    }
  }
  out[used] = '\0';
  return used + 1 < size;
}

Error httpsGet(const char* url, char* body, size_t capacity, int& status,
               bool allowPartial = false) {
  if (WiFi.status() != WL_CONNECTED) return Error::NoWifi;
  char proxied[600];
  HTTPClient http;
  if (marketProxyUrl(url, proxied, sizeof(proxied))) {
    // Sem TLS no aparelho: HTTP simples para o proxy.
    WiFiClient plain;
    if (!http.begin(plain, proxied)) return Error::RequestFailed;
    return httpsGetWith(http, body, capacity, status, allowPartial);
  }
  WiFiClientSecure client;
  client.setCACert(MARKET_ROOT_CA);
  client.setHandshakeTimeout(8);
  if (!http.begin(client, url)) return Error::RequestFailed;
  return httpsGetWith(http, body, capacity, status, allowPartial);
}

Error httpsGetWith(HTTPClient& http, char* body, size_t capacity, int& status,
                   bool allowPartial) {
  http.addHeader("User-Agent", USER_AGENT);
  http.addHeader("Accept", "application/json, application/rss+xml, application/xml, */*");
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  status = http.GET();
  if (status != HTTP_CODE_OK) {
    http.end();
    return Error::HttpError;
  }
  const int size = http.getSize();
  if (size > 0 && static_cast<size_t>(size) >= capacity && !allowPartial) {
    http.end();
    return Error::TooLarge;
  }
  WiFiClient* stream = http.getStreamPtr();
  size_t written = 0;
  const uint32_t deadline = millis() + HTTP_TIMEOUT_MS;
  // Quando o tamanho vem no cabecalho (Content-Length), paramos assim que o
  // corpo completo chegar. Sem isto, uma ligacao "keep-alive" (como a da
  // Yahoo Finance) nunca fecha sozinha, e o laco ficava a espera ate ao
  // tempo limite mesmo com a resposta inteira ja recebida, devolvendo um
  // erro apesar do pedido ter tido sucesso (HTTP 200).
  const bool knownSize = size >= 0;
  const size_t expected = knownSize ? static_cast<size_t>(size) : 0;
  while (http.connected() && written + 1 < capacity) {
    if (knownSize && written >= expected) break;
    const size_t available = stream->available();
    if (available) {
      const size_t toRead = std::min(available, capacity - 1 - written);
      const int got = stream->readBytes(body + written, toRead);
      if (got > 0) written += static_cast<size_t>(got);
    } else if (!http.connected()) {
      break;
    } else if (static_cast<int32_t>(millis() - deadline) > 0) {
      http.end();
      return Error::HttpError;
    } else {
      delay(5);
    }
  }
  body[written] = '\0';
  http.end();
  return Error::None;
}

}
#endif

Error search(const char* query, Market::SearchResult* out, size_t capacity, size_t& count,
            int& httpStatus) {
  count = 0;
  httpStatus = 0;
#ifndef ARDUINO
  (void)query; (void)out; (void)capacity;
  return Error::RequestFailed;
#else
  char encoded[96];
  encodeQueryParam(query, encoded, sizeof(encoded));
  char url[192];
  std::snprintf(url, sizeof(url),
                "https://query1.finance.yahoo.com/v1/finance/search?q=%s&quotesCount=%u&newsCount=0",
                encoded, static_cast<unsigned>(Market::MAX_SEARCH_RESULTS));
  BodyBuffer body(8192);
  if (!body.data) return Error::NoMemory;
  int status = 0;
  const Error error = httpsGet(url, body.data, body.size, status);
  httpStatus = status;
  if (error != Error::None) return error;
  count = MarketParser::parseSearchResults(body.data, out, capacity);
  return Error::None;
#endif
}

Error fetchQuote(const char* ticker, Market::Quote& out, int& httpStatus) {
  out = Market::Quote{};
  httpStatus = 0;
#ifndef ARDUINO
  (void)ticker;
  return Error::RequestFailed;
#else
  char encoded[32];
  encodeQueryParam(ticker, encoded, sizeof(encoded));
  char url[192];
  std::snprintf(url, sizeof(url),
                "https://query1.finance.yahoo.com/v8/finance/chart/%s?range=1mo&interval=1d",
                encoded);
  BodyBuffer body(MAX_BODY_BYTES);
  if (!body.data) return Error::NoMemory;
  int status = 0;
  const Error error = httpsGet(url, body.data, body.size, status);
  httpStatus = status;
  if (error != Error::None) return error;
  if (!MarketParser::parseChartQuote(body.data, out)) return Error::ParseFailed;
  return Error::None;
#endif
}

Error fetchNews(const char* ticker, Sabemos::SabemosItem* out, size_t capacity, size_t& count,
                int& httpStatus) {
  count = 0;
  httpStatus = 0;
#ifndef ARDUINO
  (void)ticker; (void)out; (void)capacity;
  return Error::RequestFailed;
#else
  char encoded[32];
  encodeQueryParam(ticker, encoded, sizeof(encoded));
  char url[160];
  std::snprintf(url, sizeof(url),
                "https://feeds.finance.yahoo.com/rss/2.0/headline?s=%s&region=US&lang=en-US",
                encoded);
  BodyBuffer body(16384);
  if (!body.data) return Error::NoMemory;
  int status = 0;
  const Error error = httpsGet(url, body.data, body.size, status, true);
  httpStatus = status;
  if (error != Error::None) return error;
  // Um feed cortado no limite do buffer termina num <item> incompleto, que o
  // parser ignora: ficam as noticias completas lidas ate ai.
  count = Sabemos::parseSabemosRss(body.data, out, capacity);
  return Error::None;
#endif
}

}
}
