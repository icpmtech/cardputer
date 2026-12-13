#include "Market.h"
#include "MarketApi.h"
#include "MarketCache.h"
#include "SabemosFeed.h"
#include "Navigation.h"
#include "Ui.h"
#include "DebugLog.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

#ifdef ARDUINO
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace CardputerOS {
namespace Market {
using namespace Ui;
namespace {

constexpr size_t QUERY_CAPACITY = 40;
constexpr uint32_t LIVE_REFRESH_INTERVAL_MS = 15000;
enum class Phase {
  SearchInput, Searching, Results, Loading, Detail, NoWifi, Error
};

Phase phase = Phase::SearchInput;
char queryInput[QUERY_CAPACITY + 1] = {};
size_t queryLength = 0;
SearchResult results[MAX_SEARCH_RESULTS] = {};
size_t resultCount = 0;
size_t selectedResult = 0;
Quote quote;
bool quoteFromCache = false;
bool lastFailureWasDetail = false;
bool showNews = false;
bool liveMode = false;
uint32_t lastLiveFetch = 0;
Sabemos::SabemosItem news[Sabemos::MAX_SABEMOS_ITEMS] = {};
size_t newsCount = 0;
// Noticias como lista navegavel: setas escolhem, ENTER abre o artigo
// (titulo completo, fonte e resumo com rolagem), BACKSPACE volta atras.
constexpr size_t NEWS_VISIBLE_ROWS = 7;
constexpr int NEWS_ARTICLE_ROWS = 6;
size_t selectedNews = 0;
size_t newsListTop = 0;
bool newsArticleOpen = false;
size_t newsArticleScroll = 0;
bool newsFailed = false;
char errorText[80] = {};
char activeTicker[TICKER_CAPACITY] = {};

#ifdef ARDUINO
portMUX_TYPE marketFetchMux = portMUX_INITIALIZER_UNLOCKED;
bool marketFetchFinished = false;
bool marketFetchSucceeded = false;
char marketFetchError[80] = {};
char taskTicker[TICKER_CAPACITY] = {};
char taskQuery[QUERY_CAPACITY + 1] = {};
SearchResult pendingResults[MAX_SEARCH_RESULTS] = {};
size_t pendingResultCount = 0;
Quote pendingQuote;
Sabemos::SabemosItem pendingNews[Sabemos::MAX_SABEMOS_ITEMS] = {};
size_t pendingNewsCount = 0;
bool pendingNewsFailed = false;

// Atualizacao automatica: estado proprio, separado do da pesquisa/detalhe
// manual, para o relogio periodico nunca interferir com um pedido manual
// em curso (e vice-versa).
portMUX_TYPE liveFetchMux = portMUX_INITIALIZER_UNLOCKED;
bool liveFetchInProgress = false;
bool liveFetchFinished = false;
bool liveFetchSucceeded = false;
char liveTaskTicker[TICKER_CAPACITY] = {};
Quote pendingLiveQuote;
#endif

void draw();

// Converte um volume de titulos para um texto compacto (ex: "41.3M").
// Pura: nao depende do Arduino, para poder ser testada sem hardware.
void formatVolume(double volume, char* out, size_t capacity) {
  if (!out || capacity == 0) return;
  if (volume <= 0) {
    std::snprintf(out, capacity, "indisponivel");
  } else if (volume >= 1e9) {
    std::snprintf(out, capacity, "%.1fB", volume / 1e9);
  } else if (volume >= 1e6) {
    std::snprintf(out, capacity, "%.1fM", volume / 1e6);
  } else if (volume >= 1e3) {
    std::snprintf(out, capacity, "%.1fK", volume / 1e3);
  } else {
    std::snprintf(out, capacity, "%.0f", volume);
  }
}

#ifdef ARDUINO
void marketSearchTask(void*) {
  // Buffers grandes como "static" (nao na pilha da tarefa): a tarefa tem
  // poucos KB e dois HTTPS sequenciais (abaixo, na tarefa de detalhe)
  // ja deixam pouca folga.
  static SearchResult localResults[MAX_SEARCH_RESULTS];
  for (SearchResult& r : localResults) r = SearchResult{};
  size_t localCount = 0;
  char localError[80] = {};
  bool succeeded = false;
  int httpStatus = 0;
  const MarketApi::Error error =
    MarketApi::search(taskQuery, localResults, MAX_SEARCH_RESULTS, localCount, httpStatus);
  if (error == MarketApi::Error::None) {
    succeeded = true;
  } else {
    MarketApi::formatMessage(error, httpStatus, localError, sizeof(localError));
    CPOS_LOGE("mercado", "pesquisa falhou: %s", localError);
  }
  portENTER_CRITICAL(&marketFetchMux);
  if (succeeded) {
    std::memcpy(pendingResults, localResults, sizeof(localResults));
    pendingResultCount = localCount;
  }
  std::snprintf(marketFetchError, sizeof(marketFetchError), "%s", localError);
  marketFetchSucceeded = succeeded;
  marketFetchFinished = true;
  portEXIT_CRITICAL(&marketFetchMux);
  vTaskDelete(nullptr);
}

void marketDetailTask(void*) {
  // "static": a cotacao e ate 8 noticias ocupam quase 4 KB, e esta tarefa
  // ainda faz dois pedidos HTTPS sequenciais (cada um com o seu proprio
  // WiFiClientSecure/HTTPClient); na pilha da tarefa, isso esgotava-a e
  // reiniciava o ESP32 a meio do pedido (ecra preto).
  static Quote localQuote;
  static Sabemos::SabemosItem localNews[Sabemos::MAX_SABEMOS_ITEMS];
  localQuote = Quote{};
  for (Sabemos::SabemosItem& item : localNews) item = Sabemos::SabemosItem{};
  size_t localNewsCount = 0;
  bool localNewsFailed = false;
  char localError[80] = {};
  bool succeeded = false;
  int httpStatus = 0;
  const MarketApi::Error quoteError = MarketApi::fetchQuote(taskTicker, localQuote, httpStatus);
  if (quoteError == MarketApi::Error::None) {
    succeeded = true;
    // As noticias sao um extra: uma falha aqui nao invalida a cotacao obtida.
    int newsStatus = 0;
    const MarketApi::Error newsError = MarketApi::fetchNews(
      taskTicker, localNews, Sabemos::MAX_SABEMOS_ITEMS, localNewsCount, newsStatus);
    if (newsError != MarketApi::Error::None) {
      localNewsFailed = true;
      char newsMessage[80] = {};
      MarketApi::formatMessage(newsError, newsStatus, newsMessage, sizeof(newsMessage));
      CPOS_LOGW("mercado", "noticias falharam: %s", newsMessage);
    }
  } else {
    MarketApi::formatMessage(quoteError, httpStatus, localError, sizeof(localError));
    CPOS_LOGE("mercado", "cotacao falhou: %s", localError);
  }
  portENTER_CRITICAL(&marketFetchMux);
  if (succeeded) {
    pendingQuote = localQuote;
    std::memcpy(pendingNews, localNews, sizeof(localNews));
    pendingNewsCount = localNewsCount;
    pendingNewsFailed = localNewsFailed;
  }
  std::snprintf(marketFetchError, sizeof(marketFetchError), "%s", localError);
  marketFetchSucceeded = succeeded;
  marketFetchFinished = true;
  portEXIT_CRITICAL(&marketFetchMux);
  vTaskDelete(nullptr);
}

// So atualiza a cotacao (sem noticias): a atualizacao automatica e para o
// preco mudar com frequencia; as noticias nao precisam de ser repetidas a
// cada 15 segundos.
void marketLiveTask(void*) {
  static Quote localQuote;
  localQuote = Quote{};
  int httpStatus = 0;
  const bool succeeded =
    MarketApi::fetchQuote(liveTaskTicker, localQuote, httpStatus) == MarketApi::Error::None;
  portENTER_CRITICAL(&liveFetchMux);
  if (succeeded) pendingLiveQuote = localQuote;
  liveFetchSucceeded = succeeded;
  liveFetchFinished = true;
  portEXIT_CRITICAL(&liveFetchMux);
  vTaskDelete(nullptr);
}

void startLiveFetch() {
  if (liveFetchInProgress) return;
  std::snprintf(liveTaskTicker, sizeof(liveTaskTicker), "%s", activeTicker);
  portENTER_CRITICAL(&liveFetchMux);
  liveFetchFinished = false;
  liveFetchSucceeded = false;
  portEXIT_CRITICAL(&liveFetchMux);
  lastLiveFetch = millis();
  if (xTaskCreate(marketLiveTask, "market-live", 10240, nullptr, 1, nullptr) == pdPASS) {
    liveFetchInProgress = true;
  }
}

// Verifica se um pedido automatico terminou e, se for a vez, inicia o
// seguinte. So corre com o ecra de cotacao aberto.
void updateLiveRefresh() {
  if (liveFetchInProgress) {
    bool finished = false;
    bool succeeded = false;
    portENTER_CRITICAL(&liveFetchMux);
    finished = liveFetchFinished;
    succeeded = liveFetchSucceeded;
    if (finished && succeeded) quote = pendingLiveQuote;
    portEXIT_CRITICAL(&liveFetchMux);
    if (finished) {
      liveFetchInProgress = false;
      if (succeeded) {
        quoteFromCache = false;
        MarketCache::save(quote.symbol[0] ? quote.symbol : activeTicker, quote);
        draw();
      }
      // Uma falha pontual nao desliga o modo automatico; tenta-se de novo
      // no proximo intervalo, mantendo o ultimo preco valido no ecra.
    }
  }
  if (liveMode && !liveFetchInProgress &&
      static_cast<uint32_t>(millis() - lastLiveFetch) >= LIVE_REFRESH_INTERVAL_MS) {
    startLiveFetch();
  }
}
#endif

void startSearch() {
  if (!queryLength) {
    std::snprintf(errorText, sizeof(errorText), "Escreva um nome ou simbolo.");
    draw();
    return;
  }
#ifdef ARDUINO
  if (WiFi.status() != WL_CONNECTED) {
    phase = Phase::NoWifi;
    draw();
    return;
  }
  std::snprintf(taskQuery, sizeof(taskQuery), "%s", queryInput);
  portENTER_CRITICAL(&marketFetchMux);
  marketFetchFinished = false;
  marketFetchSucceeded = false;
  marketFetchError[0] = '\0';
  portEXIT_CRITICAL(&marketFetchMux);
  phase = Phase::Searching;
  if (xTaskCreate(marketSearchTask, "market-search", 10240, nullptr, 1, nullptr) != pdPASS) {
    phase = Phase::Error;
    lastFailureWasDetail = false;
    std::snprintf(errorText, sizeof(errorText), "Sem memoria para pesquisar.");
  }
#else
  phase = Phase::Error;
  lastFailureWasDetail = false;
  std::snprintf(errorText, sizeof(errorText), "Mercado requer Wi-Fi no Cardputer.");
#endif
  draw();
}

void startDetail(const char* ticker) {
  // Atualizar manualmente (R) o mesmo simbolo nao desliga o modo automatico;
  // escolher outro simbolo comeca sempre com o modo automatico desligado.
  const bool sameTicker = activeTicker[0] && std::strcmp(activeTicker, ticker) == 0;
  std::snprintf(activeTicker, sizeof(activeTicker), "%s", ticker);
  if (!sameTicker) {
    liveMode = false;
    lastLiveFetch = 0;
  }
#ifdef ARDUINO
  liveFetchInProgress = false;
  if (WiFi.status() != WL_CONNECTED) {
    Quote cached;
    if (MarketCache::load(ticker, cached)) {
      quote = cached;
      quoteFromCache = true;
      newsCount = 0;
      showNews = false;
      phase = Phase::Detail;
    } else {
      phase = Phase::NoWifi;
    }
    draw();
    return;
  }
  std::snprintf(taskTicker, sizeof(taskTicker), "%s", ticker);
  portENTER_CRITICAL(&marketFetchMux);
  marketFetchFinished = false;
  marketFetchSucceeded = false;
  marketFetchError[0] = '\0';
  portEXIT_CRITICAL(&marketFetchMux);
  phase = Phase::Loading;
  if (xTaskCreate(marketDetailTask, "market-detail", 12288, nullptr, 1, nullptr) != pdPASS) {
    phase = Phase::Error;
    lastFailureWasDetail = true;
    std::snprintf(errorText, sizeof(errorText), "Sem memoria para obter a cotacao.");
  }
#else
  phase = Phase::Error;
  lastFailureWasDetail = true;
  std::snprintf(errorText, sizeof(errorText), "Mercado requer Wi-Fi no Cardputer.");
#endif
  draw();
}

void drawChart(int x, int y, int width, int height) {
  auto& display = M5Cardputer.Display;
  display.fillRect(x, y, width, height, UI_SURFACE);
  if (quote.closeCount < 2) {
    display.setCursor(x + 4, y + height / 2 - 4);
    display.print("Sem historico suficiente.");
    return;
  }
  double minClose = quote.closes[0];
  double maxClose = quote.closes[0];
  for (size_t i = 1; i < quote.closeCount; ++i) {
    if (quote.closes[i] < minClose) minClose = quote.closes[i];
    if (quote.closes[i] > maxClose) maxClose = quote.closes[i];
  }
  if (maxClose <= minClose) maxClose = minClose + 1;
  int previousX = x;
  int previousY = y + height - 1;
  for (size_t i = 0; i < quote.closeCount; ++i) {
    const int plotX = x + static_cast<int>(
      static_cast<double>(i) * (width - 1) / static_cast<double>(quote.closeCount - 1));
    const double ratio = (quote.closes[i] - minClose) / (maxClose - minClose);
    const int plotY = y + height - 1 - static_cast<int>(ratio * (height - 1));
    if (i) display.drawLine(previousX, previousY, plotX, plotY, UI_ACCENT);
    previousX = plotX;
    previousY = plotY;
  }
}

void resetNewsNavigation() {
  selectedNews = 0;
  newsListTop = 0;
  newsArticleOpen = false;
  newsArticleScroll = 0;
}

void drawNewsArticle() {
  frame("MERCADO | NOTICIA", "setas rolar  BACK lista");
  if (selectedNews >= newsCount) return;
  auto& display = M5Cardputer.Display;
  const Sabemos::SabemosItem& item = news[selectedNews];
  char titleLines[3][40] = {};
  const int titleCount = Sabemos::wrapSabemosText(item.title, titleLines, 3);
  int y = 21;
  display.setTextColor(UI_ACCENT, UI_BACKGROUND);
  for (int i = 0; i < titleCount; ++i) {
    display.setCursor(3, y);
    display.print(titleLines[i]);
    y += 10;
  }
  char metadata[40];
  std::snprintf(metadata, sizeof(metadata), "%s %u/%u%s%.24s", quote.symbol,
                static_cast<unsigned>(selectedNews + 1), static_cast<unsigned>(newsCount),
                item.author[0] ? " | " : "", item.author);
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, y);
  display.print(metadata);
  y += 12;

  char summaryLines[8][40] = {};
  const int summaryCount = Sabemos::wrapSabemosText(item.description, summaryLines, 8);
  const int rows = std::max(1, std::min(NEWS_ARTICLE_ROWS, (113 - y) / 10));
  const size_t maxScroll = summaryCount > rows ? static_cast<size_t>(summaryCount - rows) : 0;
  if (newsArticleScroll > maxScroll) newsArticleScroll = maxScroll;
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  if (!summaryCount) {
    display.setCursor(3, y);
    display.print("(sem resumo nesta noticia)");
  }
  for (int row = 0; row < rows; ++row) {
    const size_t line = newsArticleScroll + static_cast<size_t>(row);
    if (line >= static_cast<size_t>(summaryCount)) break;
    display.setCursor(3, y + row * 10);
    display.print(summaryLines[line]);
  }
  if (maxScroll) {
    display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
    display.setCursor(228, y);
    display.print(newsArticleScroll ? "^" : " ");
    display.setCursor(228, y + (rows - 1) * 10);
    display.print(newsArticleScroll < maxScroll ? "v" : " ");
  }
}

void drawNewsList() {
  frame("MERCADO | NOTICIAS", newsCount ? "setas ENTER abrir BACK cotacao"
                                        : "N cotacao  R atualizar  BACK");
  auto& display = M5Cardputer.Display;
  char header[40];
  if (newsCount) {
    std::snprintf(header, sizeof(header), "%s - noticia %u de %u", quote.symbol,
                  static_cast<unsigned>(selectedNews + 1),
                  static_cast<unsigned>(newsCount));
  } else {
    std::snprintf(header, sizeof(header), "%s - noticias", quote.symbol);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 21);
  display.print(header);
  if (!newsCount) {
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, 36);
    if (quoteFromCache) display.print("Cotacao em cache: sem noticias.");
    else if (newsFailed) display.print("Nao foi possivel obter noticias.");
    else display.print("Sem noticias para este simbolo.");
    display.setCursor(3, 48);
    display.print("R: tentar de novo");
    return;
  }
  for (size_t row = 0; row < NEWS_VISIBLE_ROWS; ++row) {
    const size_t index = newsListTop + row;
    if (index >= newsCount) break;
    const bool selected = index == selectedNews;
    char line[40];
    std::snprintf(line, sizeof(line), "%s%.36s", selected ? "> " : "  ", news[index].title);
    display.setTextColor(selected ? UI_ACCENT : UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, 32 + static_cast<int>(row) * 12);
    display.print(line);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  if (newsListTop) {
    display.setCursor(228, 32);
    display.print("^");
  }
  if (newsListTop + NEWS_VISIBLE_ROWS < newsCount) {
    display.setCursor(228, 32 + static_cast<int>(NEWS_VISIBLE_ROWS - 1) * 12);
    display.print("v");
  }
}

void drawDetail() {
  if (showNews) {
    if (newsArticleOpen) drawNewsArticle();
    else drawNewsList();
    return;
  }
  frame("MERCADO | COTACAO", "N noticias R atualiz L auto BACK");
  auto& display = M5Cardputer.Display;
  char header[40];
  std::snprintf(header, sizeof(header), "%s - %s", quote.symbol, quote.name);
  display.setCursor(3, 21);
  display.print(displayName(String(header), 37));

  display.setCursor(3, 32);
  display.setTextColor(quote.changePercent >= 0 ? UI_POSITIVE : UI_NEGATIVE, UI_BACKGROUND);
  display.printf("%.2f %s   %+.2f%%", quote.price, quote.currency, quote.changePercent);
  if (liveMode) {
    const uint32_t elapsed = static_cast<uint32_t>(millis() - lastLiveFetch);
    const uint32_t remaining = elapsed >= LIVE_REFRESH_INTERVAL_MS
      ? 0 : (LIVE_REFRESH_INTERVAL_MS - elapsed) / 1000;
    display.setTextColor(UI_ACCENT, UI_BACKGROUND);
    display.setCursor(175, 32);
    display.printf("AUTO %us", static_cast<unsigned>(remaining));
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 43);
  display.printf("Dia: %.2f - %.2f", quote.dayLow, quote.dayHigh);
  display.setCursor(3, 54);
  display.printf("52 sem: %.2f - %.2f", quote.weekLow52, quote.weekHigh52);

  drawChart(40, 64, 193, 34);
  double minClose = quote.closeCount ? quote.closes[0] : 0.0;
  double maxClose = minClose;
  for (size_t i = 1; i < quote.closeCount; ++i) {
    if (quote.closes[i] < minClose) minClose = quote.closes[i];
    if (quote.closes[i] > maxClose) maxClose = quote.closes[i];
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 64);
  display.printf("%.1f", maxClose);
  display.setCursor(3, 90);
  display.printf("%.1f", minClose);

  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 104);
  char volumeText[20];
  formatVolume(quote.volume, volumeText, sizeof(volumeText));
  display.printf("Vol: %s", volumeText);
  display.setCursor(140, 104);
  display.print(quoteFromCache ? "Dados: em cache" : "Dados: ao vivo");
  display.setCursor(3, 115);
  if (newsFailed && !newsCount) display.print("N: noticias (falharam)");
  else display.printf("N: noticias (%u)", static_cast<unsigned>(newsCount));
}

void draw() {
  if (phase == Phase::SearchInput) {
    frame("MERCADO | PESQUISA", "ENTER pesquisar  BACKSPACE menu");
    auto& display = M5Cardputer.Display;
    display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
    display.setCursor(3, 25);
    display.print("Nome ou simbolo (ex: AAPL):");
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, 43);
    display.print(queryInput);
    if (errorText[0]) {
      display.setTextColor(UI_ACCENT, UI_BACKGROUND);
      display.setCursor(3, 62);
      display.print(errorText);
    }
  } else if (phase == Phase::Searching) {
    frame("MERCADO | A PESQUISAR", "BACKSPACE: aguardar");
    M5Cardputer.Display.setCursor(3, 32);
    M5Cardputer.Display.print("A pesquisar...");
  } else if (phase == Phase::Results) {
    frame("MERCADO | RESULTADOS", "setas ENTER escolher BACK voltar");
    auto& display = M5Cardputer.Display;
    if (!resultCount) {
      display.setCursor(3, 30);
      display.print("Sem resultados.");
      display.setCursor(3, 44);
      char hint[40];
      std::snprintf(hint, sizeof(hint), "ENTER: usar \"%.20s\" como simbolo", queryInput);
      display.print(hint);
    } else {
      for (size_t i = 0; i < resultCount; ++i) {
        display.setTextColor(i == selectedResult ? UI_ACCENT : UI_TEXT, UI_BACKGROUND);
        display.setCursor(3, 22 + static_cast<int>(i) * 15);
        char line[48];
        std::snprintf(line, sizeof(line), "%s %s - %.24s",
                      i == selectedResult ? ">" : " ", results[i].symbol, results[i].name);
        display.print(displayName(String(line), 44));
      }
    }
  } else if (phase == Phase::Loading) {
    frame("MERCADO | A CARREGAR", "BACKSPACE: aguardar");
    M5Cardputer.Display.setCursor(3, 32);
    M5Cardputer.Display.print("A obter cotacao e noticias...");
  } else if (phase == Phase::Detail) {
    drawDetail();
  } else if (phase == Phase::NoWifi) {
    frame("MERCADO | SEM WI-FI", "BACKSPACE: pesquisa");
    auto& display = M5Cardputer.Display;
    display.setCursor(3, 30);
    display.print("Ligue-se ao Wi-Fi em Definicoes");
    display.setCursor(3, 44);
    display.print("ou na app Sabemos e tente de novo.");
  } else {
    frame("MERCADO | ERRO", "R: tentar  BACKSPACE: pesquisa");
    M5Cardputer.Display.setCursor(3, 32);
    M5Cardputer.Display.print(errorText);
  }
}

}

void open() {
  phase = Phase::SearchInput;
  errorText[0] = '\0';
  liveMode = false;
  draw();
}

void close() {
  liveMode = false;
}

#ifndef ARDUINO
void showDetailForTest(const Quote& testQuote, const Sabemos::SabemosItem* testNews,
                       size_t testNewsCount) {
  quote = testQuote;
  quoteFromCache = false;
  newsCount = std::min(testNewsCount, Sabemos::MAX_SABEMOS_ITEMS);
  for (size_t i = 0; i < newsCount; ++i) news[i] = testNews[i];
  newsFailed = false;
  resetNewsNavigation();
  showNews = false;
  phase = Phase::Detail;
  draw();
}
#endif

void update() {
#ifdef ARDUINO
  if (phase == Phase::Detail) updateLiveRefresh();
  if (phase != Phase::Searching && phase != Phase::Loading) return;
  bool finished = false;
  bool succeeded = false;
  char error[80] = {};
  portENTER_CRITICAL(&marketFetchMux);
  finished = marketFetchFinished;
  succeeded = marketFetchSucceeded;
  std::snprintf(error, sizeof(error), "%s", marketFetchError);
  if (finished) {
    if (phase == Phase::Searching) {
      if (succeeded) {
        resultCount = pendingResultCount;
        std::memcpy(results, pendingResults, sizeof(results));
      }
    } else if (succeeded) {
      quote = pendingQuote;
      newsCount = pendingNewsCount;
      newsFailed = pendingNewsFailed;
      std::memcpy(news, pendingNews, sizeof(news));
      resetNewsNavigation();
    }
  }
  portEXIT_CRITICAL(&marketFetchMux);
  if (!finished) return;

  if (phase == Phase::Searching) {
    if (succeeded) {
      selectedResult = 0;
      phase = Phase::Results;
    } else {
      phase = Phase::Error;
      lastFailureWasDetail = false;
      std::snprintf(errorText, sizeof(errorText), "%s", error);
    }
  } else {
    if (succeeded) {
      quoteFromCache = false;
      showNews = false;
      MarketCache::save(quote.symbol[0] ? quote.symbol : activeTicker, quote);
      phase = Phase::Detail;
    } else {
      Quote cached;
      if (MarketCache::load(activeTicker, cached)) {
        quote = cached;
        quoteFromCache = true;
        newsCount = 0;
        newsFailed = false;
        resetNewsNavigation();
        showNews = false;
        phase = Phase::Detail;
      } else {
        phase = Phase::Error;
        lastFailureWasDetail = true;
        std::snprintf(errorText, sizeof(errorText), "%s", error);
      }
    }
  }
  draw();
#endif
}

void processMarketKeys(const Keyboard_Class::KeysState& keys) {
  if (keys.fn && keys.del) {
    showMenu();
    return;
  }
  if (phase == Phase::Searching || phase == Phase::Loading) {
    return;
  }
  if (phase == Phase::SearchInput) {
    for (char character : keys.word) {
      if (character < 32 || character > 126 || queryLength == QUERY_CAPACITY) continue;
      queryInput[queryLength++] = character;
      queryInput[queryLength] = '\0';
      errorText[0] = '\0';
    }
    if (keys.del) {
      if (queryLength) {
        queryInput[--queryLength] = '\0';
        errorText[0] = '\0';
      } else {
        showMenu();
        return;
      }
    }
    if (keys.enter) startSearch();
    else draw();
    return;
  }
  if (keys.del) {
    if (phase == Phase::Results || phase == Phase::NoWifi || phase == Phase::Error) {
      phase = Phase::SearchInput;
      errorText[0] = '\0';
      draw();
    } else if (phase == Phase::Detail) {
      // BACKSPACE recua um nivel: artigo -> lista -> cotacao -> pesquisa.
      if (showNews && newsArticleOpen) {
        newsArticleOpen = false;
      } else if (showNews) {
        showNews = false;
      } else {
        phase = Phase::SearchInput;
      }
      draw();
    }
    return;
  }
  if (phase == Phase::Results) {
    if (keys.enter) {
      if (resultCount && selectedResult < resultCount) {
        startDetail(results[selectedResult].symbol);
      } else if (!resultCount) {
        startDetail(queryInput);
      }
      return;
    }
    for (char character : keys.word) {
      if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
    }
    draw();
  } else if (phase == Phase::Detail) {
    if (keys.enter && showNews && !newsArticleOpen && selectedNews < newsCount) {
      newsArticleOpen = true;
      newsArticleScroll = 0;
      draw();
      return;
    }
    for (char character : keys.word) {
      if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
      if (character == 'n') {
        showNews = !showNews;
        newsArticleOpen = false;
      } else if (character == 'r') {
        startDetail(activeTicker);
        return;
      } else if (character == 'l') {
        liveMode = !liveMode;
#ifdef ARDUINO
        if (liveMode) startLiveFetch();
#endif
      }
    }
    draw();
  } else if (phase == Phase::Error && keys.word.size()) {
    for (char character : keys.word) {
      if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
      if (character == 'r') {
        if (lastFailureWasDetail) startDetail(activeTicker);
        else startSearch();
        return;
      }
    }
  }
}

void handleDirection(Direction direction) {
  if (direction != Direction::Up && direction != Direction::Down) return;
  if (phase == Phase::Detail && showNews) {
    const bool up = direction == Direction::Up;
    if (newsArticleOpen) {
      // O limite inferior e aplicado ao desenhar (depende das linhas do resumo).
      if (up && newsArticleScroll == 0) return;
      newsArticleScroll = up ? newsArticleScroll - 1 : newsArticleScroll + 1;
    } else {
      if (!newsCount) return;
      if (up && selectedNews > 0) --selectedNews;
      else if (!up && selectedNews + 1 < newsCount) ++selectedNews;
      else return;
      if (selectedNews < newsListTop) newsListTop = selectedNews;
      if (selectedNews >= newsListTop + NEWS_VISIBLE_ROWS) {
        newsListTop = selectedNews + 1 - NEWS_VISIBLE_ROWS;
      }
    }
    draw();
    return;
  }
  if (phase != Phase::Results || !resultCount) return;
  if (direction == Direction::Up && selectedResult > 0) {
    --selectedResult;
  } else if (direction == Direction::Down && selectedResult + 1 < resultCount) {
    ++selectedResult;
  } else {
    return;
  }
  draw();
}

}
}
