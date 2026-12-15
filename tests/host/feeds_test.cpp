// Testes da lista de fontes da app Sabemos (FeedList): leitura do formato
// nome<TAB>url, validacao dos enderecos (HTTPS so para sabemos.app), fonte
// ativa no topo, acrescentar e apagar, sem hardware.
#include <cassert>
#include <cstdio>
#include <cstring>

#include "../../CardputerOS/FeedList.h"

using namespace CardputerOS;

int main() {
  using namespace FeedList;
  Feed feed{};

  // Formato: nome<TAB>url; comentarios e linhas vazias sao ignorados.
  assert(parseLine("Noticias\thttp://192.168.1.10/rss.xml\n", feed));
  assert(std::strcmp(feed.name, "Noticias") == 0);
  assert(std::strcmp(feed.url, "http://192.168.1.10/rss.xml") == 0);
  assert(parseLine("Sabemos\thttps://sabemos.app/rss.xml\r\n", feed));
  assert(!parseLine("# comentario\thttp://a.pt/rss", feed));
  assert(!parseLine("", feed));
  assert(!parseLine("\n", feed));
  assert(!parseLine("sem tabulacao", feed));
  assert(!parseLine("\thttp://a.pt/rss", feed));  // nome vazio

  // HTTPS so para sabemos.app; outros servidores tem de ser http://.
  assert(validUrl("http://exemplo.pt/feed.xml"));
  assert(validUrl("https://sabemos.app/rss.xml"));
  assert(!validUrl("https://exemplo.pt/feed.xml"));
  assert(!validUrl("ftp://exemplo.pt/feed.xml"));
  assert(!validUrl("http://"));
  assert(!validUrl("http://com espacos.pt"));
  assert(!parseLine("Mau\thttps://exemplo.pt/rss.xml", feed));

  // Escrita: nome<TAB>url<LF>, e recusa se nao couber.
  Feed out{};
  std::snprintf(out.name, sizeof(out.name), "%s", "Teste");
  std::snprintf(out.url, sizeof(out.url), "%s", "http://a.pt/rss");
  char line[96];
  assert(formatLine(out, line, sizeof(line)) == std::strlen("Teste\thttp://a.pt/rss\n"));
  assert(std::strcmp(line, "Teste\thttp://a.pt/rss\n") == 0);
  assert(formatLine(out, line, 4) == 0);

  // Lista: a base e sempre o Sabemos; acrescentar valida e evita repetidos.
  feedCount = 0;
  ensureDefaults();
  assert(feedCount == 1);
  assert(std::strcmp(active().name, "Sabemos") == 0);
  assert(add("Radio", "http://radio.pt/rss"));
  assert(!add("Repetido", "http://radio.pt/rss"));
  assert(!add("Mau", "https://exemplo.pt/rss"));
  assert(!add("", "http://x.pt/rss"));
  assert(feedCount == 2);

  // Escolher uma fonte passa-a para o topo (fica a ativa), o resto mantem a ordem.
  assert(add("Jornal", "http://jornal.pt/rss"));
  makeFirst(2);
  assert(std::strcmp(active().name, "Jornal") == 0);
  assert(std::strcmp(feeds[1].name, "Sabemos") == 0);
  assert(std::strcmp(feeds[2].name, "Radio") == 0);

  // Apagar: nunca fica vazia.
  assert(removeAt(1));                       // apaga Sabemos
  assert(feedCount == 2);
  assert(removeAt(1));                       // apaga Radio
  assert(feedCount == 1);
  assert(!removeAt(0));                      // a ultima fonte fica
  assert(feedCount == 1);
  assert(std::strcmp(active().name, "Jornal") == 0);

  // Lista cheia: MAX_FEEDS entradas e nao mais.
  feedCount = 0;
  ensureDefaults();
  char name[NAME_CAPACITY];
  char url[URL_CAPACITY];
  for (size_t i = feedCount; i < MAX_FEEDS; ++i) {
    std::snprintf(name, sizeof(name), "F%zu", i);
    std::snprintf(url, sizeof(url), "http://f%zu.pt/rss", i);
    assert(add(name, url));
  }
  assert(feedCount == MAX_FEEDS);
  assert(!add("Extra", "http://extra.pt/rss"));

  // Raizes de HTTPS: so os sites com raiz embutida no firmware.
  assert(rootFor("https://sabemos.app/rss.xml") == TlsRoot::Sabemos);
  assert(rootFor("https://feeds.finance.yahoo.com/rss/2.0/headline?s=SPY") == TlsRoot::DigiCertG2);
  assert(rootFor("https://query1.finance.yahoo.com/v8/finance/chart/SPY") == TlsRoot::DigiCertG2);
  assert(rootFor("https://feeds.bbci.co.uk/news/rss.xml") == TlsRoot::GlobalSignR3);
  assert(rootFor("https://ichef.bbci.co.uk/ace/standard/240/x.jpg") == TlsRoot::GlobalSignR3);
  assert(rootFor("https://SABEMOS.APP/rss.xml") == TlsRoot::Sabemos);       // host sem distincao de maiusculas
  assert(rootFor("https://evil-sabemos.app/rss.xml") == TlsRoot::None);     // dominio parecido, outro site
  assert(rootFor("https://sabemos.app.evil.pt/rss.xml") == TlsRoot::None);
  assert(rootFor("https://exemplo.pt/rss.xml") == TlsRoot::None);
  assert(rootFor("http://feeds.bbci.co.uk/news/rss.xml") == TlsRoot::None); // http nao usa raiz
  assert(validUrl("https://feeds.bbci.co.uk/news/rss.xml"));
  assert(validUrl("https://feeds.finance.yahoo.com/rss/2.0/headline?s=SPY&region=US&lang=en-US"));
  assert(!validUrl("https://exemplo.pt/rss.xml"));
  char host[96];
  assert(hostOf("https://Feeds.BBCI.co.uk:443/news/rss.xml", host, sizeof(host)));
  assert(std::strcmp(host, "feeds.bbci.co.uk") == 0);

  // Predefinidas: Mercado e Noticias acrescentam-se a uma lista antiga sem repetir.
  feedCount = 0;
  ensureDefaults();
  addBuiltins();
  assert(feedCount == 3);
  assert(std::strcmp(feeds[1].name, MARKET_NAME) == 0);
  assert(std::strcmp(feeds[2].name, NEWS_NAME) == 0);
  addBuiltins();
  assert(feedCount == 3);                    // segunda vez nao duplica
  assert(std::strcmp(active().name, DEFAULT_NAME) == 0);

  std::printf("PASS: lista de fontes (formato, validacao, raizes HTTPS, predefinidas, capacidade)\n");
  return 0;
}
