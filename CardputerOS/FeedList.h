#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Fontes de noticias da app Sabemos. Ficam no microSD em /feeds/lista.tsv,
// uma linha por fonte:
//   nome<TAB>url
// Linhas vazias ou comecadas por '#' sao comentarios. A primeira fonte e a
// ativa: ENTER na vista Feeds passa a escolhida para o topo.
//
// HTTPS: o firmware so confia nas raizes de certificado que traz embutidas.
// rootFor() diz qual serve para cada site; um https:// para um site sem raiz
// incluida e recusado (nao ha fallback sem verificacao). http:// fica livre.
namespace CardputerOS {
namespace FeedList {

constexpr size_t MAX_FEEDS = 8;
constexpr size_t NAME_CAPACITY = 24;
constexpr size_t URL_CAPACITY = 160;
constexpr const char* DIR = "/feeds";
constexpr const char* PATH = "/feeds/lista.tsv";
constexpr const char* DEFAULT_NAME = "Sabemos";
constexpr const char* DEFAULT_URL = "https://sabemos.app/rss.xml";
// Predefinidas: acrescentadas a lista quando nao existem (pelo endereco).
constexpr const char* MARKET_NAME = "Mercado";
constexpr const char* MARKET_URL =
    "https://feeds.finance.yahoo.com/rss/2.0/headline?s=SPY&region=US&lang=en-US";
constexpr const char* NEWS_NAME = "Noticias";
constexpr const char* NEWS_URL = "https://feeds.bbci.co.uk/news/rss.xml";
// Linha de comentario gravada no ficheiro depois de as predefinidas serem
// acrescentadas. Sem ela, uma lista antiga recebe as predefinidas uma vez;
// quem apaga uma predefinida nao a ve voltar.
constexpr const char* SEED_MARKER = "# predefinidas v2";

// Raiz de certificado que valida cada site (ver Sabemos.cpp para os PEM).
enum class TlsRoot : uint8_t { None, Sabemos, DigiCertG2, GlobalSignR3 };

struct Feed {
  char name[NAME_CAPACITY];
  char url[URL_CAPACITY];
};

inline bool isSecure(const char* url) {
  return url && std::strncmp(url, "https://", 8) == 0;
}

// Nome do servidor de um https://, em minusculas. false se nao for https ou
// se o nome for vazio ou grande de mais.
inline bool hostOf(const char* url, char* host, size_t capacity) {
  if (!isSecure(url) || !host || capacity == 0) return false;
  const char* start = url + 8;
  const char* end = start;
  while (*end && *end != '/' && *end != ':' && *end != '?' && *end != '#') ++end;
  const size_t length = static_cast<size_t>(end - start);
  if (length == 0 || length >= capacity) return false;
  for (size_t i = 0; i < length; ++i) {
    const char c = start[i];
    host[i] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
  }
  host[length] = '\0';
  return true;
}

// true se host for o dominio ou um subdominio dele (ex.: ichef.bbci.co.uk).
inline bool hostUnder(const char* host, const char* domain) {
  const size_t hostLength = std::strlen(host);
  const size_t domainLength = std::strlen(domain);
  if (hostLength == domainLength) return std::strcmp(host, domain) == 0;
  return hostLength > domainLength && host[hostLength - domainLength - 1] == '.' &&
         std::strcmp(host + hostLength - domainLength, domain) == 0;
}

// Raiz que valida o https:// (TlsRoot::None = sem raiz no firmware).
inline TlsRoot rootFor(const char* url) {
  char host[96];
  if (!hostOf(url, host, sizeof(host))) return TlsRoot::None;
  if (hostUnder(host, "sabemos.app")) return TlsRoot::Sabemos;
  if (hostUnder(host, "finance.yahoo.com")) return TlsRoot::DigiCertG2;
  if (hostUnder(host, "bbci.co.uk")) return TlsRoot::GlobalSignR3;
  return TlsRoot::None;
}

// http:// com qualquer servidor; https:// so para sites com raiz incluida.
inline bool validUrl(const char* url) {
  if (!url) return false;
  const size_t length = std::strlen(url);
  if (length < 8 || length >= URL_CAPACITY) return false;
  for (const char* p = url; *p; ++p) {
    if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') return false;
  }
  if (std::strncmp(url, "http://", 7) == 0) return true;
  return isSecure(url) && rootFor(url) != TlsRoot::None;
}

// Nome sem tabulacoes nem quebras, de 1 a NAME_CAPACITY-1 caracteres.
inline bool validName(const char* name) {
  if (!name) return false;
  const size_t length = std::strlen(name);
  if (length == 0 || length >= NAME_CAPACITY) return false;
  for (const char* p = name; *p; ++p) {
    if (*p == '\t' || *p == '\r' || *p == '\n') return false;
  }
  return true;
}

// Le "nome\turl". false para comentarios, linhas vazias ou invalidas.
inline bool parseLine(const char* line, Feed& out) {
  if (!line || !*line || line[0] == '#' || line[0] == '\r' || line[0] == '\n') {
    return false;
  }
  const char* tab = std::strchr(line, '\t');
  if (!tab) return false;
  const size_t nameLength = static_cast<size_t>(tab - line);
  if (nameLength == 0 || nameLength >= NAME_CAPACITY) return false;
  const size_t urlLength = std::strcspn(tab + 1, "\r\n");
  if (urlLength == 0 || urlLength >= URL_CAPACITY) return false;
  char url[URL_CAPACITY];
  std::memcpy(url, tab + 1, urlLength);
  url[urlLength] = '\0';
  if (!validUrl(url)) return false;
  std::memcpy(out.name, line, nameLength);
  out.name[nameLength] = '\0';
  std::memcpy(out.url, url, urlLength + 1);
  return true;
}

// Escreve "nome\turl\n". Devolve o comprimento, ou 0 se nao couber.
inline size_t formatLine(const Feed& feed, char* out, size_t capacity) {
  const int written = std::snprintf(out, capacity, "%s\t%s\n", feed.name, feed.url);
  if (written <= 0 || static_cast<size_t>(written) >= capacity) return 0;
  return static_cast<size_t>(written);
}

// Estado em memoria (a app Sabemos le e grava o ficheiro no microSD).
inline Feed feeds[MAX_FEEDS] = {};
inline size_t feedCount = 0;

inline bool hasUrl(const char* url) {
  for (size_t i = 0; i < feedCount; ++i) {
    if (std::strcmp(feeds[i].url, url) == 0) return true;
  }
  return false;
}

// Acrescenta uma fonte sem validar o endereco (uso interno das predefinidas).
inline bool append(const char* name, const char* url) {
  if (feedCount >= MAX_FEEDS || hasUrl(url)) return false;
  std::snprintf(feeds[feedCount].name, sizeof(feeds[feedCount].name), "%s", name);
  std::snprintf(feeds[feedCount].url, sizeof(feeds[feedCount].url), "%s", url);
  ++feedCount;
  return true;
}

// Garante a fonte base (o Sabemos) como primeira da lista.
inline void ensureDefaults() {
  if (feedCount) return;
  append(DEFAULT_NAME, DEFAULT_URL);
}

// Acrescenta as predefinidas que faltam (Mercado e Noticias), sem repetir
// endereços. Quem tem a lista antiga do microSD passa a ve-las na vista Feeds.
inline void addBuiltins() {
  ensureDefaults();
  append(MARKET_NAME, MARKET_URL);
  append(NEWS_NAME, NEWS_URL);
}

inline const Feed& active() {
  ensureDefaults();
  return feeds[0];
}

// Acrescenta uma fonte. false se a lista estiver cheia, o nome ou o endereco
// forem invalidos, ou o endereco ja existir.
inline bool add(const char* name, const char* url) {
  if (!validName(name) || !validUrl(url)) return false;
  return append(name, url);
}

// Apaga a fonte; a lista nunca fica vazia. false se nao for apagada.
inline bool removeAt(size_t index) {
  if (index >= feedCount || feedCount <= 1) return false;
  for (size_t i = index; i + 1 < feedCount; ++i) feeds[i] = feeds[i + 1];
  --feedCount;
  return true;
}

// Passa a fonte para o topo (fica a ativa); as outras mantem a ordem.
inline void makeFirst(size_t index) {
  if (index == 0 || index >= feedCount) return;
  const Feed chosen = feeds[index];
  for (size_t i = index; i > 0; --i) feeds[i] = feeds[i - 1];
  feeds[0] = chosen;
}

}  // namespace FeedList
}  // namespace CardputerOS
