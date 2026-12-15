// Testa a logica de pesquisa nas fontes RSS (Pesquisa.cpp): correspondencia
// de palavras sem maiusculas nem acentos, limite de resultados e a pagina HTML
// do servidor (escape de HTML e truncagem).
#include "Pesquisa.h"
#include "SabemosFeed.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace CardputerOS;
using namespace CardputerOS::Pesquisa;

namespace {

Sabemos::SabemosItem makeItem(const char* title, const char* description) {
  Sabemos::SabemosItem item = {};
  std::snprintf(item.title, sizeof(item.title), "%s", title);
  std::snprintf(item.description, sizeof(item.description), "%s", description);
  return item;
}

}  // namespace

int main() {
  Sabemos::SabemosItem items[3] = {
      makeItem("Eleições em Lisboa", "A votação decorre hoje, em todo o país."),
      makeItem("Mercado fecha em alta", "O índice SPY subiu 2% no dia."),
      makeItem("Concerto no Porto", "Orquestra toca na Casa da Música."),
  };

  Hit hits[HIT_CAPACITY];
  size_t count = 0;

  // Acentos e maiusculas nao contam: "eleicoes" encontra "Eleições".
  count = collectHits("Noticias", items, 3, "eleicoes", hits, 0, HIT_CAPACITY);
  assert(count == 1);
  assert(std::strcmp(hits[0].title, "Eleicoes em Lisboa") == 0);
  assert(std::strcmp(hits[0].feed, "Noticias") == 0);

  // Maiusculas na pesquisa tambem.
  count = collectHits("Noticias", items, 3, "LISBOA", hits, 0, HIT_CAPACITY);
  assert(count == 1);

  // Todas as palavras tem de existir (titulo ou descricao).
  count = collectHits("Sabemos", items, 3, "lisboa votacao", hits, 0, HIT_CAPACITY);
  assert(count == 1);
  count = collectHits("Sabemos", items, 3, "lisboa porto", hits, 0, HIT_CAPACITY);
  assert(count == 0);

  // Sem correspondencia: nada.
  count = collectHits("Sabemos", items, 3, "futebol", hits, 0, HIT_CAPACITY);
  assert(count == 0);

  // Pesquisa vazia nao devolve tudo.
  count = collectHits("Sabemos", items, 3, "   ", hits, 0, HIT_CAPACITY);
  assert(count == 0);

  // Acrescenta a hits existentes e respeita a capacidade.
  count = collectHits("A", items, 3, "decorre", hits, 0, HIT_CAPACITY);
  assert(count == 1);
  // Com um resultado ja la, acrescenta o seguinte e para na capacidade.
  count = collectHits("B", items, 3, "lisboa", hits, count, 2);
  assert(count == 2);
  count = collectHits("C", items, 3, "lisboa", hits, count, 2);
  assert(count == 2);
  count = collectHits("C", items, 3, "o", hits, 0, 1);
  assert(count == 1);

  // Pagina: escreve a pesquisa escapada e os resultados.
  Hit page_hits[1];
  std::snprintf(page_hits[0].feed, sizeof(page_hits[0].feed), "Sabemos");
  std::snprintf(page_hits[0].title, sizeof(page_hits[0].title), "A <b>x</b> & y");
  std::snprintf(page_hits[0].description, sizeof(page_hits[0].description),
                "Texto \"citado\" 'aqui'");
  char html[4096];
  const size_t length = renderPage("a<q>", page_hits, 1, "1 resultado.", html, sizeof(html));
  assert(length > 0 && length < sizeof(html));
  assert(std::strstr(html, "value=\"a&lt;q&gt;\"") != nullptr);
  assert(std::strstr(html, "A &lt;b&gt;x&lt;/b&gt; &amp; y") != nullptr);
  assert(std::strstr(html, "Texto &quot;citado&quot; &#39;aqui&#39;") != nullptr);
  assert(std::strstr(html, "<b>x</b>") == nullptr);
  assert(std::strstr(html, "1 resultado.") != nullptr);
  assert(std::strstr(html, "</html>") != nullptr);

  // Sem resultados: pagina sem artigos, com o formulario.
  const size_t empty = renderPage("", nullptr, 0, "", html, sizeof(html));
  assert(empty > 0);
  assert(std::strstr(html, "<article>") == nullptr);
  assert(std::strstr(html, "name=\"q\"") != nullptr);

  // Buffer pequeno: trunca sem estourar e termina em '\0'.
  char tiny[64];
  const size_t small = renderPage("x", page_hits, 1, "", tiny, sizeof(tiny));
  assert(small < sizeof(tiny));
  assert(std::strlen(tiny) == small);

  std::puts("pesquisa_test: OK");
  return 0;
}
