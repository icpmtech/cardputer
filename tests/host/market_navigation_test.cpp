#include <cassert>
#include <cstring>
#include <cstdio>
#include <string>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Sound.cpp"
#include "../../CardputerOS/Launcher.cpp"
#include "../../CardputerOS/SabemosFeed.cpp"
#include "../../CardputerOS/WifiVault.cpp"
#include "../../CardputerOS/Sabemos.cpp"
#include "../../CardputerOS/Pesquisa.cpp"
#include "../../CardputerOS/KeyboardTest.cpp"
#include "../../CardputerOS/Sensors.cpp"
#include "../../CardputerOS/SensorApps.cpp"
#include "../../CardputerOS/MemoryManager.cpp"
#include "../../CardputerOS/Storage.cpp"
#include "../../CardputerOS/Settings.cpp"
#include "../../CardputerOS/MarketJson.cpp"
#include "../../CardputerOS/MarketParser.cpp"
#include "../../CardputerOS/MarketFormat.cpp"
#include "../../CardputerOS/MarketCache.cpp"
#include "../../CardputerOS/MarketAlerts.cpp"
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
  {
    Sabemos::SabemosItem source{};
    std::memset(source.title, 'T', sizeof(source.title) - 1);
    std::memset(source.description, 'D', sizeof(source.description) - 1);
    std::memset(source.author, 'A', sizeof(source.author) - 1);
    std::snprintf(source.category, sizeof(source.category), "Categoria");
    std::snprintf(source.image, sizeof(source.image), "https://example.invalid/imagem");
    const auto compact = Market::marketNewsItem(source);
    assert(std::strcmp(compact.title, source.title) == 0);
    assert(std::strcmp(compact.description, source.description) == 0);
    assert(std::strcmp(compact.author, source.author) == 0);
  }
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
  assert(M5Cardputer.Display.lines[105].find("N: noticias (8)") != std::string::npos);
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
  assert(M5Cardputer.Display.lines[105].find("N: noticias (8)") != std::string::npos);
  press(keys);
  assert(M5Cardputer.Display.lines[25].find("Nome ou simbolo") != std::string::npos);

  // Sem noticias: mensagem clara em vez de uma lista vazia.
  Market::showDetailForTest(testQuote, testNews, 0);
  keys = {};
  keys.word = {'n'};
  press(keys);
  assert(M5Cardputer.Display.lines[36].find("Sem noticias para este simbolo.") !=
         std::string::npos);
  // Alertas de preco: formato do ficheiro (ida e volta) e limites.
  {
    MarketAlerts::resetForTest();
    MarketAlerts::PriceAlert list[2];
    std::snprintf(list[0].symbol, sizeof(list[0].symbol), "AAPL");
    list[0].above = 200.5;
    list[0].below = 150;
    list[0].belowTriggered = true;
    std::snprintf(list[1].symbol, sizeof(list[1].symbol), "BRK.B");
    list[1].above = 480;
    char text[256];
    const size_t length = MarketAlerts::serialize(list, 2, text, sizeof(text));
    assert(length > 0);
    assert(std::string(text) ==
           "cardputer-alertas v1\nAAPL;200.5;150;01\nBRK.B;480;0;00\n");
    MarketAlerts::PriceAlert parsed[4];
    assert(MarketAlerts::parse(text, parsed, 4) == 2);
    assert(std::strcmp(parsed[0].symbol, "AAPL") == 0 && parsed[0].above == 200.5 &&
           parsed[0].below == 150 && !parsed[0].aboveTriggered && parsed[0].belowTriggered);
    assert(std::strcmp(parsed[1].symbol, "BRK.B") == 0 && parsed[1].below == 0);
    // Cabecalho errado ou linhas estragadas: ignoradas, sem inventar alertas.
    assert(MarketAlerts::parse("outra coisa\nAAPL;1;2;00\n", parsed, 4) == 0);
    assert(MarketAlerts::parse("cardputer-alertas v1\nlixo\nX;0;0;00\nMSFT;300;0;00\n",
                               parsed, 4) == 1);
    assert(std::strcmp(parsed[0].symbol, "MSFT") == 0);
  }

  // Ecra de alerta: A abre, . e , escrevem o ponto decimal (nao sao setas),
  // ENTER guarda no microSD e a cotacao seguinte dispara o alerta com som.
  {
    MarketAlerts::resetForTest();
    SD.present = true;
    testMillis += 20000;
    SD.files.erase(MarketAlerts::ALERTS_PATH);
    Market::Quote alertQuote;
    std::snprintf(alertQuote.symbol, sizeof(alertQuote.symbol), "AAPL");
    alertQuote.price = 190;
    Market::showDetailForTest(alertQuote, testNews, 0);
    assert(M5Cardputer.Display.lines[105].find("A: alerta") != std::string::npos);
    keys = {};
    keys.word = {'a'};
    press(keys);
    assert(M5Cardputer.Display.lines[22].find("AAPL agora: 190.00") != std::string::npos);
    for (char c : std::string("200,5")) {
      keys = {};
      keys.word = {c};
      press(keys);
    }
    assert(M5Cardputer.Display.lines[65].find("200.5_") != std::string::npos);
    assert(M5Cardputer.Display.lines[65].find("avisa ao subir") != std::string::npos);
    keys = {};
    keys.enter = true;
    press(keys);
    assert(M5Cardputer.Display.lines[84].find("Acima de 200.50 guardado.") != std::string::npos);
    assert(SD.files.count(MarketAlerts::ALERTS_PATH) == 1);
    assert(SD.files[MarketAlerts::ALERTS_PATH]->content.find("AAPL;200.5;0;00") !=
           std::string::npos);
    // Um alvo abaixo do preco atual vira alerta "abaixo de".
    for (char c : std::string("150")) {
      keys = {};
      keys.word = {c};
      press(keys);
    }
    keys = {};
    keys.enter = true;
    press(keys);
    assert(M5Cardputer.Display.lines[84].find("Abaixo de 150.00") != std::string::npos);
    // BACKSPACE com o campo vazio volta a cotacao, que mostra os alertas.
    keys = {};
    keys.del = true;
    press(keys);
    assert(M5Cardputer.Display.lines[105].find("A: >200.50 <150.00") != std::string::npos);
    // Os alertas sobrevivem a um reinicio: voltam a ser lidos do microSD.
    MarketAlerts::resetForTest();
    assert(MarketAlerts::load(true));
    assert(MarketAlerts::find("AAPL") && MarketAlerts::find("AAPL")->above == 200.5);
    // Cotacao a subir sem chegar ao alvo: som de subida, sem aviso.
    Sound::clearTestTones();
    alertQuote.price = 195;
    Market::receiveQuoteForTest(alertQuote);
    size_t played = 0;
    const uint32_t* tones = Sound::testTones(played);
    assert(played == 2 && tones[0] < tones[1]);
    assert(M5Cardputer.Display.lines[94].find("ALERTA") == std::string::npos);
    // O preco passa o alvo: aviso no ecra, melodia de alerta e estado gravado.
    Sound::clearTestTones();
    alertQuote.price = 201;
    Market::receiveQuoteForTest(alertQuote);
    tones = Sound::testTones(played);
    assert(played == 3);
    assert(M5Cardputer.Display.lines[94].find("ALERTA AAPL >= 200.50!") != std::string::npos);
    assert(M5Cardputer.Display.lines[105].find(">200.50*") != std::string::npos);
    assert(SD.files[MarketAlerts::ALERTS_PATH]->content.find("AAPL;200.5;150;10") !=
           std::string::npos);
    // Ja disparado: nao repete enquanto nao for redefinido.
    assert(MarketAlerts::check("AAPL", 205) == MarketAlerts::Hit::None);
    assert(MarketAlerts::check("AAPL", 149) == MarketAlerts::Hit::Below);
    // Uma tecla limpa o aviso.
    keys = {};
    keys.word = {'q'};
    press(keys);
    assert(M5Cardputer.Display.lines[94].find("ALERTA") == std::string::npos);
    // X no ecra de alerta apaga os alertas do simbolo.
    keys = {};
    keys.word = {'a'};
    press(keys);
    keys = {};
    keys.word = {'x'};
    press(keys);
    assert(M5Cardputer.Display.lines[84].find("Alertas apagados.") != std::string::npos);
    assert(MarketAlerts::find("AAPL") == nullptr);
    keys = {};
    keys.del = true;
    press(keys);
  }

  // Som: ENTER/BACKSPACE/setas tocam; desligado nas Definicoes, fica mudo.
  {
    Sound::setNavigationEnabled(true);
    Sound::clearTestTones();
    keys = {};
    keys.word = {'n'};
    press(keys);
    keys = {};
    keys.word = {';'};
    press(keys);
    size_t toneCount = 0;
    Sound::testTones(toneCount);
    assert(toneCount >= 1);
    Sound::setNavigationEnabled(false);
    Sound::clearTestTones();
    keys = {};
    keys.word = {'.'};
    press(keys);
    keys = {};
    keys.del = true;
    press(keys);
    Sound::testTones(toneCount);
    assert(toneCount == 0);
    Sound::setNavigationEnabled(true);
  }
}
