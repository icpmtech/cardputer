#pragma once

#include <cstddef>
#include <M5Cardputer.h>
#include "FeedList.h"
#include "Navigation.h"
#include "SabemosFeed.h"

// Pesquisa nas fontes RSS guardadas no microSD (/feeds/lista.tsv), no aparelho
// e num servidor HTTP na rede local (pagina de pesquisa tipo Google).
namespace CardputerOS {
namespace Pesquisa {

constexpr size_t HIT_CAPACITY = 16;
constexpr size_t HIT_TITLE_CAPACITY = 120;
constexpr size_t HIT_DESCRIPTION_CAPACITY = 256;

// Um item de feed que contem todas as palavras pesquisadas. Texto em ASCII.
struct Hit {
  char feed[FeedList::NAME_CAPACITY];
  char title[HIT_TITLE_CAPACITY];
  char description[HIT_DESCRIPTION_CAPACITY];
};

// Junta a hits os itens de items que contem todas as palavras de query (sem
// distinguir maiusculas; acentos reduzidos a letra simples). Devolve o novo
// total de hits (no maximo hitCapacity).
size_t collectHits(const char* feedName, const Sabemos::SabemosItem* items,
                   size_t itemCount, const char* query, Hit* hits, size_t hitCount,
                   size_t hitCapacity);

// Pagina HTML do servidor: caixa de pesquisa e resultados. Devolve os bytes
// escritos em out (terminado em '\0'; trunca se nao couber).
// refresh = pagina a voltar a pedir-se sozinha (pesquisa ainda a decorrer).
// news = separador "Noticias" (todas as fontes, sem palavras).
size_t renderPage(const char* query, const Hit* hits, size_t hitCount, const char* status,
                  char* out, size_t capacity, bool refresh = false, bool news = false);

// Ecra da app (ARDUINO).
void openPesquisa();
// Volta ao ecra mantendo a vista e os resultados (ex.: depois de configurar o Wi-Fi).
void resume();
void update();
bool wantsTextInput();
void processPesquisaKeys(const Keyboard_Class::KeysState& keys);
void handleDirection(Direction direction);
// Recua um passo (detalhe -> resultados -> escrita). false = sair para o menu.
bool handleBack();
// Para o servidor HTTP ao sair da app.
void close();

}  // namespace Pesquisa
}  // namespace CardputerOS
