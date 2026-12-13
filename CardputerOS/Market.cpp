#include "Market.h"
#include "MarketApi.h"
#include "MarketCache.h"
#include "SabemosFeed.h"
#include "Navigation.h"
#include "Ui.h"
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
Sabemos::SabemosItem news[Sabemos::MAX_SABEMOS_ITEMS] = {};
size_t newsCount = 0;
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
#endif

void draw();

#ifdef ARDUINO
void marketSearchTask(void*) {
  SearchResult localResults[MAX_SEARCH_RESULTS] = {};
  size_t localCount = 0;
  char localError[80] = {};
  bool succeeded = false;
  const MarketApi::Error error =
    MarketApi::search(taskQuery, localResults, MAX_SEARCH_RESULTS, localCount);
  if (error == MarketApi::Error::None) {
    succeeded = true;
  } else {
    std::snprintf(localError, sizeof(localError), "%s", MarketApi::message(error));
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
  Quote localQuote;
  Sabemos::SabemosItem localNews[Sabemos::MAX_SABEMOS_ITEMS] = {};
  size_t localNewsCount = 0;
  char localError[80] = {};
  bool succeeded = false;
  const MarketApi::Error quoteError = MarketApi::fetchQuote(taskTicker, localQuote);
  if (quoteError == MarketApi::Error::None) {
    succeeded = true;
    // As noticias sao um extra: uma falha aqui nao invalida a cotacao obtida.
    MarketApi::fetchNews(taskTicker, localNews, Sabemos::MAX_SABEMOS_ITEMS, localNewsCount);
  } else {
    std::snprintf(localError, sizeof(localError), "%s", MarketApi::message(quoteError));
  }
  portENTER_CRITICAL(&marketFetchMux);
  if (succeeded) {
    pendingQuote = localQuote;
    std::memcpy(pendingNews, localNews, sizeof(localNews));
    pendingNewsCount = localNewsCount;
  }
  std::snprintf(marketFetchError, sizeof(marketFetchError), "%s", localError);
  marketFetchSucceeded = succeeded;
  marketFetchFinished = true;
  portEXIT_CRITICAL(&marketFetchMux);
  vTaskDelete(nullptr);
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
  if (xTaskCreate(marketSearchTask, "market-search", 8192, nullptr, 1, nullptr) != pdPASS) {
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
  std::snprintf(activeTicker, sizeof(activeTicker), "%s", ticker);
#ifdef ARDUINO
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
  if (xTaskCreate(marketDetailTask, "market-detail", 8192, nullptr, 1, nullptr) != pdPASS) {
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

void drawDetail() {
  frame("MERCADO | COTACAO", showNews ? "N grafico R atualizar BACK menu"
                                      : "N noticias R atualizar BACK menu");
  auto& display = M5Cardputer.Display;
  char header[40];
  std::snprintf(header, sizeof(header), "%s - %s", quote.symbol, quote.name);
  display.setCursor(3, 21);
  display.print(displayName(String(header), 37));

  if (showNews) {
    display.setCursor(3, 33);
    if (!newsCount) {
      display.print("Sem noticias disponiveis.");
    } else {
      for (size_t i = 0; i < newsCount && i < 6; ++i) {
        char title[40];
        std::snprintf(title, sizeof(title), "%.37s", news[i].title);
        display.setCursor(3, 33 + static_cast<int>(i) * 11);
        display.print(title);
      }
    }
    return;
  }

  display.setCursor(3, 32);
  display.setTextColor(quote.changePercent >= 0 ? UI_POSITIVE : UI_NEGATIVE, UI_BACKGROUND);
  display.printf("%.2f %s   %+.2f%%", quote.price, quote.currency, quote.changePercent);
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
  display.print("Fecho diario, 1 mes");
  display.setCursor(140, 104);
  display.print(quoteFromCache ? "Dados: em cache" : "Dados: ao vivo");
  display.setCursor(3, 115);
  display.printf("N: noticias (%u)", static_cast<unsigned>(newsCount));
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
    frame("MERCADO | RESULTADOS", "FN+setas ENTER escolher BACK voltar");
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
  draw();
}

void close() {
}

void update() {
#ifdef ARDUINO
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
      std::memcpy(news, pendingNews, sizeof(news));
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
      phase = Phase::SearchInput;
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
      if (character == 'w' && resultCount && selectedResult > 0) {
        --selectedResult;
      } else if (character == 's' && resultCount && selectedResult + 1 < resultCount) {
        ++selectedResult;
      }
    }
    draw();
  } else if (phase == Phase::Detail) {
    for (char character : keys.word) {
      if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
      if (character == 'n') {
        showNews = !showNews;
      } else if (character == 'r') {
        startDetail(activeTicker);
        return;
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
  if (phase != Phase::Results) return;
  Keyboard_Class::KeysState keys;
  keys.word.push_back(direction == Direction::Up ? 'w' : 's');
  processMarketKeys(keys);
}

}
}
