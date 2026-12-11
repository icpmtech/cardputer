#include "Sabemos.h"
#include "SabemosFeed.h"
#include "Navigation.h"
#include "Ui.h"
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshtasticApp.h"
#endif
#include <cstdio>
#include <cstring>
#ifdef ARDUINO
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <time.h>
#endif

namespace CardputerOS {
namespace Sabemos {
using namespace Ui;
namespace {

constexpr size_t WIFI_SSID_CAPACITY = 32;
constexpr size_t WIFI_PASSWORD_CAPACITY = 63;
constexpr size_t SABEMOS_INPUT_CAPACITY = WIFI_PASSWORD_CAPACITY;
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000;
constexpr uint32_t TIME_SYNC_TIMEOUT_MS = 20000;
enum class SabemosPhase {
  Idle, EnterSsid, EnterPassword, Connecting, SyncingTime, Fetching,
  List, Article, Error
};
SabemosPhase sabemosPhase = SabemosPhase::Idle;
SabemosItem sabemosItems[MAX_SABEMOS_ITEMS] = {};
size_t sabemosItemCount = 0;
size_t selectedSabemosItem = 0;
size_t articleScrollLine = 0;
char wifiSsid[WIFI_SSID_CAPACITY + 1] = {};
char wifiPassword[WIFI_PASSWORD_CAPACITY + 1] = {};
char sabemosInput[SABEMOS_INPUT_CAPACITY + 1] = {};
size_t sabemosInputLength = 0;
#ifdef ARDUINO
uint32_t sabemosPhaseStarted = 0;
#endif
char sabemosError[72] = {};
#ifdef ARDUINO
portMUX_TYPE sabemosFetchMux = portMUX_INITIALIZER_UNLOCKED;
bool sabemosFetchFinished = false;
bool sabemosFetchSucceeded = false;
char sabemosFetchError[72] = {};
#endif
}
void startSabemosConnection();
void drawSabemos();
int wrapSabemosText(const char* text, char lines[][40], int capacity) {
  if (!text || !text[0] || capacity <= 0) return 0;
  int lineCount = 1;
  int column = 0;
  lines[0][0] = '\0';
  const char* cursor = text;
  while (*cursor && lineCount <= capacity) {
    while (*cursor == ' ') ++cursor;
    if (!*cursor) break;
    const char* word = cursor;
    while (*cursor && *cursor != ' ') ++cursor;
    const int wordLength = static_cast<int>(cursor - word);
    if (wordLength > 39) {
      for (int i = 0; i < wordLength; ++i) {
        if (column == 39) {
          ++lineCount;
          if (lineCount > capacity) return capacity;
          column = 0;
          lines[lineCount - 1][0] = '\0';
        }
        lines[lineCount - 1][column++] = word[i];
        lines[lineCount - 1][column] = '\0';
      }
      continue;
    }
    const int required = wordLength + (column ? 1 : 0);
    if (column && column + required > 39) {
      ++lineCount;
      if (lineCount > capacity) return capacity;
      column = 0;
      lines[lineCount - 1][0] = '\0';
    }
    if (column) lines[lineCount - 1][column++] = ' ';
    for (int i = 0; i < wordLength; ++i) {
      lines[lineCount - 1][column++] = word[i];
    }
    lines[lineCount - 1][column] = '\0';
  }
  return lineCount > capacity ? capacity : lineCount;
}

void drawSabemosSetup() {
  const bool passwordEntry = sabemosPhase == SabemosPhase::EnterPassword;
  frame(passwordEntry ? "SABEMOS | PALAVRA-PASSE" : "SABEMOS | WI-FI",
        "ENTER: continuar  BACKSPACE: apagar");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 25);
  display.print(passwordEntry ? "Palavra-passe (fica so na RAM):"
                              : "Nome da rede Wi-Fi (SSID):");
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 43);
  if (passwordEntry) {
    for (size_t i = 0; i < sabemosInputLength; ++i) display.print("*");
  } else {
    display.print(sabemosInput);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 66);
  display.print("Credenciais apagadas ao reiniciar.");
  display.setCursor(3, 82);
#ifndef CARDPUTER_OS_NO_MESH
  MeshtasticApp::Status meshStatus = {};
  if (MeshtasticApp::getStatus(meshStatus) &&
      meshStatus.bluetoothEnabled) {
    display.print("Wi-Fi desliga BLE ate reiniciar.");
  } else {
    display.print("Teclado integrado: escreve aqui.");
  }
#else
  display.print("Teclado integrado: escreve aqui.");
#endif
  if (sabemosError[0]) {
    display.setTextColor(UI_ACCENT, UI_BACKGROUND);
    display.setCursor(3, 98);
    display.print(sabemosError);
  }
}

void drawSabemosList() {
  frame("SABEMOS | NOTICIAS", "W/S mover ENTER ler R atualizar C Wi-Fi");
  auto& display = M5Cardputer.Display;
  if (!sabemosItemCount) {
    display.setCursor(3, 34);
    display.print("O feed nao tem noticias.");
    return;
  }
  const size_t first = selectedSabemosItem >= 8 ? selectedSabemosItem - 7 : 0;
  for (size_t i = first; i < sabemosItemCount && i < first + 8; ++i) {
    char title[38];
    std::snprintf(title, sizeof(title), "%.36s", sabemosItems[i].title);
    display.setTextColor(i == selectedSabemosItem ? UI_ACCENT : UI_TEXT,
                         UI_BACKGROUND);
    display.setCursor(3, 22 + static_cast<int>(i - first) * 11);
    display.print(i == selectedSabemosItem ? "> " : "  ");
    display.print(title);
  }
}

void drawSabemosArticle() {
  frame("SABEMOS | NOTICIA", "W/S resumo C Wi-Fi BACKSPACE voltar");
  if (selectedSabemosItem >= sabemosItemCount) return;
  auto& display = M5Cardputer.Display;
  char titleLines[4][40] = {};
  const int titleCount =
    wrapSabemosText(sabemosItems[selectedSabemosItem].title, titleLines, 3);
  int y = 20;
  for (int i = 0; i < titleCount && i < 2; ++i) {
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, y);
    display.print(titleLines[i]);
    y += LINE_HEIGHT;
  }

  char metadata[40];
  if (sabemosItems[selectedSabemosItem].author[0] &&
      sabemosItems[selectedSabemosItem].category[0]) {
    std::snprintf(metadata, sizeof(metadata), "%.17s | %.17s",
                  sabemosItems[selectedSabemosItem].category,
                  sabemosItems[selectedSabemosItem].author);
  } else if (sabemosItems[selectedSabemosItem].author[0]) {
    std::snprintf(metadata, sizeof(metadata), "%.38s",
                  sabemosItems[selectedSabemosItem].author);
  } else {
    std::snprintf(metadata, sizeof(metadata), "%.38s",
                  sabemosItems[selectedSabemosItem].category);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 38);
  display.print(metadata);

  char summaryLines[12][40] = {};
  const int summaryCount = wrapSabemosText(
    sabemosItems[selectedSabemosItem].description, summaryLines, 12);
  const size_t maxScroll = summaryCount > 7 ? summaryCount - 7 : 0;
  if (articleScrollLine > maxScroll) articleScrollLine = maxScroll;
  for (int row = 0; row < 7; ++row) {
    const size_t line = articleScrollLine + static_cast<size_t>(row);
    if (line >= static_cast<size_t>(summaryCount)) break;
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, 49 + row * LINE_HEIGHT);
    display.print(summaryLines[line]);
  }
}

void drawSabemos() {
  if (sabemosPhase == SabemosPhase::EnterSsid ||
      sabemosPhase == SabemosPhase::EnterPassword) {
    drawSabemosSetup();
  } else if (sabemosPhase == SabemosPhase::List) {
    drawSabemosList();
  } else if (sabemosPhase == SabemosPhase::Article) {
    drawSabemosArticle();
  } else if (sabemosPhase == SabemosPhase::Error) {
    frame("SABEMOS | ERRO", "R: tentar  C: Wi-Fi  Backspace: menu");
    M5Cardputer.Display.setCursor(3, 31);
    M5Cardputer.Display.print(sabemosError);
  } else {
    frame("SABEMOS | A LIGAR", "BACKSPACE: voltar");
    M5Cardputer.Display.setCursor(3, 38);
    if (sabemosPhase == SabemosPhase::Connecting) {
      M5Cardputer.Display.print("A ligar a rede Wi-Fi...");
    } else if (sabemosPhase == SabemosPhase::SyncingTime) {
      M5Cardputer.Display.print("A sincronizar a hora...");
    } else if (sabemosPhase == SabemosPhase::Fetching) {
      M5Cardputer.Display.print("A carregar noticias...");
    } else {
      M5Cardputer.Display.print("Configure a rede Wi-Fi.");
    }
  }
}

#ifdef ARDUINO
const char SABEMOS_ROOT_CA[] =
  "-----BEGIN CERTIFICATE-----\n"
  "MIIB3DCCAYOgAwIBAgINAgPlfvU/k/2lCSGypjAKBggqhkjOPQQDAjBQMSQwIgYD\n"
  "VQQLExtHbG9iYWxTaWduIEVDQyBSb290IENBIC0gUjQxEzARBgNVBAoTCkdsb2Jh\n"
  "bFNpZ24xEzARBgNVBAMTCkdsb2JhbFNpZ24wHhcNMTIxMTEzMDAwMDAwWhcNMzgw\n"
  "MTE5MDMxNDA3WjBQMSQwIgYDVQQLExtHbG9iYWxTaWduIEVDQyBSb290IENBIC0g\n"
  "UjQxEzARBgNVBAoTCkdsb2JhbFNpZ24xEzARBgNVBAMTCkdsb2JhbFNpZ24wWTAT\n"
  "BgcqhkjOPQIBBggqhkjOPQMBBwNCAAS4xnnTj2wlDp8uORkcA6SumuU5BwkWymOx\n"
  "uYb4ilfBV85C+nOh92VC/x7BALJucw7/xyHlGKSq2XE/qNS5zowdo0IwQDAOBgNV\n"
  "HQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4EFgQUVLB7rUW44kB/\n"
  "+wpu+74zyTyjhNUwCgYIKoZIzj0EAwIDRwAwRAIgIk90crlgr/HmnKAWBVBfw147\n"
  "bmF0774BxL4YSFlhgjICICadVGNA3jdgUM/I2O2dgq43mLyjj0xMqTQrbO/7lZsm\n"
  "-----END CERTIFICATE-----\n";

void sabemosFetchTask(void*) {
  SabemosItem parsed[MAX_SABEMOS_ITEMS] = {};
  size_t count = 0;
  bool succeeded = false;
  char error[72] = {};
  WiFiClientSecure client;
  client.setCACert(SABEMOS_ROOT_CA);
  client.setHandshakeTimeout(8);
  HTTPClient http;
  if (!http.begin(client, "https://sabemos.app/rss.xml")) {
    std::snprintf(error, sizeof(error), "Nao foi possivel iniciar HTTPS.");
  } else {
    http.setTimeout(8000);
    const int status = http.GET();
    if (status != HTTP_CODE_OK) {
      std::snprintf(error, sizeof(error), "Falha HTTP: %d", status);
    } else {
      String xml = http.getString();
      if (xml.length() > 32768) {
        std::snprintf(error, sizeof(error), "Feed excede o limite de 32 KB.");
      } else {
        count = parseSabemosRss(xml.c_str(), parsed, MAX_SABEMOS_ITEMS);
        if (count) succeeded = true;
        else std::snprintf(error, sizeof(error), "Feed vazio ou formato invalido.");
      }
    }
    http.end();
  }

  portENTER_CRITICAL(&sabemosFetchMux);
  if (succeeded) {
    std::memcpy(sabemosItems, parsed, sizeof(parsed));
    sabemosItemCount = count;
  }
  std::snprintf(sabemosFetchError, sizeof(sabemosFetchError), "%s", error);
  sabemosFetchSucceeded = succeeded;
  sabemosFetchFinished = true;
  portEXIT_CRITICAL(&sabemosFetchMux);
  vTaskDelete(nullptr);
}
#endif

void startSabemosFetch() {
#ifdef ARDUINO
  portENTER_CRITICAL(&sabemosFetchMux);
  sabemosFetchFinished = false;
  sabemosFetchSucceeded = false;
  sabemosFetchError[0] = '\0';
  portEXIT_CRITICAL(&sabemosFetchMux);
  sabemosPhase = SabemosPhase::Fetching;
  sabemosPhaseStarted = millis();
  if (xTaskCreate(sabemosFetchTask, "sabemos-rss", 8192, nullptr, 1, nullptr) !=
      pdPASS) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError),
                  "Sem memoria para carregar o feed.");
  }
#else
  sabemosPhase = SabemosPhase::Error;
  std::snprintf(sabemosError, sizeof(sabemosError),
                "Wi-Fi so esta disponivel no Cardputer.");
#endif
  drawSabemos();
}

void startSabemosConnection() {
#ifdef ARDUINO
#ifndef CARDPUTER_OS_NO_MESH
  char connectivityError[72] = {};
  if (!MeshtasticApp::prepareForWifi(connectivityError,
                                     sizeof(connectivityError))) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError), "%s",
                  connectivityError);
    drawSabemos();
    return;
  }
#endif
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiSsid, wifiPassword);
  sabemosPhase = SabemosPhase::Connecting;
  sabemosPhaseStarted = millis();
  sabemosError[0] = '\0';
#else
  sabemosPhase = SabemosPhase::Error;
  std::snprintf(sabemosError, sizeof(sabemosError),
                "Wi-Fi so esta disponivel no Cardputer.");
#endif
  drawSabemos();
}

void retrySabemos() {
  if (!wifiSsid[0]) {
    sabemosError[0] = '\0';
    sabemosPhase = SabemosPhase::EnterSsid;
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    drawSabemos();
    return;
  }
#ifdef ARDUINO
  if (WiFi.status() != WL_CONNECTED) {
    startSabemosConnection();
  } else if (time(nullptr) < 1700000000) {
    configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
    sabemosPhase = SabemosPhase::SyncingTime;
    sabemosPhaseStarted = millis();
    drawSabemos();
  } else {
    startSabemosFetch();
  }
#else
  startSabemosFetch();
#endif
}

void openSabemos() {
  if (sabemosPhase == SabemosPhase::Idle) {
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    if (wifiSsid[0]) retrySabemos();
    else {
      sabemosPhase = SabemosPhase::EnterSsid;
      drawSabemos();
    }
  } else {
    drawSabemos();
  }
}

void updateSabemos() {
#ifdef ARDUINO
  if (sabemosPhase == SabemosPhase::Connecting) {
    if (WiFi.status() == WL_CONNECTED) {
      configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
      sabemosPhase = SabemosPhase::SyncingTime;
      sabemosPhaseStarted = millis();
      if (currentScreen() == Screen::Sabemos) drawSabemos();
    } else if (static_cast<uint32_t>(millis() - sabemosPhaseStarted) >=
               WIFI_CONNECT_TIMEOUT_MS) {
      sabemosPhase = SabemosPhase::Error;
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Wi-Fi nao ligou. Verifique a rede.");
      if (currentScreen() == Screen::Sabemos) drawSabemos();
    }
  } else if (sabemosPhase == SabemosPhase::SyncingTime) {
    if (time(nullptr) >= 1700000000) {
      startSabemosFetch();
    } else if (static_cast<uint32_t>(millis() - sabemosPhaseStarted) >=
               TIME_SYNC_TIMEOUT_MS) {
      sabemosPhase = SabemosPhase::Error;
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Nao foi possivel sincronizar a hora.");
      if (currentScreen() == Screen::Sabemos) drawSabemos();
    }
  } else if (sabemosPhase == SabemosPhase::Fetching) {
    bool finished;
    bool succeeded;
    portENTER_CRITICAL(&sabemosFetchMux);
    finished = sabemosFetchFinished;
    succeeded = sabemosFetchSucceeded;
    if (finished && !succeeded) {
      std::snprintf(sabemosError, sizeof(sabemosError), "%s",
                    sabemosFetchError);
    }
    portEXIT_CRITICAL(&sabemosFetchMux);
    if (finished) {
      if (succeeded) {
        selectedSabemosItem = 0;
        sabemosPhase = SabemosPhase::List;
      } else {
        sabemosPhase = SabemosPhase::Error;
      }
      if (currentScreen() == Screen::Sabemos) drawSabemos();
    }
  }
#endif
}

void resetSabemosCredentials() {
#ifdef ARDUINO
  WiFi.disconnect();
#endif
  std::memset(wifiSsid, 0, sizeof(wifiSsid));
  std::memset(wifiPassword, 0, sizeof(wifiPassword));
  sabemosInputLength = 0;
  sabemosInput[0] = '\0';
  sabemosError[0] = '\0';
  sabemosPhase = SabemosPhase::EnterSsid;
  drawSabemos();
}

void confirmSabemosInput() {
  if (sabemosPhase == SabemosPhase::EnterSsid) {
    if (!sabemosInputLength) {
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Introduza o nome da rede Wi-Fi.");
      drawSabemos();
      return;
    }
    std::memcpy(wifiSsid, sabemosInput, sabemosInputLength);
    wifiSsid[sabemosInputLength] = '\0';
    std::memset(wifiPassword, 0, sizeof(wifiPassword));
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    sabemosPhase = SabemosPhase::EnterPassword;
  } else {
    std::memcpy(wifiPassword, sabemosInput, sabemosInputLength);
    wifiPassword[sabemosInputLength] = '\0';
    std::memset(sabemosInput, 0, sizeof(sabemosInput));
    sabemosInputLength = 0;
    startSabemosConnection();
    return;
  }
  drawSabemos();
}

void appendSabemosInput(char character) {
  if (character < 32 || character > 126 ||
      sabemosInputLength == SABEMOS_INPUT_CAPACITY) return;
  if (sabemosPhase == SabemosPhase::EnterSsid &&
      sabemosInputLength == WIFI_SSID_CAPACITY) return;
  sabemosInput[sabemosInputLength++] = character;
  sabemosInput[sabemosInputLength] = '\0';
  sabemosError[0] = '\0';
  drawSabemos();
}

void eraseSabemosInput() {
  if (!sabemosInputLength) return;
  sabemosInput[--sabemosInputLength] = '\0';
  sabemosError[0] = '\0';
  drawSabemos();
}

void handleSabemosBack() {
  if (sabemosPhase == SabemosPhase::Article) {
    sabemosPhase = SabemosPhase::List;
    articleScrollLine = 0;
    drawSabemos();
  } else if (sabemosPhase == SabemosPhase::Connecting ||
             sabemosPhase == SabemosPhase::SyncingTime) {
#ifdef ARDUINO
    WiFi.disconnect();
#endif
    sabemosPhase = SabemosPhase::Idle;
    showMenu();
  } else if (sabemosPhase == SabemosPhase::EnterPassword) {
    sabemosPhase = SabemosPhase::EnterSsid;
    sabemosInputLength = std::strlen(wifiSsid);
    std::snprintf(sabemosInput, sizeof(sabemosInput), "%s", wifiSsid);
    drawSabemos();
  } else {
    showMenu();
  }
}

void processSabemosKeys(const Keyboard_Class::KeysState& keys) {
  if (keys.fn && keys.del) {
    if (sabemosPhase == SabemosPhase::Connecting ||
        sabemosPhase == SabemosPhase::SyncingTime) {
#ifdef ARDUINO
      WiFi.disconnect();
#endif
      sabemosPhase = SabemosPhase::Idle;
    }
    showMenu();
    return;
  }
  if (sabemosPhase == SabemosPhase::EnterSsid ||
      sabemosPhase == SabemosPhase::EnterPassword) {
    for (char character : keys.word) appendSabemosInput(character);
    if (keys.del) eraseSabemosInput();
    if (keys.enter) confirmSabemosInput();
    return;
  }
  if (keys.del) {
    handleSabemosBack();
    return;
  }
  if (keys.enter && sabemosPhase == SabemosPhase::List &&
      selectedSabemosItem < sabemosItemCount) {
    sabemosPhase = SabemosPhase::Article;
    articleScrollLine = 0;
    drawSabemos();
  }
  for (char character : keys.word) {
    if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
    if (character == 'c' &&
        (sabemosPhase == SabemosPhase::List ||
         sabemosPhase == SabemosPhase::Article ||
         sabemosPhase == SabemosPhase::Error)) {
      resetSabemosCredentials();
      return;
    }
    if (sabemosPhase == SabemosPhase::List) {
      if (character == 'w' && selectedSabemosItem > 0) {
        --selectedSabemosItem;
        drawSabemos();
      } else if (character == 's' &&
                 selectedSabemosItem + 1 < sabemosItemCount) {
        ++selectedSabemosItem;
        drawSabemos();
      } else if (character == 'r') {
        retrySabemos();
      }
    } else if (sabemosPhase == SabemosPhase::Article) {
      if (character == 'w' && articleScrollLine > 0) {
        --articleScrollLine;
        drawSabemos();
      } else if (character == 's') {
        ++articleScrollLine;
        drawSabemos();
      }
    } else if (sabemosPhase == SabemosPhase::Error) {
      if (character == 'r') retrySabemos();
    }
  }
}
}
}
