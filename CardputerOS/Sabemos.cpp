#include "Sabemos.h"
#include "SabemosFeed.h"
#include "Navigation.h"
#include "Ui.h"
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
#include "Settings.h"
#include "WifiDiagnostics.h"
#endif
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshtasticApp.h"
#endif
#include <cstdio>
#include <cstring>
#include <atomic>
#ifdef ARDUINO
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_wifi.h>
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  , Scanning, Networks, WifiReady
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
constexpr size_t MAX_WIFI_NETWORKS = 10;
struct WifiNetwork { char ssid[WIFI_SSID_CAPACITY + 1]; int rssi; bool open; };
WifiNetwork wifiNetworks[MAX_WIFI_NETWORKS] = {};
size_t wifiNetworkCount = 0;
size_t selectedWifiNetwork = 0;
bool wifiSettingsOnly = false;
bool showWifiPassword = false;
bool wifiSsidFromScan = false;
char wifiLogMessage[48] = {};
char wifiStatusMessage[48] = {};
#ifdef ARDUINO
bool wifiScanPending = false;
std::atomic<int> wifiDisconnectReason{-1};
std::atomic<bool> wifiCaptureReason{false};
bool wifiEventRegistered = false;
int wifiBeginStatus = -1;
#endif
#endif
#ifdef ARDUINO
portMUX_TYPE sabemosFetchMux = portMUX_INITIALIZER_UNLOCKED;
bool sabemosFetchFinished = false;
bool sabemosFetchSucceeded = false;
char sabemosFetchError[72] = {};
#endif
}
void startSabemosConnection();
void drawSabemos();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void startWifiScan();

void returnFromWifi() {
  showWifiPassword = false;
  if (wifiSettingsOnly) {
    wifiSettingsOnly = false;
    if (sabemosPhase != SabemosPhase::Fetching) sabemosPhase = SabemosPhase::Idle;
    setScreen(Screen::Settings);
    Settings::drawSettings();
  } else {
    showMenu();
  }
}
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
        passwordEntry ? "TAB: mostrar/ocultar  ENTER: ligar"
                      : "ENTER: continuar  BACKSPACE: apagar");
#else
        "ENTER: continuar  BACKSPACE: apagar");
#endif
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 25);
  display.print(passwordEntry ? "Palavra-passe (fica so na RAM):"
                              : "Nome da rede Wi-Fi (SSID):");
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 43);
  if (passwordEntry) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    const size_t first = sabemosInputLength > 36 ? sabemosInputLength - 36 : 0;
    for (size_t i = first; i < sabemosInputLength; ++i) {
      display.print(showWifiPassword ? sabemosInput[i] : '*');
    }
#else
    for (size_t i = 0; i < sabemosInputLength; ++i) display.print("*");
#endif
  } else {
    display.print(sabemosInput);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 66);
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (passwordEntry) {
    display.print(showWifiPassword ? "ATENCAO: texto visivel!" : "Texto oculto.");
  } else {
    display.print("Credenciais apagadas ao reiniciar.");
  }
#else
  display.print("Credenciais apagadas ao reiniciar.");
#endif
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

#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void drawWifiNetworks() {
  frame("WI-FI | REDES 2.4 GHZ", "setas ENTER M manual R procurar");
  auto& display = M5Cardputer.Display;
  if (!wifiNetworkCount) {
    display.setCursor(3, 30);
    display.print("Sem redes. M: entrada manual.");
    return;
  }
  const size_t first = (selectedWifiNetwork / 7) * 7;
  for (size_t i = first; i < wifiNetworkCount && i < first + 7; ++i) {
    display.setCursor(3, 23 + static_cast<int>(i - first) * 11);
    display.printf("%c %.23s %d%s", i == selectedWifiNetwork ? '>' : ' ',
                   wifiNetworks[i].ssid, wifiNetworks[i].rssi,
                   wifiNetworks[i].open ? " aberta" : "");
  }
}
#endif

void drawSabemosList() {
  frame("SABEMOS | NOTICIAS", "setas ENTER R atualizar C Wi-Fi");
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
  frame("SABEMOS | NOTICIA", "setas rolar C Wi-Fi BACK voltar");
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (sabemosPhase == SabemosPhase::Networks) {
    drawWifiNetworks();
    return;
  }
  if (sabemosPhase == SabemosPhase::WifiReady) {
    frame("WI-FI | LIGADO", "BACKSPACE: definicoes");
    M5Cardputer.Display.setCursor(3, 30);
    M5Cardputer.Display.print("Ligado a rede Wi-Fi.");
    M5Cardputer.Display.setCursor(3, 48);
    M5Cardputer.Display.print(Ui::displayName(String(wifiSsid), 36));
    M5Cardputer.Display.setCursor(3, 66);
    M5Cardputer.Display.print(wifiLogMessage);
    return;
  }
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    M5Cardputer.Display.setCursor(3, 50);
    M5Cardputer.Display.print(wifiStatusMessage);
    M5Cardputer.Display.setCursor(3, 66);
    M5Cardputer.Display.print(wifiLogMessage);
#endif
  } else {
    frame("SABEMOS | A LIGAR", "BACKSPACE: voltar");
    M5Cardputer.Display.setCursor(3, 38);
    if (sabemosPhase == SabemosPhase::Connecting) {
      M5Cardputer.Display.print("A ligar a rede Wi-Fi...");
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    } else if (sabemosPhase == SabemosPhase::Scanning) {
      M5Cardputer.Display.print("A procurar redes 2.4 GHz...");
#endif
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

#ifdef ARDUINO
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void onWifiDisconnect(arduino_event_t* event) {
  if (wifiCaptureReason.load()) {
    wifiDisconnectReason.store(event->event_info.wifi_sta_disconnected.reason);
  }
}

void recordWifiOutcome(WifiDiagnostics::Outcome outcome, int status) {
  wifiCaptureReason.store(false);
  const int reason = wifiDisconnectReason.load();
  std::snprintf(wifiStatusMessage, sizeof(wifiStatusMessage),
                "Estado %d | motivo %d", status, reason);
  const auto result = WifiDiagnostics::record(
    outcome, sabemosPhaseStarted, static_cast<uint32_t>(millis() - sabemosPhaseStarted),
    wifiBeginStatus, status, reason);
  std::snprintf(wifiLogMessage, sizeof(wifiLogMessage), "%s",
                WifiDiagnostics::message(result));
}
#endif
bool prepareSabemosWifi() {
#ifndef CARDPUTER_OS_NO_MESH
  char connectivityError[72] = {};
  if (!MeshtasticApp::prepareForWifi(connectivityError,
                                     sizeof(connectivityError))) {
    std::snprintf(sabemosError, sizeof(sabemosError), "%s",
                  connectivityError);
    return false;
  }
#endif
  WiFi.persistent(false);
  if (!WiFi.mode(WIFI_STA)) {
    std::snprintf(sabemosError, sizeof(sabemosError), "Nao foi possivel iniciar Wi-Fi.");
    return false;
  }
  esp_err_t storageResult = esp_wifi_set_storage(WIFI_STORAGE_RAM);
  if (storageResult != ESP_OK) {
    std::snprintf(sabemosError, sizeof(sabemosError), "Falha na memoria Wi-Fi: %s",
                  esp_err_to_name(storageResult));
    return false;
  }
  return true;
}
#endif

#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void startWifiScan() {
  wifiLogMessage[0] = '\0';
  wifiStatusMessage[0] = '\0';
#ifdef ARDUINO
  if (wifiScanPending) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError), "Pesquisa anterior ainda a terminar.");
  } else if (!prepareSabemosWifi()) {
    sabemosPhase = SabemosPhase::Error;
  } else if (WiFi.scanNetworks(true, false) != WIFI_SCAN_RUNNING) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError), "Falha ao procurar redes.");
  } else {
    wifiScanPending = true;
    wifiNetworkCount = selectedWifiNetwork = 0;
    sabemosError[0] = '\0';
    sabemosPhase = SabemosPhase::Scanning;
  }
#else
  sabemosPhase = SabemosPhase::Error;
  std::snprintf(sabemosError, sizeof(sabemosError), "Wi-Fi so esta disponivel no Cardputer.");
#endif
  drawSabemos();
}
#endif

void startSabemosConnection() {
#ifdef ARDUINO
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  wifiLogMessage[0] = '\0';
  wifiStatusMessage[0] = '\0';
  wifiBeginStatus = -1;
  wifiDisconnectReason.store(-1);
  wifiCaptureReason.store(false);
  sabemosPhaseStarted = millis();
#endif
  if (!prepareSabemosWifi()) {
    sabemosPhase = SabemosPhase::Error;
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    recordWifiOutcome(WifiDiagnostics::Outcome::InitFailed, WiFi.status());
#endif
    drawSabemos();
    return;
  }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (!wifiEventRegistered) {
    wifiEventRegistered = WiFi.onEvent(onWifiDisconnect, ARDUINO_EVENT_WIFI_STA_DISCONNECTED) != 0;
  }
  if (!wifiEventRegistered) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError), "Falha no diagnostico Wi-Fi.");
    recordWifiOutcome(WifiDiagnostics::Outcome::InitFailed, WiFi.status());
    drawSabemos();
    return;
  }
  wifiCaptureReason.store(true);
  wifiBeginStatus = WiFi.begin(wifiSsid, wifiPassword);
#else
  WiFi.begin(wifiSsid, wifiPassword);
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    startWifiScan();
#else
    sabemosPhase = SabemosPhase::EnterSsid;
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    drawSabemos();
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  wifiSettingsOnly = false;
  if (sabemosPhase == SabemosPhase::WifiReady) sabemosPhase = SabemosPhase::Idle;
#endif
  if (sabemosPhase == SabemosPhase::Idle) {
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    if (wifiSsid[0]) retrySabemos();
    else {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      startWifiScan();
#else
      sabemosPhase = SabemosPhase::EnterSsid;
      drawSabemos();
#endif
    }
  } else {
    drawSabemos();
  }
}

#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void openWifiSettings() {
  wifiSettingsOnly = true;
  showWifiPassword = false;
  if (sabemosPhase == SabemosPhase::Fetching) {
    drawSabemos();
  } else {
    startWifiScan();
  }
}
#endif

void updateSabemos() {
#ifdef ARDUINO
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (wifiScanPending) {
    const int result = WiFi.scanComplete();
    if (result != WIFI_SCAN_RUNNING) {
      wifiScanPending = false;
      if (sabemosPhase == SabemosPhase::Scanning) {
        if (result < 0) {
          sabemosPhase = SabemosPhase::Error;
          std::snprintf(sabemosError, sizeof(sabemosError), "Falha na pesquisa de redes.");
        } else {
          for (int i = 0; i < result && i < 256 && wifiNetworkCount < MAX_WIFI_NETWORKS; ++i) {
            const String ssid = WiFi.SSID(i);
            if (!ssid.length() || ssid.length() > WIFI_SSID_CAPACITY) continue;
            WifiNetwork& network = wifiNetworks[wifiNetworkCount++];
            std::snprintf(network.ssid, sizeof(network.ssid), "%s", ssid.c_str());
            network.rssi = WiFi.RSSI(i);
            network.open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
          }
          sabemosPhase = SabemosPhase::Networks;
        }
        if (currentScreen() == Screen::Sabemos) drawSabemos();
      }
      WiFi.scanDelete();
    }
  }
#endif
  if (sabemosPhase == SabemosPhase::Connecting) {
    if (WiFi.status() == WL_CONNECTED) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      recordWifiOutcome(WifiDiagnostics::Outcome::Connected, WiFi.status());
      if (wifiSettingsOnly) {
        sabemosPhase = SabemosPhase::WifiReady;
        if (currentScreen() == Screen::Sabemos) drawSabemos();
        return;
      }
#endif
      configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
      sabemosPhase = SabemosPhase::SyncingTime;
      sabemosPhaseStarted = millis();
      if (currentScreen() == Screen::Sabemos) drawSabemos();
    } else if (static_cast<uint32_t>(millis() - sabemosPhaseStarted) >=
               WIFI_CONNECT_TIMEOUT_MS) {
      sabemosPhase = SabemosPhase::Error;
      const wl_status_t status = WiFi.status();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      recordWifiOutcome(WifiDiagnostics::Outcome::Timeout, status);
#endif
      const char* message = status == WL_NO_SSID_AVAIL
        ? "Rede nao encontrada. Use 2.4 GHz."
        : status == WL_CONNECT_FAILED
          ? "Falha de autenticacao ou ligacao."
          : "Wi-Fi nao ligou. Verifique a rede.";
      std::snprintf(sabemosError, sizeof(sabemosError), "%s", message);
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      if (wifiSettingsOnly) {
        startWifiScan();
        return;
      }
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  showWifiPassword = false;
  startWifiScan();
#else
  sabemosPhase = SabemosPhase::EnterSsid;
  drawSabemos();
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    wifiSsidFromScan = false;
    showWifiPassword = true;
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    wifiCaptureReason.store(false);
#endif
    WiFi.disconnect();
#endif
    sabemosPhase = SabemosPhase::Idle;
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    returnFromWifi();
#else
    showMenu();
#endif
  } else if (sabemosPhase == SabemosPhase::EnterPassword) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    showWifiPassword = false;
    if (wifiSsidFromScan) {
      std::memset(sabemosInput, 0, sizeof(sabemosInput));
      sabemosInputLength = 0;
      sabemosPhase = SabemosPhase::Networks;
      drawSabemos();
      return;
    }
#endif
    sabemosPhase = SabemosPhase::EnterSsid;
    sabemosInputLength = std::strlen(wifiSsid);
    std::snprintf(sabemosInput, sizeof(sabemosInput), "%s", wifiSsid);
    drawSabemos();
  } else {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    returnFromWifi();
#else
    showMenu();
#endif
  }
}

void moveSabemosSelection(int delta) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (sabemosPhase == SabemosPhase::Networks) {
    if (delta < 0 && selectedWifiNetwork > 0) {
      --selectedWifiNetwork;
    } else if (delta > 0 && selectedWifiNetwork + 1 < wifiNetworkCount) {
      ++selectedWifiNetwork;
    }
    drawSabemos();
    return;
  }
#endif
  if (sabemosPhase == SabemosPhase::List) {
    if (delta < 0 && selectedSabemosItem > 0) {
      --selectedSabemosItem;
      drawSabemos();
    } else if (delta > 0 && selectedSabemosItem + 1 < sabemosItemCount) {
      ++selectedSabemosItem;
      drawSabemos();
    }
  } else if (sabemosPhase == SabemosPhase::Article) {
    if (delta < 0 && articleScrollLine > 0) {
      --articleScrollLine;
      drawSabemos();
    } else if (delta > 0) {
      ++articleScrollLine;
      drawSabemos();
    }
  }
}

void handleDirection(Direction direction) {
  if (direction != Direction::Up && direction != Direction::Down) return;
  if (sabemosPhase != SabemosPhase::List && sabemosPhase != SabemosPhase::Article
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      && sabemosPhase != SabemosPhase::Networks
#endif
     ) return;
  moveSabemosSelection(direction == Direction::Up ? -1 : 1);
}

void processSabemosKeys(const Keyboard_Class::KeysState& keys) {
  if (keys.fn && keys.del) {
    if (sabemosPhase == SabemosPhase::Connecting ||
        sabemosPhase == SabemosPhase::SyncingTime) {
#ifdef ARDUINO
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      wifiCaptureReason.store(false);
#endif
      WiFi.disconnect();
#endif
      sabemosPhase = SabemosPhase::Idle;
    }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    std::memset(sabemosInput, 0, sizeof(sabemosInput));
    sabemosInputLength = 0;
    returnFromWifi();
#else
    showMenu();
#endif
    return;
  }
  if (sabemosPhase == SabemosPhase::EnterSsid ||
      sabemosPhase == SabemosPhase::EnterPassword) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    if (sabemosPhase == SabemosPhase::EnterPassword && keys.tab) {
      showWifiPassword = !showWifiPassword;
      drawSabemos();
      return;
    }
#endif
    for (char character : keys.word) appendSabemosInput(character);
    if (keys.del) eraseSabemosInput();
    if (keys.enter) confirmSabemosInput();
    return;
  }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (sabemosPhase == SabemosPhase::Networks) {
    if (keys.del) {
      handleSabemosBack();
      return;
    }
    if (keys.enter && selectedWifiNetwork < wifiNetworkCount) {
      std::snprintf(wifiSsid, sizeof(wifiSsid), "%s",
                    wifiNetworks[selectedWifiNetwork].ssid);
      std::memset(wifiPassword, 0, sizeof(wifiPassword));
      std::memset(sabemosInput, 0, sizeof(sabemosInput));
      sabemosInputLength = 0;
      wifiSsidFromScan = true;
      showWifiPassword = true;
      sabemosPhase = SabemosPhase::EnterPassword;
      drawSabemos();
      return;
    }
    for (char character : keys.word) {
      if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
      if (character == 'm') {
        sabemosInputLength = 0;
        sabemosInput[0] = '\0';
        wifiSsidFromScan = false;
        sabemosPhase = SabemosPhase::EnterSsid;
      } else if (character == 'r') {
        startWifiScan();
        return;
      }
    }
    drawSabemos();
    return;
  }
#endif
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
      if (character == 'r') {
        retrySabemos();
      }
    } else if (sabemosPhase == SabemosPhase::Error) {
      if (character == 'r') {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
        if (wifiSettingsOnly) startWifiScan();
        else retrySabemos();
#else
        retrySabemos();
#endif
      }
    }
  }
}
}
}
