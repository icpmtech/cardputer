#include "Pesquisa.h"
#include "Sabemos.h"
#ifdef ARDUINO
#include <SD.h>
#include <time.h>
#include "SdBus.h"
#endif

#include <algorithm>
#include <cctype>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#ifdef ARDUINO
#include "Ui.h"
#include <HTTPClient.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#endif

namespace CardputerOS {
namespace Pesquisa {

namespace {

constexpr size_t QUERY_CAPACITY = 64;

bool isContinuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

// Um codepoint Unicode reduzido a ASCII: acentos ficam com a letra base e a
// pontuacao tipografica com o simbolo simples. O ecra e o HTML so usam ASCII.
char foldCodepoint(uint32_t cp) {
  if (cp < 0x80) return static_cast<char>(cp);
  switch (cp) {
    case 0xC0: case 0xC1: case 0xC2: case 0xC3: case 0xC4: case 0xC5: return 'A';
    case 0xC7: return 'C';
    case 0xC8: case 0xC9: case 0xCA: case 0xCB: return 'E';
    case 0xCC: case 0xCD: case 0xCE: case 0xCF: return 'I';
    case 0xD1: return 'N';
    case 0xD2: case 0xD3: case 0xD4: case 0xD5: case 0xD6: case 0xD8: return 'O';
    case 0xD9: case 0xDA: case 0xDB: case 0xDC: return 'U';
    case 0xDD: return 'Y';
    case 0xE0: case 0xE1: case 0xE2: case 0xE3: case 0xE4: case 0xE5: return 'a';
    case 0xE7: return 'c';
    case 0xE8: case 0xE9: case 0xEA: case 0xEB: return 'e';
    case 0xEC: case 0xED: case 0xEE: case 0xEF: return 'i';
    case 0xF1: return 'n';
    case 0xF2: case 0xF3: case 0xF4: case 0xF5: case 0xF6: case 0xF8: return 'o';
    case 0xF9: case 0xFA: case 0xFB: case 0xFC: return 'u';
    case 0xFD: case 0xFF: return 'y';
    case 0xA0: return ' ';
    case 0x2018: case 0x2019: return '\'';
    case 0x201C: case 0x201D: return '"';
    case 0x2013: case 0x2014: return '-';
    case 0x2026: return '.';
    default: return '?';
  }
}

// Le um codepoint UTF-8 e avanca p. Bytes invalidos dao '?'.
uint32_t nextCodepoint(const char*& p) {
  const unsigned char b = static_cast<unsigned char>(*p);
  if (b < 0x80) {
    ++p;
    return b;
  }
  if ((b & 0xE0) == 0xC0 && isContinuation(p[1])) {
    const uint32_t cp = (static_cast<uint32_t>(b & 0x1F) << 6) |
                        (static_cast<unsigned char>(p[1]) & 0x3F);
    p += 2;
    return cp;
  }
  if ((b & 0xF0) == 0xE0 && isContinuation(p[1]) && isContinuation(p[2])) {
    const uint32_t cp = (static_cast<uint32_t>(b & 0x0F) << 12) |
                        ((static_cast<unsigned char>(p[1]) & 0x3F) << 6) |
                        (static_cast<unsigned char>(p[2]) & 0x3F);
    p += 3;
    return cp;
  }
  if ((b & 0xF8) == 0xF0 && isContinuation(p[1]) && isContinuation(p[2]) &&
      isContinuation(p[3])) {
    p += 4;
    return '?';
  }
  ++p;
  return '?';
}

// Copia src para out em ASCII, com espacos simples e sem espacos nas pontas.
void foldText(const char* src, char* out, size_t capacity) {
  size_t length = 0;
  out[0] = '\0';
  if (!src || capacity == 0) return;
  const char* p = src;
  while (*p) {
    char c = foldCodepoint(nextCodepoint(p));
    if (c < 0x20) c = ' ';
    if (c == ' ' && (length == 0 || out[length - 1] == ' ')) continue;
    if (length + 1 < capacity) out[length++] = c;
  }
  if (length && out[length - 1] == ' ') --length;
  out[length] = '\0';
}

void lowerAscii(char* text) {
  for (char* p = text; *p; ++p) {
    if (*p >= 'A' && *p <= 'Z') *p = static_cast<char>(*p - 'A' + 'a');
  }
}

// true se todas as palavras de words (separadas por espacos) estao em text.
bool allWordsIn(const char* text, const char* words) {
  char word[QUERY_CAPACITY];
  const char* p = words;
  while (*p) {
    while (*p == ' ') ++p;
    if (!*p) break;
    size_t length = 0;
    while (*p && *p != ' ') {
      if (length + 1 < sizeof(word)) word[length++] = *p;
      ++p;
    }
    word[length] = '\0';
    if (!std::strstr(text, word)) return false;
  }
  return true;
}

// Escrita limitada a capacity (sempre terminada em '\0').
struct Writer {
  char* out;
  size_t capacity;
  size_t length;

  void raw(const char* text) {
    while (*text && length + 1 < capacity) out[length++] = *text++;
    out[length] = '\0';
  }
  void escaped(const char* text) {
    for (const char* p = text; *p; ++p) {
      switch (*p) {
        case '<': raw("&lt;"); break;
        case '>': raw("&gt;"); break;
        case '&': raw("&amp;"); break;
        case '"': raw("&quot;"); break;
        case '\'': raw("&#39;"); break;
        default: {
          const char one[2] = {*p, '\0'};
          raw(one);
          break;
        }
      }
    }
  }
};

}  // namespace

size_t collectHits(const char* feedName, const Sabemos::SabemosItem* items,
                   size_t itemCount, const char* query, Hit* hits, size_t hitCount,
                   size_t hitCapacity) {
  if (!items || !query || !hits) return hitCount;
  char words[QUERY_CAPACITY];
  foldText(query, words, sizeof(words));
  lowerAscii(words);
  if (!words[0]) return hitCount;

  for (size_t i = 0; i < itemCount && hitCount < hitCapacity; ++i) {
    char title[HIT_TITLE_CAPACITY];
    char description[HIT_DESCRIPTION_CAPACITY];
    foldText(items[i].title, title, sizeof(title));
    foldText(items[i].description, description, sizeof(description));
    if (!title[0] && !description[0]) continue;

    char haystack[HIT_TITLE_CAPACITY + HIT_DESCRIPTION_CAPACITY + 2];
    std::snprintf(haystack, sizeof(haystack), "%s %s", title, description);
    lowerAscii(haystack);
    if (!allWordsIn(haystack, words)) continue;

    Hit& hit = hits[hitCount++];
    std::snprintf(hit.feed, sizeof(hit.feed), "%s", feedName ? feedName : "");
    std::snprintf(hit.title, sizeof(hit.title), "%s", title);
    std::snprintf(hit.description, sizeof(hit.description), "%s", description);
  }
  return hitCount;
}

size_t renderPage(const char* query, const Hit* hits, size_t hitCount, const char* status,
                  char* out, size_t capacity, bool refresh, bool news) {
  if (!out || capacity == 0) return 0;
  Writer w{out, capacity, 0};
  const bool home = !query || !query[0];
  // Sem pesquisa: logo grande e centrado, como a pagina inicial de um motor de
  // busca. Com pesquisa: logo pequeno ao lado da caixa e os resultados por baixo.
  w.raw("<!doctype html><html lang=\"pt\"><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">");
  if (refresh) w.raw("<meta http-equiv=\"refresh\" content=\"2\">");
  w.raw("<title>Sabemos - Pesquisa</title><style>"
        "body{font-family:Arial,Helvetica,sans-serif;margin:0;background:#fff;color:#202124}"
        ".logo{font-size:56px;font-weight:700;letter-spacing:-1px;text-decoration:none;"
        "user-select:none}"
        ".b{color:#4285f4}.r{color:#ea4335}.y{color:#fbbc05}.g{color:#34a853}"
        ".home{text-align:center;padding-top:14vh}"
        ".results .head{display:flex;align-items:center;gap:18px;padding:18px 24px;"
        "border-bottom:1px solid #ebebeb}"
        ".results .logo{font-size:26px}"
        "form{display:flex;align-items:center;justify-content:center;margin:0}"
        ".home form{margin:0 auto}"
        ".box{display:flex;align-items:center;width:min(584px,78vw);height:44px;"
        "border:1px solid #dfe1e5;border-radius:24px;padding:0 16px;box-sizing:border-box}"
        ".box:focus-within{box-shadow:0 1px 6px rgba(32,33,36,.28);border-color:#dfe1e5}"
        "input{flex:1;min-width:0;border:0;outline:none;font-size:16px;color:#202124;"
        "background:transparent}"
        ".btn{margin:0 0 0 8px;padding:10px 20px;border-radius:4px;border:1px solid #f8f9fa;"
        "background:#f8f9fa;color:#3c4043;font-size:14px;cursor:pointer;height:44px;"
        "box-sizing:border-box}"
        ".results .btn{padding:8px 14px;height:38px}"
        ".results .head form{flex:1;justify-content:flex-start}"
        ".results .box{width:min(584px,60vw)}"
        ".status{color:#70757a;font-size:14px;margin:0}"
        ".res{max-width:652px;padding:12px 24px 32px}"
        ".hit{margin:0 0 24px}"
        ".feed{display:block;font-size:13px;color:#202124;margin-bottom:2px}"
        ".feed::before{content:'\\25CF  ';color:#70757a}"
        "h3{font-size:20px;font-weight:400;margin:0 0 4px;color:#1a0dab;line-height:1.3}"
        ".hit p{font-size:14px;color:#4d5156;margin:0;line-height:1.5}"
        ".tabs{display:flex;gap:22px;justify-content:center;margin:12px 0 0;font-size:14px}"
        ".tabs a{color:#70757a;text-decoration:none;padding:4px 2px 8px}"
        ".tabs a.on{color:#1a73e8;border-bottom:3px solid #1a73e8}"
        "</style></head><body class=\"");
  w.raw(home ? "home\">" : "results\">");
  if (home) {
    w.raw("<div class=\"home\"><div class=\"logo\">"
          "<span class=\"b\">S</span><span class=\"r\">a</span><span class=\"y\">b</span>"
          "<span class=\"b\">e</span><span class=\"g\">m</span><span class=\"r\">o</span>"
          "<span class=\"y\">s</span></div>");
  } else {
    w.raw("<div class=\"head\"><div class=\"logo\">"
          "<span class=\"b\">S</span><span class=\"r\">a</span><span class=\"y\">b</span>"
          "<span class=\"b\">e</span><span class=\"g\">m</span><span class=\"r\">o</span>"
          "<span class=\"y\">s</span></div>");
  }
  w.raw("<form action=\"/\" method=\"get\"><div class=\"box\"><input name=\"q\" value=\"");
  w.escaped(query ? query : "");
  w.raw("\" autofocus placeholder=\"Pesquisar noticias\" autocomplete=\"off\"></div>"
        "<button class=\"btn\">Pesquisar</button></form>");
  w.raw("<nav class=\"tabs\"><a class=\"");
  w.raw(news ? "" : "on");
  w.raw("\" href=\"/\">Pesquisa</a><a class=\"");
  w.raw(news ? "on" : "");
  w.raw("\" href=\"/?n=1\">Noticias</a></nav></div>");
  if (home) {
    w.raw("<p class=\"status\" style=\"text-align:center;margin-top:18px\">"
          "Pesquisa nas fontes RSS guardadas no microSD</p>");
  } else {
    w.raw("<main class=\"res\">");
    if (status && status[0]) {
      w.raw("<p class=\"status\">");
      w.escaped(status);
      w.raw("</p>");
    }
    for (size_t i = 0; i < hitCount; ++i) {
      w.raw("<article class=\"hit\"><span class=\"feed\">");
      w.escaped(hits[i].feed);
      w.raw("</span><h3>");
      w.escaped(hits[i].title);
      w.raw("</h3><p>");
      w.escaped(hits[i].description);
      w.raw("</p></article>");
    }
    w.raw("</main>");
  }
  w.raw("</body></html>");
  return w.length;
}

#ifdef ARDUINO
using namespace Ui;

namespace {

enum class View { Input, Results, Detail, Settings };

constexpr size_t BODY_LIMIT = 32768;  // igual ao limite de um feed (Sabemos)
constexpr size_t TLS_HEAP_NEEDED = 45000;
constexpr size_t PAGE_CAPACITY = 16384;
constexpr const char* USER_AGENT =
    "Mozilla/5.0 (compatible; CardputerOS/0.3; +https://sabemos.app)";

Hit hits[HIT_CAPACITY];
size_t hitCount = 0;
Sabemos::SabemosItem feedItems[Sabemos::MAX_SABEMOS_ITEMS];
char query[QUERY_CAPACITY] = {};
size_t queryLength = 0;
char statusText[96] = {};
View view = View::Input;
size_t selected = 0;
size_t detailLine = 0;
bool serverRunning = false;
WebServer* webServer = nullptr;
bool lastNetworkUp = false;
// Pesquisa em segundo plano (tarefa propria): o loop principal continua a correr
// (ecra e servidor) enquanto os feeds sao descarregados. Os resultados so passam
// a hits no fim, para o ecra e o servidor nunca lerem uma lista a meio.
constexpr uint8_t SEARCH_IDLE = 0;
constexpr uint8_t SEARCH_RUNNING = 1;
constexpr uint8_t SEARCH_DONE = 2;
std::atomic<uint8_t> searchState{SEARCH_IDLE};
std::atomic<uint8_t> searchFeedsDone{0};
char searchQuery[QUERY_CAPACITY] = {};   // pesquisa em curso
char resultsQuery[QUERY_CAPACITY] = {};  // pesquisa cujos resultados estao em hits
bool resultsReady = false;
bool searchFromDevice = false;
bool newsSearch = false;   // pesquisa sem palavras: todos os itens das fontes (Noticias)
bool newsResults = false;  // os resultados em hits sao de Noticias
bool deviceNews = false;   // ecra: separador Noticias ativo
bool searchOk = false;  // pelo menos uma fonte respondeu (so estes entram no cache)

// Cache de resultados em RAM: repetir uma pesquisa recente responde na hora,
// sem descarregar os feeds outra vez. Os feeds completos (~32 KB cada) nao cabem
// na RAM do aparelho, por isso guarda-se so o resultado de cada pesquisa.
constexpr size_t CACHE_ENTRIES = 2;
constexpr uint32_t CACHE_TTL_MS = 10UL * 60UL * 1000UL;
struct CacheEntry {
  bool used = false;
  char query[QUERY_CAPACITY] = {};
  char status[96] = {};
  uint32_t stored = 0;
  size_t count = 0;
  Hit hits[HIT_CAPACITY];
};
CacheEntry resultCache[CACHE_ENTRIES];
char progressText[48] = {};
Hit pendingHits[HIT_CAPACITY];

bool networkUp() { return WiFi.status() == WL_CONNECTED; }

void setStatus(const char* text) { std::snprintf(statusText, sizeof(statusText), "%s", text); }

// Feed lido em blocos: o buffer e estatico (nada de malloc de ~32 KB no heap, que
// fragmentava a memoria e deixava o TLS sem bloco contiguo). So os itens completos
// (ate ao ultimo </item>) sao analisados; o resto fica para o bloco seguinte.
constexpr size_t FEED_CHUNK_CAPACITY = 8192;
constexpr size_t FEED_CHUNK_PARSE_AT = 4096;
char feedChunk[FEED_CHUNK_CAPACITY + 1];

// Analisa os itens completos de feedChunk[0..length) e devolve os bytes tratados.
// final = ja nao ha mais dados: trata tudo.
size_t consumeFeedChunk(const char* text, const char* feedName, size_t& count, size_t length,
                        bool final) {
  size_t cut = length;
  if (!final) {
    cut = 0;
    for (size_t i = 0; i + 7 <= length; ++i) {  // "</item>" tem 7 caracteres
      if (std::memcmp(feedChunk + i, "</item>", 7) == 0) cut = i + 7;
    }
    if (cut == 0) return 0;
  }
  const char saved = feedChunk[cut];
  feedChunk[cut] = '\0';
  const size_t items = Sabemos::parseSabemosRss(feedChunk, feedItems, Sabemos::MAX_SABEMOS_ITEMS);
  feedChunk[cut] = saved;
  count = collectHits(feedName, feedItems, items, text, pendingHits, count, HIT_CAPACITY);
  return cut;
}

#ifdef ARDUINO
// Cache dos feeds no microSD: /cache/f<n>.txt com a 1.a linha "<epoch>|<url>" e
// depois o XML. Enquanto tiver menos de CACHE_TTL_S, a pesquisa le do cartao e nao
// liga a rede (sem TLS, que e onde falta memoria). A hora tem de estar sincronizada.
constexpr time_t CACHE_MIN_EPOCH = 1700000000;  // hora de NTP valida
constexpr time_t CACHE_TTL_S = 600;
constexpr const char* FEED_CACHE_DIR = "/cache";

void feedCachePath(size_t index, bool temp, char* out, size_t capacity) {
  std::snprintf(out, capacity, "%s/f%u.%s", FEED_CACHE_DIR, static_cast<unsigned>(index),
                temp ? "tmp" : "txt");
}

// Pesquisa a partir do cache fresco. false = sem cache valido (vai a rede).
bool searchFromCache(size_t index, const char* url, const char* feedName, const char* text,
                     size_t& count) {
  const time_t now = time(nullptr);
  if (now < CACHE_MIN_EPOCH || !SdBus::mount(false)) return false;
  char path[32] = {};
  feedCachePath(index, false, path, sizeof(path));
  if (!SD.exists(path)) return false;
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  char header[200] = {};
  size_t headerLength = 0;
  int c = 0;
  while (headerLength < sizeof(header) - 1 && (c = file.read()) >= 0 && c != '\n') {
    header[headerLength++] = static_cast<char>(c);
  }
  const char* bar = std::strchr(header, '|');
  bool fresh = false;
  if (bar && std::strcmp(bar + 1, url) == 0) {
    const time_t stored = static_cast<time_t>(std::strtoll(header, nullptr, 10));
    fresh = stored <= now && now - stored <= CACHE_TTL_S;
  }
  if (!fresh) {
    file.close();
    return false;
  }
  size_t length = 0;
  size_t total = 0;
  bool more = true;
  while (more) {
    const size_t room = FEED_CHUNK_CAPACITY - length;
    const int got = room ? file.read(reinterpret_cast<uint8_t*>(feedChunk + length), room) : 0;
    if (got > 0) {
      length += static_cast<size_t>(got);
      total += static_cast<size_t>(got);
    } else {
      more = false;
    }
    if (!more || length >= FEED_CHUNK_PARSE_AT || length == FEED_CHUNK_CAPACITY) {
      const size_t used = consumeFeedChunk(text, feedName, count, length, !more);
      std::memmove(feedChunk, feedChunk + used, length - used);
      length -= used;
      if (length == FEED_CHUNK_CAPACITY) length = 0;
    }
  }
  file.close();
  return total > 0;
}
#endif

// Feeds HTTPS passam pelo proxy LAN (tools/emulador/server.js) em HTTP: o TLS no
// aparelho precisa de um bloco contiguo que nem sempre existe (ver Mercado).
#ifndef SEARCH_PROXY_BASE
#define SEARCH_PROXY_BASE "http://calatolo.sabemos.app"
#endif
bool searchProxyUrl(const char* feedUrl, char* out, size_t size) {
  if (std::strncmp(feedUrl, "https://", 8) != 0) return false;
  size_t used = std::snprintf(out, size, "%s/sabemos/feed?u=", SEARCH_PROXY_BASE);
  for (const char* c = feedUrl; *c && used + 4 < size; ++c) {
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

// Descarrega e pesquisa um feed (http ou https) em blocos. Se a hora estiver certa,
// guarda o XML no cache do microSD. false = erro (motivo em error).
bool searchFeedStream(const char* url, const char* feedName, const char* text, size_t& count,
                      char* error, size_t errorCapacity, size_t index) {
  char proxied[600];
  if (searchProxyUrl(url, proxied, sizeof(proxied))) url = proxied;
  const bool secure = FeedList::isSecure(url);
  WiFiClientSecure secureClient;
  WiFiClient plainClient;
  if (secure) {
    const char* root = Sabemos::tlsRootPem(FeedList::rootFor(url));
    if (!root) {
      std::snprintf(error, errorCapacity, "Sem certificado para este feed.");
      return false;
    }
    if (ESP.getMaxAllocHeap() < TLS_HEAP_NEEDED) {
      std::snprintf(error, errorCapacity, "Pouca memoria para HTTPS.");
      return false;
    }
    secureClient.setCACert(root);
    secureClient.setHandshakeTimeout(8);
  }
  HTTPClient http;
  const bool begun = secure ? http.begin(secureClient, url) : http.begin(plainClient, url);
  if (!begun) {
    std::snprintf(error, errorCapacity, "Endereco de feed invalido.");
    return false;
  }
  http.setUserAgent(USER_AGENT);
  http.setTimeout(10000);
  const int status = http.GET();
  if (status != HTTP_CODE_OK) {
    std::snprintf(error, errorCapacity,
                  status < 0 ? "Sem ligacao a um feed." : "Feed: HTTP %d", status);
    http.end();
    return false;
  }
  // Cache: escreve primeiro num .tmp; so substitui o cache se o feed chegar inteiro.
  File cacheOut;
  char tmpPath[32] = {};
  char finalPath[32] = {};
#ifdef ARDUINO
  const time_t epoch = time(nullptr);
  if (epoch >= CACHE_MIN_EPOCH && SdBus::mount(false)) {
    feedCachePath(index, true, tmpPath, sizeof(tmpPath));
    feedCachePath(index, false, finalPath, sizeof(finalPath));
    if (!SD.exists(FEED_CACHE_DIR)) SD.mkdir(FEED_CACHE_DIR);
    if (SD.exists(tmpPath)) SD.remove(tmpPath);
    cacheOut = SD.open(tmpPath, FILE_WRITE);
    if (cacheOut) cacheOut.printf("%lld|%s\n", static_cast<long long>(epoch), url);
  }
#endif
  WiFiClient* stream = http.getStreamPtr();
  size_t total = 0;
  size_t length = 0;
  bool more = true;
  bool timedOut = false;
  uint32_t lastData = millis();
  while (more) {
    const size_t room = FEED_CHUNK_CAPACITY - length;
    const size_t available = stream ? stream->available() : 0;
    if (available && room) {
      const int got = stream->readBytes(feedChunk + length, std::min(available, room));
      if (got > 0) {
        if (cacheOut) cacheOut.write(reinterpret_cast<const uint8_t*>(feedChunk + length), got);
        length += static_cast<size_t>(got);
        total += static_cast<size_t>(got);
        lastData = millis();
      }
    } else if (!http.connected() || total >= BODY_LIMIT) {
      more = false;
    } else if (millis() - lastData > 8000) {
      more = false;
      timedOut = true;
    } else if (!available) {
      delay(5);
    }
    if (!more || length >= FEED_CHUNK_PARSE_AT || length == FEED_CHUNK_CAPACITY) {
      const size_t used = consumeFeedChunk(text, feedName, count, length, !more);
      std::memmove(feedChunk, feedChunk + used, length - used);
      length -= used;
      // Bloco cheio sem nenhum </item>: um item demasiado grande, descarta-se.
      if (length == FEED_CHUNK_CAPACITY) length = 0;
    }
  }
  http.end();
#ifdef ARDUINO
  if (cacheOut) {
    cacheOut.close();
    if (total > 0 && !timedOut) {
      SD.remove(finalPath);
      SD.rename(tmpPath, finalPath);
    } else {
      SD.remove(tmpPath);
    }
  }
#endif
  if (!total) {
    std::snprintf(error, errorCapacity, "Feed vazio.");
    return false;
  }
  return true;
}

// Trabalho da pesquisa (corre na tarefa, nunca no loop principal). Os resultados
// ficam em pendingHits e so depois passam a hits.
void searchFeeds(const char* text) {
  size_t count = 0;
  searchOk = false;
  if (!text || (!text[0] && !newsSearch)) {
    setStatus("Escreva o que pesquisar.");
  } else if (!networkUp()) {
    setStatus("Sem Wi-Fi. Use TAB > Configurar Wi-Fi.");
  } else if (FeedList::feedCount == 0) {
    setStatus("Nao ha fontes guardadas no microSD.");
  } else {
    size_t failures = 0;
    char lastError[72] = {};
    for (size_t f = 0; f < FeedList::feedCount; ++f) {
      char error[72] = {};
      bool ok = false;
#ifdef ARDUINO
      ok = searchFromCache(f, FeedList::feeds[f].url, FeedList::feeds[f].name, text, count);
#endif
      if (!ok && !searchFeedStream(FeedList::feeds[f].url, FeedList::feeds[f].name, text, count,
                                   error, sizeof(error), f)) {
        ++failures;
        std::snprintf(lastError, sizeof(lastError), "%s", error);
      }
      searchFeedsDone.store(static_cast<uint8_t>(f + 1));
    }
    searchOk = failures < FeedList::feedCount;
    if (failures == FeedList::feedCount) {
      setStatus(lastError);
    } else if (count == 0) {
      std::snprintf(statusText, sizeof(statusText), "Sem resultados para \"%.40s\".", text);
    } else {
      std::snprintf(statusText, sizeof(statusText), "%u resultados em %u fontes.",
                    static_cast<unsigned>(count), static_cast<unsigned>(FeedList::feedCount));
    }
  }
  std::copy_n(pendingHits, count, hits);
  hitCount = count;
}

// Repoe os resultados guardados para este texto, se ainda forem validos.
bool loadFromCache(const char* text) {
  if (!text || !text[0]) return false;
  const uint32_t now = millis();
  for (CacheEntry& entry : resultCache) {
    if (!entry.used || now - entry.stored > CACHE_TTL_MS) continue;
    if (std::strcmp(entry.query, text) != 0) continue;
    std::copy_n(entry.hits, entry.count, hits);
    hitCount = entry.count;
    std::snprintf(statusText, sizeof(statusText), "%s (cache)", entry.status);
    std::snprintf(resultsQuery, sizeof(resultsQuery), "%s", text);
    resultsReady = true;
    return true;
  }
  return false;
}

// Guarda os resultados da pesquisa que acabou: usa um slot livre ou o mais antigo.
void storeInCache() {
  size_t slot = 0;
  for (size_t i = 0; i < CACHE_ENTRIES; ++i) {
    if (!resultCache[i].used) {
      slot = i;
      break;
    }
    if (resultCache[i].stored < resultCache[slot].stored) slot = i;
  }
  CacheEntry& entry = resultCache[slot];
  entry.used = true;
  entry.stored = millis();
  entry.count = hitCount;
  std::snprintf(entry.query, sizeof(entry.query), "%s", searchQuery);
  std::snprintf(entry.status, sizeof(entry.status), "%s", statusText);
  std::copy_n(hits, hitCount, entry.hits);
}

void searchTask(void*) {
  searchFeeds(searchQuery);
  searchState.store(SEARCH_DONE);
  vTaskDelete(nullptr);
}

// Arranca a pesquisa em segundo plano. false = nao arrancou (motivo em statusText).
bool startSearch(const char* text, bool fromDevice, bool news = false) {
  if (!news && (!text || !text[0])) {
    setStatus("Escreva o que pesquisar.");
    return false;
  }
  if (!networkUp()) {
    setStatus("Sem Wi-Fi. Use TAB > Configurar Wi-Fi.");
    return false;
  }
  Sabemos::ensureFeedsLoaded();  // no loop principal (acesso ao microSD)
#ifdef ARDUINO
  // Hora por NTP (assincrono): o cache do microSD so funciona com a hora certa.
  if (time(nullptr) < CACHE_MIN_EPOCH) configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
#endif
  if (FeedList::feedCount == 0) {
    setStatus("Nao ha fontes guardadas no microSD.");
    return false;
  }
  std::snprintf(searchQuery, sizeof(searchQuery), "%s", news ? "" : text);
  newsSearch = news;
  newsResults = news;
  searchFromDevice = fromDevice;
  searchFeedsDone.store(0);
  std::snprintf(progressText, sizeof(progressText), "A pesquisar fonte 1 de %u...",
                static_cast<unsigned>(FeedList::feedCount));
  searchState.store(SEARCH_RUNNING);
  if (xTaskCreate(searchTask, "pesquisa", 12288, nullptr, 1, nullptr) != pdPASS) {
    searchState.store(SEARCH_IDLE);
    setStatus("Sem memoria para pesquisar.");
    return false;
  }
  return true;
}

void draw();

// A tarefa acabou: os resultados passam a ser os desta pesquisa.
void consumeSearch() {
  std::snprintf(resultsQuery, sizeof(resultsQuery), "%s", searchQuery);
  resultsReady = true;
  if (searchOk) storeInCache();
  searchState.store(SEARCH_IDLE);
  if (searchFromDevice && view == View::Input && hitCount) {
    view = View::Results;
    selected = 0;
  }
  searchFromDevice = false;
  if (currentScreen() == Screen::Search) draw();
}

// Pagina do servidor: a mesma pesquisa do ecra. Nao bloqueia: enquanto a pesquisa
// corre, a pagina volta a pedir-se sozinha (meta refresh) ate ter resultados.
void handleRoot() {
  char typed[QUERY_CAPACITY] = {};
  if (webServer->hasArg("q")) {
    const String value = webServer->arg("q");
    std::snprintf(typed, sizeof(typed), "%s", value.c_str());
  }
  const bool news = webServer->hasArg("n");
  if (searchState.load() == SEARCH_DONE) consumeSearch();
  char status[120] = {};
  size_t shown = 0;
  bool refresh = false;
  if (news) {
    if (searchState.load() == SEARCH_RUNNING) {
      std::snprintf(status, sizeof(status), "%s", progressText);
      refresh = true;
    } else if (resultsReady && newsResults) {
      shown = hitCount;
      std::snprintf(status, sizeof(status), "%s", statusText);
    } else if (startSearch("", false, true)) {
      std::snprintf(status, sizeof(status), "%s", progressText);
      refresh = true;
    } else {
      std::snprintf(status, sizeof(status), "%s", statusText);
    }
  } else if (typed[0]) {
    if (searchState.load() == SEARCH_RUNNING) {
      if (std::strcmp(typed, searchQuery) == 0) {
        std::snprintf(status, sizeof(status), "%s", progressText);
        refresh = true;
      } else {
        std::snprintf(status, sizeof(status), "Ja ha uma pesquisa a decorrer. Tente de novo.");
      }
    } else if (resultsReady && std::strcmp(typed, resultsQuery) == 0) {
      shown = hitCount;
      std::snprintf(status, sizeof(status), "%s", statusText);
    } else if (loadFromCache(typed)) {
      shown = hitCount;
      std::snprintf(status, sizeof(status), "%s", statusText);
    } else if (startSearch(typed, false)) {
      std::snprintf(status, sizeof(status), "%s", progressText);
      refresh = true;
    } else {
      std::snprintf(status, sizeof(status), "%s", statusText);
    }
  }
  char* page = static_cast<char*>(malloc(PAGE_CAPACITY));
  if (!page) {
    webServer->send(503, "text/plain; charset=utf-8", "Sem memoria para a pagina.");
    return;
  }
  renderPage(typed, hits, shown, status, page, PAGE_CAPACITY, refresh, news);
  webServer->send(200, "text/html; charset=utf-8", page);
  free(page);
}

void startServer() {
  if (serverRunning || !networkUp()) return;
  if (!webServer) {
    webServer = new (std::nothrow) WebServer(80);
    if (!webServer) return;
    webServer->on("/", handleRoot);
    webServer->onNotFound([]() {
      webServer->send(404, "text/plain; charset=utf-8", "Use / para pesquisar.");
    });
  }
  webServer->begin();
  serverRunning = true;
}

// Linhas de 39 caracteres por palavras (fonte de 6 px em 240 px).
int wrapText(const char* text, char (*lines)[40], int capacity) {
  int count = 0;
  char current[40] = {};
  size_t length = 0;
  const char* p = text;
  while (*p) {
    while (*p == ' ') ++p;
    if (!*p) break;
    const char* wordStart = p;
    while (*p && *p != ' ') ++p;
    const size_t wordLength = static_cast<size_t>(p - wordStart);
    const size_t needed = wordLength + (length ? 1 : 0);
    if (length && length + needed > 39) {
      if (count < capacity) std::snprintf(lines[count], 40, "%s", current);
      ++count;
      length = 0;
      current[0] = '\0';
    }
    if (length) current[length++] = ' ';
    for (size_t i = 0; i < wordLength && length < 39; ++i) current[length++] = wordStart[i];
    current[length] = '\0';
  }
  if (length) {
    if (count < capacity) std::snprintf(lines[count], 40, "%s", current);
    ++count;
  }
  return count < capacity ? count : capacity;
}

void drawInput() {
  frame("PESQUISA", "ENTER pesquisar   TAB opcoes");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 22);
  display.print(deviceNews ? "Pesquisa   [Noticias]" : "[Pesquisa]   Noticias");
  display.setCursor(3, 34);
  if (deviceNews) {
    display.print("Ultimas noticias de todas as fontes");
  } else {
    const size_t first = queryLength > 33 ? queryLength - 33 : 0;
    for (size_t i = first; i < queryLength; ++i) display.print(query[i]);
    display.print("_");
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  char status[40];
  const char* text = searchState.load() == SEARCH_RUNNING ? progressText : statusText;
  std::snprintf(status, sizeof(status), "%.38s", text);
  display.setCursor(3, 54);
  display.print(status);
  display.setCursor(3, 72);
  if (serverRunning) {
    char line[48];
    std::snprintf(line, sizeof(line), "Servidor: http://%s/",
                  WiFi.localIP().toString().c_str());
    display.print(line);
    display.setCursor(3, 82);
    display.print("Abra no browser da mesma rede.");
  } else if (networkUp()) {
    display.print("A iniciar servidor...");
  } else {
    display.print("Sem Wi-Fi: servidor parado.");
    display.setCursor(3, 82);
    display.print("TAB > Configurar Wi-Fi.");
  }
}

void drawResults() {
  frame("PESQUISA | RESULTADOS", "setas  ENTER ler  TAB opcoes");
  auto& display = M5Cardputer.Display;
  const size_t first = selected >= 6 ? selected - 5 : 0;
  for (size_t i = first; i < hitCount && i < first + 7; ++i) {
    char line[40];
    std::snprintf(line, sizeof(line), "%.36s", hits[i].title);
    display.setTextColor(i == selected ? UI_ACCENT : UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, 22 + static_cast<int>(i - first) * 11);
    display.print(i == selected ? "> " : "  ");
    display.print(line);
  }
}

void drawDetail() {
  frame("PESQUISA | TEXTO", "setas rolar  BACKSPACE voltar");
  auto& display = M5Cardputer.Display;
  if (hitCount == 0 || selected >= hitCount) return;
  char feedLine[40];
  std::snprintf(feedLine, sizeof(feedLine), "%.36s", hits[selected].feed);
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 20);
  display.print(feedLine);
  char titleLines[2][40] = {};
  const int titleCount = wrapText(hits[selected].title, titleLines, 2);
  display.setTextColor(UI_ACCENT, UI_BACKGROUND);
  for (int i = 0; i < titleCount; ++i) {
    display.setCursor(3, 30 + i * 9);
    display.print(titleLines[i]);
  }
  const int top = 30 + titleCount * 9 + 4;

  char lines[32][40] = {};
  const int lineCount = wrapText(
      hits[selected].description[0] ? hits[selected].description : "Sem texto de resumo.",
      lines, 32);
  const int rows = (122 - top) / 9;
  const size_t maxScroll = lineCount > rows ? static_cast<size_t>(lineCount - rows) : 0;
  if (detailLine > maxScroll) detailLine = maxScroll;
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  for (int row = 0; row < rows; ++row) {
    const size_t line = detailLine + static_cast<size_t>(row);
    if (line >= static_cast<size_t>(lineCount)) break;
    display.setCursor(3, top + row * 9);
    display.print(lines[line]);
  }
}

// Definicoes da app: estado do Wi-Fi e do servidor, e o login (como na Sabemos).
void drawSettings() {
  frame("PESQUISA | OPCOES", "ENTER ligar Wi-Fi  BACKSPACE voltar");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 22);
  if (networkUp()) {
    char line[48];
    std::snprintf(line, sizeof(line), "Wi-Fi: ligado a %.26s", WiFi.SSID().c_str());
    display.print(line);
  } else {
    display.print("Wi-Fi: desligado");
  }
  display.setCursor(3, 34);
  if (serverRunning) {
    char line[48];
    std::snprintf(line, sizeof(line), "Servidor: http://%s/", WiFi.localIP().toString().c_str());
    display.print(line);
  } else {
    display.print("Servidor: parado");
  }
  display.setTextColor(UI_ACCENT, UI_BACKGROUND);
  display.setCursor(3, 58);
  display.print("> Configurar Wi-Fi");
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 78);
  display.print("Escolha a rede e a palavra-passe.");
  display.setCursor(3, 88);
  display.print("A rede fica guardada no microSD.");
}

void draw() {
  switch (view) {
    case View::Input: drawInput(); break;
    case View::Results: drawResults(); break;
    case View::Detail: drawDetail(); break;
    case View::Settings: drawSettings(); break;
  }
}

void runFromInput() {
  // Arranca em segundo plano: o ecra continua a responder; consumeSearch() mostra
  // os resultados quando a tarefa acabar.
  if (searchState.load() != SEARCH_IDLE) return;
  if (deviceNews) {
    startSearch("", true, true);
    draw();
    return;
  }
  if (loadFromCache(query)) {
    selected = 0;
    view = hitCount ? View::Results : View::Input;
    draw();
    return;
  }
  startSearch(query, true);
  draw();
}

}  // namespace
#endif  // ARDUINO

void openPesquisa() {
#ifdef ARDUINO
  view = View::Input;
  if (!networkUp()) Sabemos::autoConnectSaved();
  lastNetworkUp = false;
  draw();
#endif
}

void resume() {
#ifdef ARDUINO
  lastNetworkUp = false;
  draw();
#endif
}

void update() {
#ifdef ARDUINO
  const bool up = networkUp();
  if (up && !serverRunning) startServer();
  if (serverRunning) webServer->handleClient();
  if (up != lastNetworkUp) {
    lastNetworkUp = up;
    if (view == View::Input) draw();
  }
  const uint8_t state = searchState.load();
  if (state == SEARCH_DONE) {
    consumeSearch();
  } else if (state == SEARCH_RUNNING) {
    // Progresso no ecra: so redesenha quando muda de fonte.
    static uint8_t shownFeed = 0xFF;
    const uint8_t done = searchFeedsDone.load();
    if (done != shownFeed) {
      shownFeed = done;
      const unsigned total = static_cast<unsigned>(FeedList::feedCount);
      const unsigned current = done + 1U < total ? done + 1U : total;
      std::snprintf(progressText, sizeof(progressText), "A pesquisar fonte %u de %u...",
                    current, total);
      if (view == View::Input) draw();
    }
  }
#endif
}

bool wantsTextInput() { return true; }

void processPesquisaKeys(const Keyboard_Class::KeysState& keys) {
  (void)keys;
#ifdef ARDUINO
  // FN+DEL sai para o menu de qualquer vista (como no Sabemos).
  if (keys.fn && keys.del) {
    close();
    view = View::Input;
    showMenu();
    return;
  }
  // TAB abre/fecha as opcoes a partir de qualquer vista (inclusive a caixa).
  if (keys.tab) {
    view = view == View::Settings ? (hitCount ? View::Results : View::Input)
                                  : View::Settings;
    draw();
    return;
  }
  if (view == View::Input) {
    for (char character : keys.word) {
      if (character < 0x20 || character > 0x7E) continue;
      if (queryLength == 0 && (character == ',' || character == '/')) {
        deviceNews = !deviceNews;  // caixa vazia: , ou / trocam Pesquisa / Noticias
        continue;
      }
      if (queryLength + 1 < QUERY_CAPACITY) {
        query[queryLength++] = character;
        query[queryLength] = '\0';
      }
    }
    if (keys.del && queryLength) query[--queryLength] = '\0';
    if (keys.enter) {
      runFromInput();
    } else if (!keys.word.empty() || keys.del) {
      draw();
    }
    return;
  }
  if (keys.del) {
    handleBack();
    draw();
    return;
  }
  // Fora da caixa de texto as setas chegam como ; . , / (ver CardputerOS.cpp).
  for (char character : keys.word) {
    if (character == ';') handleDirection(Direction::Up);
    else if (character == '.') handleDirection(Direction::Down);
    else if (character == ',') handleDirection(Direction::Left);
    else if (character == '/') handleDirection(Direction::Right);
  }
  if (view == View::Settings) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    if (keys.enter) {
      close();  // o Wi-Fi muda: o servidor volta a arrancar quando houver rede
      Sabemos::openWifiSettingsFromSearch();
    }
#endif
    return;
  }
  if (view == View::Results && keys.enter && hitCount) {
    view = View::Detail;
    detailLine = 0;
    draw();
  }
#endif
}

void handleDirection(Direction direction) {
  (void)direction;
#ifdef ARDUINO
  if (view == View::Results && hitCount) {
    if (direction == Direction::Up && selected > 0) --selected;
    if (direction == Direction::Down && selected + 1 < hitCount) ++selected;
    // Esquerda/direita saltam uma pagina de resultados (6 itens).
    if (direction == Direction::Left) selected = selected >= 6 ? selected - 6 : 0;
    if (direction == Direction::Right) {
      selected = selected + 6 < hitCount ? selected + 6 : hitCount - 1;
    }
  } else if (view == View::Detail) {
    if (direction == Direction::Up && detailLine > 0) --detailLine;
    if (direction == Direction::Down) ++detailLine;
  }
  draw();
#endif
}

bool handleBack() {
#ifdef ARDUINO
  if (view == View::Detail) {
    view = View::Results;
    return true;
  }
  if (view == View::Settings) {
    view = hitCount ? View::Results : View::Input;
    return true;
  }
  if (view == View::Results) {
    view = View::Input;
    return true;
  }
  close();
  return false;
#else
  return false;
#endif
}

void close() {
#ifdef ARDUINO
  if (webServer && serverRunning) {
    webServer->stop();
    serverRunning = false;
  }
#endif
}

}  // namespace Pesquisa
}  // namespace CardputerOS
