#pragma once
#include "MarketTypes.h"
#include "SabemosFeed.h"
#include "Navigation.h"
#include <M5Cardputer.h>

// App Mercado: pesquisa um instrumento, mostra a cotacao, o grafico do
// ultimo mes e noticias recentes. Usa o Wi-Fi ja ligado (Sabemos ou
// Definicoes); nao gere nenhuma ligacao propria. So orquestra MarketApi
// (rede) e MarketCache (microSD) atraves das suas interfaces, sem conhecer
// HTTP nem o formato do ficheiro de cache.
namespace CardputerOS {
namespace Market {
void open();
void close();
void processMarketKeys(const Keyboard_Class::KeysState& keys);
void handleDirection(Direction direction);
void update();
// Volta ao Mercado depois de configurar o Wi-Fi (ver Sabemos::openWifiSettingsFromMarket).
void resume();
// true enquanto um campo de texto esta ativo (pesquisa, preco do alerta):
// nessa altura ; , . / sao texto e nao setas.
bool wantsTextInput();
#ifndef ARDUINO
// Apenas para testes no PC: mostra o detalhe com uma cotacao e noticias dadas.
void showDetailForTest(const Quote& testQuote, const Sabemos::SabemosItem* testNews,
                       size_t testNewsCount);
// Apenas para testes no PC: simula a chegada de uma cotacao nova (som e alertas).
void receiveQuoteForTest(const Quote& testQuote);
#endif
}
}
