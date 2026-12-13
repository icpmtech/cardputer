#include <cassert>
#include <cstdio>
#include <string>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Launcher.cpp"
#include "../../CardputerOS/SabemosFeed.cpp"
#include "../../CardputerOS/Sabemos.cpp"
#include "../../CardputerOS/KeyboardTest.cpp"
#include "../../CardputerOS/Sensors.cpp"
#include "../../CardputerOS/Storage.cpp"
#include "../../CardputerOS/Settings.cpp"
#include "../../CardputerOS/MarketJson.cpp"
#include "../../CardputerOS/MarketParser.cpp"
#include "../../CardputerOS/MarketFormat.cpp"
#include "../../CardputerOS/MarketCache.cpp"
#include "../../CardputerOS/MarketApi.cpp"
#include "../../CardputerOS/Market.cpp"
#include "../../CardputerOS/CardputerOS.cpp"

int main() {
  using namespace CardputerOS;
  setup();
  handleKey('m');
  assert(currentScreen() == Screen::Market);
  assert(M5Cardputer.Display.lines[25].find("Nome ou simbolo") != std::string::npos);

  // Escrever um texto de pesquisa, letra a letra, como o teclado faz.
  Keyboard_Class::KeysState keys;
  for (char c : std::string("aapl")) {
    keys.word = {c};
    processKeys(keys, true);
  }
  keys = {};
  processKeys(keys, false);
  assert(M5Cardputer.Display.lines[43].find("aapl") != std::string::npos);

  // Backspace apaga um caracter de cada vez, sem sair da pesquisa.
  keys.del = true;
  processKeys(keys, true);
  keys = {};
  processKeys(keys, false);
  assert(M5Cardputer.Display.lines[43].find("aap") != std::string::npos);

  // Sem o ambiente Arduino, pesquisar mostra o aviso em vez de travar.
  keys = {};
  keys.enter = true;
  processKeys(keys, true);
  keys = {};
  processKeys(keys, false);
  assert(M5Cardputer.Display.lines[32].find("requer Wi-Fi no Cardputer") !=
         std::string::npos);

  // Backspace no erro volta a pesquisa, preservando o texto escrito.
  keys.del = true;
  processKeys(keys, true);
  keys = {};
  processKeys(keys, false);
  assert(M5Cardputer.Display.lines[43].find("aap") != std::string::npos);

  // Apagar tudo e Backspace outra vez sai para o menu.
  keys.del = true;
  processKeys(keys, true);
  processKeys(keys, true);
  processKeys(keys, true);
  keys = {};
  processKeys(keys, false);
  assert(M5Cardputer.Display.lines[43].find("aap") == std::string::npos);
  keys.del = true;
  processKeys(keys, true);
  assert(currentScreen() == Screen::Menu);

  // Fn+Backspace sai para o menu a partir de qualquer fase da app.
  handleKey('m');
  assert(currentScreen() == Screen::Market);
  keys = {};
  keys.fn = true;
  keys.del = true;
  processKeys(keys, true);
  assert(currentScreen() == Screen::Menu);
  // Noticias: lista navegavel com setas, ENTER abre o artigo e BACKSPACE
  // recua artigo -> lista -> cotacao.
  handleKey('m');
  assert(currentScreen() == Screen::Market);
  Market::Quote testQuote;
  std::snprintf(testQuote.symbol, sizeof(testQuote.symbol), "AAPL");
  std::snprintf(testQuote.name, sizeof(testQuote.name), "Apple Inc.");
  Sabemos::SabemosItem testNews[9] = {};
  for (int i = 0; i < 9; ++i) {
    std::snprintf(testNews[i].title, sizeof(testNews[i].title),
                  "Titulo %d da noticia com um texto longo que nao cabe numa linha", i + 1);
    std::snprintf(testNews[i].description, sizeof(testNews[i].description),
                  "Resumo %d: primeira frase do resumo. Segunda frase do resumo que continua. "
                  "Terceira frase para obrigar a rolar o texto no ecra pequeno do Cardputer. "
                  "Quarta frase longa. Quinta frase longa. Sexta frase com mais palavras ainda. "
                  "Setima frase que ja passa do limite do buffer do resumo. Fim %d.",
                  i + 1, i + 1);
    std::snprintf(testNews[i].author, sizeof(testNews[i].author), "Agencia %d", i + 1);
  }
  // Mais itens do que a capacidade: so os primeiros MAX_SABEMOS_ITEMS ficam.
  Market::showDetailForTest(testQuote, testNews, 9);
  assert(M5Cardputer.Display.lines[115].find("N: noticias (8)") != std::string::npos);
  auto press = [&](Keyboard_Class::KeysState pressed) {
    processKeys(pressed, true);
    Keyboard_Class::KeysState released;
    processKeys(released, false);
  };
  keys = {};
  keys.word = {'n'};
  press(keys);
  assert(M5Cardputer.Display.lines[21].find("noticia 1 de 8") != std::string::npos);
  assert(M5Cardputer.Display.lines[32].find("> Titulo 1") != std::string::npos);
  assert(M5Cardputer.Display.lines[44].find("  Titulo 2") != std::string::npos);
  // Seta para baixo ate a 8.a noticia: a lista desloca-se (7 linhas visiveis).
  for (int i = 0; i < 9; ++i) {
    keys = {};
    keys.word = {'.'};
    press(keys);
  }
  assert(M5Cardputer.Display.lines[21].find("noticia 8 de 8") != std::string::npos);
  assert(M5Cardputer.Display.lines[32].find("Titulo 2") != std::string::npos);
  assert(M5Cardputer.Display.lines[104].find("> Titulo 8") != std::string::npos);
  keys = {};
  keys.word = {';'};
  press(keys);
  assert(M5Cardputer.Display.lines[92].find("> Titulo 7") != std::string::npos);
  // ENTER abre o artigo com titulo completo, fonte e resumo.
  keys = {};
  keys.enter = true;
  press(keys);
  assert(M5Cardputer.Display.lines[21].find("Titulo 7 da noticia") != std::string::npos);
  assert(M5Cardputer.Display.lines[31].find("nao cabe numa linha") != std::string::npos);
  assert(M5Cardputer.Display.lines[41].find("AAPL 7/8 | Agencia 7") != std::string::npos);
  assert(M5Cardputer.Display.lines[53].find("Resumo 7") != std::string::npos);
  // Seta para baixo rola o resumo.
  keys = {};
  keys.word = {'.'};
  press(keys);
  assert(M5Cardputer.Display.lines[53].find("Resumo 7") == std::string::npos);
  // BACKSPACE: artigo -> lista (selecao mantida) -> cotacao -> pesquisa.
  keys = {};
  keys.del = true;
  press(keys);
  assert(M5Cardputer.Display.lines[92].find("> Titulo 7") != std::string::npos);
  press(keys);
  assert(M5Cardputer.Display.lines[115].find("N: noticias (8)") != std::string::npos);
  press(keys);
  assert(M5Cardputer.Display.lines[25].find("Nome ou simbolo") != std::string::npos);

  // Sem noticias: mensagem clara em vez de uma lista vazia.
  Market::showDetailForTest(testQuote, testNews, 0);
  keys = {};
  keys.word = {'n'};
  press(keys);
  assert(M5Cardputer.Display.lines[36].find("Sem noticias para este simbolo.") !=
         std::string::npos);
}
