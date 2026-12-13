#include <cassert>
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
}
