#include "Sabemos.h"
#include "SabemosFeed.h"
#include "Navigation.h"
#include "Ui.h"
#include "DebugLog.h"
#include "WifiVault.h"
#include "FeedList.h"
#include "Pesquisa.h"
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
#include "Market.h"
#endif
#include "Voice.h"
#include "MemoryManager.h"
#include "MicroKernel.h"
#ifdef CARDPUTER_DEBUG_MIRROR
#include "DebugMirror.h"
#endif
#ifdef ARDUINO
#include <SD.h>
#include "SdBus.h"
#endif
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
#include "Settings.h"
#include "WifiDiagnostics.h"
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
#include "WifiCsi.h"
#endif
#endif
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshtasticApp.h"
#endif
#if defined(CARDPUTER_INSTALLER_EXPERIMENTAL) && !defined(CARDPUTER_OS_NO_MESH)
// Com Meshtastic nao ha memoria para Wi-Fi + HTTPS: o Sabemos pede para
// reiniciar sem a malha (modo instalador) e volta ao normal ao sair.
#include "AppStore.h"
#define CPOS_SABEMOS_NEEDS_RESTART 1
#endif
#include <cctype>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <atomic>
#include <new>
#ifdef ARDUINO
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <time.h>
#include "MarketApi.h"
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
  List, Article, Error, Feeds, FeedName, FeedUrl, Image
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
// Ligacao automatica, no arranque, a ultima rede guardada.
[[maybe_unused]] bool autoConnecting = false;
[[maybe_unused]] uint32_t autoConnectStarted = 0;
char sabemosInput[SABEMOS_INPUT_CAPACITY + 1] = {};
size_t sabemosInputLength = 0;
#ifdef ARDUINO
uint32_t sabemosPhaseStarted = 0;
#endif
char sabemosError[72] = {};
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
constexpr size_t MAX_WIFI_NETWORKS = 10;
NearbyWifi wifiNetworks[MAX_WIFI_NETWORKS] = {};
size_t wifiNetworkCount = 0;
size_t selectedWifiNetwork = 0;
NearbyScan nearbyState = NearbyScan::Idle;
char nearbyError[72] = {};
bool wifiSettingsOnly = false;
bool wifiReturnToSearch = false;  // aberto pela app Pesquisa: volta a Pesquisa
bool wifiReturnToMarket = false;  // aberto pelo Mercado: volta ao Mercado
bool wifiReturnToVoice = false;   // aberto pela Voz (chamada sem Wi-Fi): volta a Voz
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
bool wifiReturnToCsi = false;
#endif
bool showWifiPassword = false;
bool wifiSsidFromScan = false;
char wifiLogMessage[48] = {};
char wifiStatusMessage[48] = {};
#ifdef ARDUINO
bool wifiScanPending = false;
bool nearbyScanOwner = false;
std::atomic<int> wifiDisconnectReason{-1};
std::atomic<bool> wifiCaptureReason{false};
bool wifiEventRegistered = false;
int wifiBeginStatus = -1;
#endif
#endif
#if defined(EMULATOR_MESH) && !defined(CARDPUTER_WIFI_SETUP_EXPERIMENTAL)
bool simulatedNearbyScan = false;
#endif
#ifdef ARDUINO
portMUX_TYPE sabemosFetchMux = portMUX_INITIALIZER_UNLOCKED;
bool sabemosFetchFinished = false;
bool sabemosFetchSucceeded = false;
char sabemosFetchError[72] = {};
// Imagem da noticia (ecra Imagem): ver sabemosImageTask.
constexpr size_t SABEMOS_IMAGE_LIMIT = 40960;
portMUX_TYPE sabemosImageMux = portMUX_INITIALIZER_UNLOCKED;
bool sabemosImageFinished = false;
uint8_t* sabemosImageData = nullptr;  // dona: a app (libertada ao sair)
size_t sabemosImageSize = 0;
char sabemosImageError[48] = {};
bool sabemosImageShown = false;  // o ecra Imagem ja foi desenhado com o resultado
#endif
}
void startSabemosConnection();
void drawSabemos();
#ifdef ARDUINO
void freeSabemosImage();
#endif
#ifdef CPOS_SABEMOS_NEEDS_RESTART
bool confirmRestart = false;

// Pergunta antes de reiniciar sem Meshtastic (no aparelho reinicia).
void drawSabemosConfirm() {
  frame("SABEMOS | REINICIAR", "Y: reiniciar   N: voltar");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 30);
  display.print("Wi-Fi e HTTPS precisam de memoria.");
  display.setCursor(3, 48);
  display.print("Reinicia sem Meshtastic.");
  display.setCursor(3, 66);
  display.print("Ao sair, o Meshtastic volta.");
}
#endif

// --- Fontes de noticias (vista Feeds) ---
char feedInput[FeedList::URL_CAPACITY] = {};
size_t feedInputLength = 0;
char feedNameDraft[FeedList::NAME_CAPACITY] = {};
size_t feedSel = 0;
char feedMessage[48] = {};
bool feedsLoaded = false;

void setFeedMessage(const char* message) {
  std::snprintf(feedMessage, sizeof(feedMessage), "%s", message);
}

#ifdef ARDUINO
// Le as linhas do ficheiro; linhas maiores que o buffer sao ignoradas.
// Devolve true se a lista ja tiver a marca das predefinidas (SEED_MARKER).
bool readFeedLines(File& file) {
  char line[FeedList::NAME_CAPACITY + FeedList::URL_CAPACITY + 4];
  size_t length = 0;
  bool tooLong = false;
  bool seeded = false;
  auto takeLine = [&]() {
    line[length] = '\0';
    if (std::strcmp(line, FeedList::SEED_MARKER) == 0) seeded = true;
    FeedList::Feed feed;
    if (!tooLong && FeedList::feedCount < FeedList::MAX_FEEDS &&
        FeedList::parseLine(line, feed)) {
      FeedList::feeds[FeedList::feedCount++] = feed;
    }
    length = 0;
    tooLong = false;
  };
  while (file.available()) {
    const char c = static_cast<char>(file.read());
    if (c == '\n') {
      takeLine();
    } else if (length + 1 < sizeof(line)) {
      line[length++] = c;
    } else {
      tooLong = true;
    }
  }
  if (length || tooLong) takeLine();
  return seeded;
}
#endif

bool saveFeeds();

void loadFeeds() {
  if (feedsLoaded) return;
  feedsLoaded = true;
  FeedList::feedCount = 0;
  bool seeded = false;
#ifdef ARDUINO
  if (SdBus::mount(false) && SD.exists(FeedList::PATH)) {
    File file = SD.open(FeedList::PATH, FILE_READ);
    if (file) {
      seeded = readFeedLines(file);
      file.close();
    }
  }
#endif
  FeedList::ensureDefaults();
  if (!seeded) {
    // Lista nova ou de versao antiga: acrescenta Mercado e Noticias e grava.
    FeedList::addBuiltins();
    saveFeeds();
  }
}

bool saveFeeds() {
#ifdef ARDUINO
  if (!SdBus::mount(true)) {
    setFeedMessage("Sem microSD: nao guardado.");
    return false;
  }
  if (!SD.exists(FeedList::DIR)) SD.mkdir(FeedList::DIR);
  if (SD.exists(FeedList::PATH)) SD.remove(FeedList::PATH);
  File file = SD.open(FeedList::PATH, FILE_WRITE);
  if (!file) {
    setFeedMessage("Erro a escrever no microSD.");
    return false;
  }
  file.print("# Fontes da app Sabemos. A primeira e a ativa.\n");
  file.print(FeedList::SEED_MARKER);
  file.print("\n");
  for (size_t i = 0; i < FeedList::feedCount; ++i) {
    char line[FeedList::NAME_CAPACITY + FeedList::URL_CAPACITY + 4];
    if (FeedList::formatLine(FeedList::feeds[i], line, sizeof(line))) file.print(line);
  }
  file.close();
#endif
  return true;
}

void drawSabemosFeeds() {
  frame("SABEMOS | FEEDS", "ENTER ativar  A novo  D apagar");
  auto& display = M5Cardputer.Display;
  const size_t first = feedSel >= 5 ? feedSel - 4 : 0;
  for (size_t i = first; i < FeedList::feedCount && i < first + 5; ++i) {
    char line[36];
    std::snprintf(line, sizeof(line), "%s%.30s", i == 0 ? "* " : "  ",
                  FeedList::feeds[i].name);
    display.setTextColor(i == feedSel ? UI_ACCENT : UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, 24 + static_cast<int>(i - first) * 14);
    display.print(line);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 96);
  if (feedSel < FeedList::feedCount) {
    char url[40];
    std::snprintf(url, sizeof(url), "%.38s", FeedList::feeds[feedSel].url);
    display.print(url);
  }
  display.setCursor(3, 112);
  display.print(feedMessage[0] ? feedMessage : "* = fonte ativa");
}

void drawSabemosFeedInput() {
  const bool nameStep = sabemosPhase == SabemosPhase::FeedName;
  frame(nameStep ? "SABEMOS | NOME" : "SABEMOS | ENDERECO",
        "ENTER seguinte  Backspace apagar");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 26);
  display.print(nameStep ? "Nome da fonte:" : "Endereco (http://...):");
  const size_t visible = 36;
  const char* shown = feedInputLength > visible
                          ? feedInput + feedInputLength - visible
                          : feedInput;
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 50);
  display.print(shown);
  if (feedMessage[0]) {
    display.setTextColor(UI_ACCENT, UI_BACKGROUND);
    display.setCursor(3, 96);
    display.print(feedMessage);
  }
}

void openFeeds() {
  loadFeeds();
  feedMessage[0] = '\0';
  sabemosPhase = SabemosPhase::Feeds;
  drawSabemos();
}

void leaveFeeds() {
  feedMessage[0] = '\0';
  sabemosPhase = SabemosPhase::List;
  drawSabemos();
}

void moveFeedSel(int delta) {
  if (!FeedList::feedCount) return;
  int next = static_cast<int>(feedSel) + delta;
  if (next < 0) next = 0;
  if (next >= static_cast<int>(FeedList::feedCount)) {
    next = static_cast<int>(FeedList::feedCount) - 1;
  }
  feedSel = static_cast<size_t>(next);
  drawSabemos();
}

void startFeedInput() {
  feedInput[0] = '\0';
  feedInputLength = 0;
  feedMessage[0] = '\0';
  sabemosPhase = SabemosPhase::FeedName;
  drawSabemos();
}

void appendFeedInput(char character) {
  const size_t limit = sabemosPhase == SabemosPhase::FeedName
                           ? FeedList::NAME_CAPACITY - 1
                           : FeedList::URL_CAPACITY - 1;
  if (character < 32 || character > 126 || feedInputLength >= limit) return;
  feedInput[feedInputLength++] = character;
  feedInput[feedInputLength] = '\0';
}

void confirmFeedInput() {
  feedMessage[0] = '\0';
  if (sabemosPhase == SabemosPhase::FeedName) {
    if (!FeedList::validName(feedInput)) {
      setFeedMessage("Nome vazio ou invalido.");
    } else {
      std::snprintf(feedNameDraft, sizeof(feedNameDraft), "%s", feedInput);
      std::snprintf(feedInput, sizeof(feedInput), "http://");
      feedInputLength = 7;
      sabemosPhase = SabemosPhase::FeedUrl;
    }
  } else if (!FeedList::validUrl(feedInput)) {
    setFeedMessage("Endereco invalido ou HTTPS sem certificado.");
  } else if (!FeedList::add(feedNameDraft, feedInput)) {
    setFeedMessage("Lista cheia ou fonte repetida.");
  } else {
    feedSel = FeedList::feedCount - 1;
    sabemosPhase = SabemosPhase::Feeds;
    if (saveFeeds()) setFeedMessage("Fonte adicionada.");
  }
  drawSabemos();
}

void deleteFeed() {
  if (!FeedList::removeAt(feedSel)) {
    setFeedMessage("Tem de haver uma fonte.");
  } else {
    if (feedSel >= FeedList::feedCount) feedSel = FeedList::feedCount - 1;
    if (saveFeeds()) setFeedMessage("Fonte apagada.");
  }
  drawSabemos();
}

// Sair do Sabemos em modo instalador reinicia com Meshtastic (como o Tempo).
// Processos: liberta as imagens e o estado da Sabemos sem sair da app do menu.
void releaseMemory() {
#ifdef ARDUINO
  freeSabemosImage();
#endif
  if (sabemosPhase != SabemosPhase::Fetching) sabemosPhase = SabemosPhase::Idle;
}

void leaveSabemosToMenu() {
#ifdef ARDUINO
  freeSabemosImage();
#endif
  {
    const MicroKernel::Usage u = MicroKernel::usage(MicroKernel::Proc::Sabemos);
    CPOS_LOGI("sabemos", "ao fechar: orcamento usado=%u pico=%u blocos=%u", static_cast<unsigned>(u.bytes),
              static_cast<unsigned>(u.peak), static_cast<unsigned>(u.blocks));
  }
  // Fase 4: ao fechar, a app volta a Idle (exceto se um pedido estiver a decorrer),
  // para que a proxima abertura volte a descarregar o feed.
  if (sabemosPhase != SabemosPhase::Fetching) sabemosPhase = SabemosPhase::Idle;
#ifdef CPOS_SABEMOS_NEEDS_RESTART
  confirmRestart = false;
  AppStore::leaveInstallerMode();
#endif
  showMenu();
}
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void startWifiScan();

void returnFromWifi() {
  showWifiPassword = false;
  if (wifiSettingsOnly) {
    wifiSettingsOnly = false;
    if (sabemosPhase != SabemosPhase::Fetching) sabemosPhase = SabemosPhase::Idle;
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
    if (wifiReturnToCsi) {
      wifiReturnToCsi = false;
      setScreen(Screen::WifiCsi);
      WifiCsi::open();
      return;
    }
#endif
    if (wifiReturnToSearch) {
      wifiReturnToSearch = false;
      setScreen(Screen::Search);
      Pesquisa::resume();
      return;
    }
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
    if (wifiReturnToMarket) {
      wifiReturnToMarket = false;
      setScreen(Screen::Market);
      Market::resume();
      return;
    }
#endif
    if (wifiReturnToVoice) {
      wifiReturnToVoice = false;
      setScreen(Screen::Voice);
      Voice::open();
      return;
    }
    setScreen(Screen::Settings);
    Settings::drawSettings();
  } else {
    leaveSabemosToMenu();
  }
}
#endif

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
  display.print(passwordEntry ? "Palavra-passe (cifrada no SD):"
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
    display.print("Rede guardada cifrada no microSD.");
  }
#else
  display.print("Rede guardada cifrada no microSD.");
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
  // Cabecalho com o nome da fonte ativa em maiusculas (SABEMOS, MERCADO, NOTICIAS).
  char title[40];
  const char* name = FeedList::active().name;
  size_t length = 0;
  for (; name[length] && length < 20; ++length) {
    const char c = name[length];
    title[length] = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
  }
  std::snprintf(title + length, sizeof(title) - length, " | NOTICIAS");
  frame(title, "ENTER ler R atu. F feeds C Wi-Fi");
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
  frame("SABEMOS | NOTICIA",
        sabemosItems[selectedSabemosItem].image[0] ? "I imagem setas rolar BACK voltar"
                                                   : "setas rolar C Wi-Fi BACK voltar");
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

// Ecra Imagem: a miniatura da noticia, a largura toda, abaixo do cabecalho.
void drawSabemosImage() {
  frame("SABEMOS | IMAGEM", "BACKSPACE voltar");
  auto& display = M5Cardputer.Display;
#ifdef ARDUINO
  if (!sabemosImageFinished) {
    display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
    display.setCursor(3, 40);
    display.print("A carregar imagem...");
    return;
  }
  if (!sabemosImageData) {
    display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
    display.setCursor(3, 40);
    display.print(sabemosImageError[0] ? sabemosImageError : "Sem imagem.");
    return;
  }
  const bool png = sabemosImageSize >= 8 && sabemosImageData[0] == 0x89 &&
                   sabemosImageData[1] == 'P';
  const bool ok = png
      ? display.drawPng(sabemosImageData, sabemosImageSize, 0, 20, 240, 96, 0, 0, 0.0f, 0.0f)
      : display.drawJpg(sabemosImageData, sabemosImageSize, 0, 20, 240, 96, 0, 0, 0.0f, 0.0f);
  if (!ok) {
    display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
    display.setCursor(3, 40);
    display.print("Imagem ilegivel (JPG ou PNG).");
  }
#else
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 40);
  display.print("Imagens so no Cardputer.");
#endif
}

void drawSabemos() {
#ifdef CPOS_SABEMOS_NEEDS_RESTART
  if (confirmRestart) {
    drawSabemosConfirm();
    return;
  }
#endif
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (sabemosPhase == SabemosPhase::Networks) {
    drawWifiNetworks();
    return;
  }
  if (sabemosPhase == SabemosPhase::WifiReady) {
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
    frame("WI-FI | LIGADO", wifiReturnToCsi ? "BACKSPACE: Wi-Fi CSI" : "BACKSPACE: definicoes");
#else
    frame("WI-FI | LIGADO", "BACKSPACE: definicoes");
#endif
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
  } else if (sabemosPhase == SabemosPhase::Feeds) {
    drawSabemosFeeds();
  } else if (sabemosPhase == SabemosPhase::FeedName ||
             sabemosPhase == SabemosPhase::FeedUrl) {
    drawSabemosFeedInput();
  } else if (sabemosPhase == SabemosPhase::List) {
    drawSabemosList();
  } else if (sabemosPhase == SabemosPhase::Article) {
    drawSabemosArticle();
  } else if (sabemosPhase == SabemosPhase::Image) {
    drawSabemosImage();
  } else if (sabemosPhase == SabemosPhase::Error) {
    frame("SABEMOS | ERRO", "R: tentar  C: Wi-Fi  Backspace: menu");
    char errorLines[2][40] = {};
    const int errorLineCount = wrapSabemosText(sabemosError, errorLines, 2);
    for (int i = 0; i < errorLineCount; ++i) {
      M5Cardputer.Display.setCursor(3, 31 + i * 9);
      M5Cardputer.Display.print(errorLines[i]);
    }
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
// Raizes de confianca do sabemos.app (Cloudflare). O Cloudflare alterna
// entre CAs (Google Trust Services, Let's Encrypt, GlobalSign); com uma so
// raiz fixa, a troca de cadeia partia o HTTPS (X509 verification failed).
// Raizes copiadas do pacote certifi (Mozilla).
// Raiz "GlobalSign Root CA - R3": valida feeds.bbci.co.uk e ichef.bbci.co.uk
// (feed de noticias e imagens das miniaturas). Exportada do repositorio de
// certificados do Windows e verificada com openssl (cadeia OK).
const char GLOBALSIGN_R3_ROOT_CA[] = R"PEM(-----BEGIN CERTIFICATE-----
MIIDXzCCAkegAwIBAgILBAAAAAABIVhTCKIwDQYJKoZIhvcNAQELBQAwTDEgMB4GA1UECxMXR2xv
YmFsU2lnbiBSb290IENBIC0gUjMxEzARBgNVBAoTCkdsb2JhbFNpZ24xEzARBgNVBAMTCkdsb2Jh
bFNpZ24wHhcNMDkwMzE4MTAwMDAwWhcNMjkwMzE4MTAwMDAwWjBMMSAwHgYDVQQLExdHbG9iYWxT
aWduIFJvb3QgQ0EgLSBSMzETMBEGA1UEChMKR2xvYmFsU2lnbjETMBEGA1UEAxMKR2xvYmFsU2ln
bjCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBAMwldpB5BngiFvXAg7aEyiie/QV2EcWt
iHL8RgJDx7KKnQRfJMsuS+FggkbhUqsMgUdwbN1k0ev1LKMPgj0MK66X17YUhhB5uzsTgHeMCOFJ
0mpiLx9e+pZo34knlTifBtc+ycsmWQ1z3rDI6SYOgxXG71uL0gRgykmmKPZpO/bLyCiR5Z2KYVc3
rHQU3HTgOu5yLy6c+9C7v/U9AOEGM+iCK65TpjoWc4zdQQ4gOsC0p6Hpsk+QLjJg6VfLuQSSaGjl
OCZgdbKfd/+RFO+uIEn8rUAVSNECMWEZXriX7613t2Saer9fwRPvm2L7DWzgVGkWqQPabumDk3F2
xmmFghcCAwEAAaNCMEAwDgYDVR0PAQH/BAQDAgEGMA8GA1UdEwEB/wQFMAMBAf8wHQYDVR0OBBYE
FI/wS3+oLkUkrk1Q+mOai97i3Ru8MA0GCSqGSIb3DQEBCwUAA4IBAQBLQNvAUKr+yAzv95ZURUm7
lgAJQayzE4aGKAczymvmdLm6AC2upArT9fHxD4q/c2dKg8dEe3jgr25sbwMpjjM5RcOO5LlXbKr8
EpbsU8Yt5CRsuZRj+9xTaGdWPoO4zzUhw8lo/s7awlOqzJCK6fBdRoyV3XpYKBovHd7NADdBj+1E
bddTKJd+82cEHhXXipa0095MJ6RMG3NzdvQXmcIfeg7jLQitChws/zyrVQ4PkX4268NXSb7hLi18
YIvDQVETI53O9zJrlAGomecsMx86OyXShkDOOyyGeMlhLxS67ttVb9+E7gUJTb0o2HLO02JQZR7r
kpeDMdmztcpHWD9f
-----END CERTIFICATE-----
)PEM";

const char SABEMOS_ROOT_CA[] =
  // GTS Root R4
  "-----BEGIN CERTIFICATE-----\n"
  "MIICCTCCAY6gAwIBAgINAgPlwGjvYxqccpBQUjAKBggqhkjOPQQDAzBHMQswCQYD\n"
  "VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG\n"
  "A1UEAxMLR1RTIFJvb3QgUjQwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw\n"
  "WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz\n"
  "IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjQwdjAQBgcqhkjOPQIBBgUrgQQAIgNi\n"
  "AATzdHOnaItgrkO4NcWBMHtLSZ37wWHO5t5GvWvVYRg1rkDdc/eJkTBa6zzuhXyi\n"
  "QHY7qca4R9gq55KRanPpsXI5nymfopjTX15YhmUPoYRlBtHci8nHc8iMai/lxKvR\n"
  "HYqjQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW\n"
  "BBSATNbrdP9JNqPV2Py1PsVq8JQdjDAKBggqhkjOPQQDAwNpADBmAjEA6ED/g94D\n"
  "9J+uHXqnLrmvT/aDHQ4thQEd0dlq7A/Cr8deVl5c1RxYIigL9zC2L7F8AjEA8GE8\n"
  "p/SgguMh1YQdc4acLa/KNJvxn7kjNuK8YAOdgLOaVsjh4rsUecrNIdSUtUlD\n"
  "-----END CERTIFICATE-----\n"
  // GTS Root R1
  "-----BEGIN CERTIFICATE-----\n"
  "MIIFVzCCAz+gAwIBAgINAgPlk28xsBNJiGuiFzANBgkqhkiG9w0BAQwFADBHMQsw\n"
  "CQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEU\n"
  "MBIGA1UEAxMLR1RTIFJvb3QgUjEwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAw\n"
  "MDAwWjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZp\n"
  "Y2VzIExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjEwggIiMA0GCSqGSIb3DQEBAQUA\n"
  "A4ICDwAwggIKAoICAQC2EQKLHuOhd5s73L+UPreVp0A8of2C+X0yBoJx9vaMf/vo\n"
  "27xqLpeXo4xL+Sv2sfnOhB2x+cWX3u+58qPpvBKJXqeqUqv4IyfLpLGcY9vXmX7w\n"
  "Cl7raKb0xlpHDU0QM+NOsROjyBhsS+z8CZDfnWQpJSMHobTSPS5g4M/SCYe7zUjw\n"
  "TcLCeoiKu7rPWRnWr4+wB7CeMfGCwcDfLqZtbBkOtdh+JhpFAz2weaSUKK0Pfybl\n"
  "qAj+lug8aJRT7oM6iCsVlgmy4HqMLnXWnOunVmSPlk9orj2XwoSPwLxAwAtcvfaH\n"
  "szVsrBhQf4TgTM2S0yDpM7xSma8ytSmzJSq0SPly4cpk9+aCEI3oncKKiPo4Zor8\n"
  "Y/kB+Xj9e1x3+naH+uzfsQ55lVe0vSbv1gHR6xYKu44LtcXFilWr06zqkUspzBmk\n"
  "MiVOKvFlRNACzqrOSbTqn3yDsEB750Orp2yjj32JgfpMpf/VjsPOS+C12LOORc92\n"
  "wO1AK/1TD7Cn1TsNsYqiA94xrcx36m97PtbfkSIS5r762DL8EGMUUXLeXdYWk70p\n"
  "aDPvOmbsB4om3xPXV2V4J95eSRQAogB/mqghtqmxlbCluQ0WEdrHbEg8QOB+DVrN\n"
  "VjzRlwW5y0vtOUucxD/SVRNuJLDWcfr0wbrM7Rv1/oFB2ACYPTrIrnqYNxgFlQID\n"
  "AQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4E\n"
  "FgQU5K8rJnEaK0gnhS9SZizv8IkTcT4wDQYJKoZIhvcNAQEMBQADggIBAJ+qQibb\n"
  "C5u+/x6Wki4+omVKapi6Ist9wTrYggoGxval3sBOh2Z5ofmmWJyq+bXmYOfg6LEe\n"
  "QkEzCzc9zolwFcq1JKjPa7XSQCGYzyI0zzvFIoTgxQ6KfF2I5DUkzps+GlQebtuy\n"
  "h6f88/qBVRRiClmpIgUxPoLW7ttXNLwzldMXG+gnoot7TiYaelpkttGsN/H9oPM4\n"
  "7HLwEXWdyzRSjeZ2axfG34arJ45JK3VmgRAhpuo+9K4l/3wV3s6MJT/KYnAK9y8J\n"
  "ZgfIPxz88NtFMN9iiMG1D53Dn0reWVlHxYciNuaCp+0KueIHoI17eko8cdLiA6Ef\n"
  "MgfdG+RCzgwARWGAtQsgWSl4vflVy2PFPEz0tv/bal8xa5meLMFrUKTX5hgUvYU/\n"
  "Z6tGn6D/Qqc6f1zLXbBwHSs09dR2CQzreExZBfMzQsNhFRAbd03OIozUhfJFfbdT\n"
  "6u9AWpQKXCBfTkBdYiJ23//OYb2MI3jSNwLgjt7RETeJ9r/tSQdirpLsQBqvFAnZ\n"
  "0E6yove+7u7Y/9waLd64NnHi/Hm3lCXRSHNboTXns5lndcEZOitHTtNCjv0xyBZm\n"
  "2tIMPNuzjsmhDYAPexZ3FL//2wmUspO8IFgV6dtxQ/PeEMMA3KgqlbbC1j+Qa3bb\n"
  "bP6MvPJwNQzcmRk13NfIRmPVNnGuV/u3gm3c\n"
  "-----END CERTIFICATE-----\n"
  // GlobalSign ECC Root CA - R4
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
  "-----END CERTIFICATE-----\n"
  // ISRG Root X1
  "-----BEGIN CERTIFICATE-----\n"
  "MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw\n"
  "TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh\n"
  "cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4\n"
  "WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu\n"
  "ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY\n"
  "MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc\n"
  "h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+\n"
  "0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U\n"
  "A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW\n"
  "T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH\n"
  "B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC\n"
  "B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv\n"
  "KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn\n"
  "OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn\n"
  "jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw\n"
  "qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI\n"
  "rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV\n"
  "HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq\n"
  "hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL\n"
  "ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ\n"
  "3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK\n"
  "NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5\n"
  "ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur\n"
  "TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC\n"
  "jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc\n"
  "oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq\n"
  "4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA\n"
  "mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d\n"
  "emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=\n"
  "-----END CERTIFICATE-----\n"
  // ISRG Root X2
  "-----BEGIN CERTIFICATE-----\n"
  "MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw\n"
  "CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg\n"
  "R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00\n"
  "MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT\n"
  "ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw\n"
  "EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW\n"
  "+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9\n"
  "ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T\n"
  "AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI\n"
  "zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW\n"
  "tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1\n"
  "/q4AaOeMSQ+2b1tbFfLn\n"
  "-----END CERTIFICATE-----\n";

// Limites do pedido RSS. O feed e lido para um buffer na heap com tamanho
// conhecido: String::getString() cresce por realocacoes sucessivas (pode
// pedir o dobro da memoria e fragmenta a heap) e nao tem limite.
constexpr size_t SABEMOS_FEED_LIMIT = 32768;
// TLS (mbedTLS) precisa de ~40 KB contiguos na heap para o handshake.
constexpr size_t SABEMOS_TLS_HEAP_NEEDED = 45000;

// Le o corpo da resposta para um buffer novo (terminado em '\0'), sem
// passar SABEMOS_FEED_LIMIT. Devolve nullptr e preenche error em caso de falha.
#ifdef ARDUINO
// PEM da raiz que valida o site (nullptr = sem raiz: o HTTPS e recusado).
// Feeds da Sabemos, do Mercado (Yahoo, DigiCert G2) e das noticias (BBC).
const char* rootPem(FeedList::TlsRoot root) {
  switch (root) {
    case FeedList::TlsRoot::Sabemos: return SABEMOS_ROOT_CA;
    case FeedList::TlsRoot::DigiCertG2: return MarketApi::digicertGlobalRootG2();
    case FeedList::TlsRoot::GlobalSignR3: return GLOBALSIGN_R3_ROOT_CA;
    default: return nullptr;
  }
}

// Identificacao nos pedidos: alguns sites (Yahoo) devolvem 404 a clientes sem
// navegador.
constexpr const char* FEED_USER_AGENT =
    "Mozilla/5.0 (compatible; CardputerOS/0.3; +https://sabemos.app)";
#endif

char* readSabemosBody(HTTPClient& http, char* error, size_t errorSize) {
  const int declared = http.getSize();
  if (declared > static_cast<int>(SABEMOS_FEED_LIMIT)) {
    std::snprintf(error, errorSize, "Feed excede o limite de 32 KB.");
    return nullptr;
  }
  const size_t capacity = declared > 0 ? static_cast<size_t>(declared) + 1
                                       : SABEMOS_FEED_LIMIT + 1;
  char* body = static_cast<char*>(MicroKernel::alloc(MicroKernel::Proc::Sabemos, capacity));
  if (!body) {
    const MicroKernel::Usage u = MicroKernel::usage(MicroKernel::Proc::Sabemos);
    CPOS_LOGW("sabemos", "orcamento: usado=%u pico=%u limite=%u blocos=%u", static_cast<unsigned>(u.bytes),
              static_cast<unsigned>(u.peak), static_cast<unsigned>(u.budget), static_cast<unsigned>(u.blocks));
#ifdef ARDUINO
    CPOS_LOGW("sabemos", "heap livre=%u maior bloco=%u (pedido=%u)", static_cast<unsigned>(ESP.getFreeHeap()),
              static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)), static_cast<unsigned>(capacity));
#endif
    std::snprintf(error, errorSize, "Sem memoria para o feed (%u B).",
                  static_cast<unsigned>(capacity));
    return nullptr;
  }
  WiFiClient* stream = http.getStreamPtr();
  size_t written = 0;
  uint32_t lastData = millis();
  while (written + 1 < capacity) {
    if (declared > 0 && written >= static_cast<size_t>(declared)) break;
    const size_t available = stream ? stream->available() : 0;
    if (available) {
      const size_t toRead = std::min(available, capacity - 1 - written);
      const int got = stream->readBytes(body + written, toRead);
      if (got > 0) {
        written += static_cast<size_t>(got);
        lastData = millis();
      }
    } else if (!http.connected()) {
      break;
    } else if (millis() - lastData > 8000) {
      break;
    } else {
      delay(5);
    }
  }
  body[written] = '\0';
  if (declared < 0 && written + 1 >= capacity && http.connected() &&
      stream && stream->available()) {
    MicroKernel::release(body);
    std::snprintf(error, errorSize, "Feed excede o limite de 32 KB.");
    return nullptr;
  }
  if (!written) {
    MicroKernel::release(body);
    std::snprintf(error, errorSize, "Resposta vazia do servidor.");
    return nullptr;
  }
  return body;
}

// Proxy do PC (tools/emulador/server.js, rota /sabemos/feed): o HTTPS do feed
// e feito pelo PC e o aparelho recebe o XML por HTTP na rede local, porque o
// TLS com verificacao nao cabe na RAM livre do ESP32-S3 (ver Tempo.cpp).
// Pode ser desligado com -DSABEMOS_PROXY_BASE="".
#ifndef SABEMOS_PROXY_BASE
#define SABEMOS_PROXY_BASE "http://calatolo.sabemos.app"
#endif
constexpr const char* SABEMOS_PROXY = SABEMOS_PROXY_BASE;

// Escreve "<proxy>/sabemos/feed?u=<url codificado>" se houver proxy.
bool sabemosProxyUrl(const char* feedUrl, char* out, size_t size) {
  if (SABEMOS_PROXY[0] == '\0') return false;
  size_t used = std::snprintf(out, size, "%s/sabemos/feed?u=", SABEMOS_PROXY);
  for (const char* c = feedUrl; *c && used + 4 < size; ++c) {
    const unsigned char ch = static_cast<unsigned char>(*c);
    if (std::isalnum(ch) || ch == '-' || ch == '.' || ch == '_' || ch == '~') {
      out[used++] = static_cast<char>(ch);
    } else {
      used += std::snprintf(out + used, size - used, "%%%02X", ch);
    }
  }
  out[used] = '\0';
  return used + 1 < size && *feedUrl;
}

void sabemosFetchTask(void*) {
  // Os itens ficam na heap: 8 x ~440 B na stack, junto com o handshake TLS,
  // rebentava a stack da tarefa (Stack canary watchpoint triggered).
  SabemosItem* parsed = new (std::nothrow) SabemosItem[MAX_SABEMOS_ITEMS]();
  size_t count = 0;
  bool succeeded = false;
  char error[72] = {};
  // Feeds https:// passam pelo proxy do PC; a verificacao TLS fica do lado do PC.
  char proxied[320] = {};
  const char* requestUrl = FeedList::active().url;
  if (FeedList::isSecure(requestUrl) && sabemosProxyUrl(requestUrl, proxied, sizeof(proxied))) {
    requestUrl = proxied;
  }
  if (!parsed) {
    std::snprintf(error, sizeof(error), "Sem memoria para os itens do feed.");
  } else if (FeedList::isSecure(requestUrl) &&
             !rootPem(FeedList::rootFor(requestUrl))) {
    std::snprintf(error, sizeof(error), "Sem certificado para este site.");
  } else if (FeedList::isSecure(requestUrl) &&
             ESP.getMaxAllocHeap() < SABEMOS_TLS_HEAP_NEEDED) {
    std::snprintf(error, sizeof(error), "Pouca memoria livre para HTTPS (%u B).",
                  static_cast<unsigned>(ESP.getMaxAllocHeap()));
  } else {
    WiFiClientSecure secureClient;
    WiFiClient plainClient;
    const char* feedUrl = requestUrl;
    const bool secure = FeedList::isSecure(feedUrl);
    if (secure) {
      secureClient.setCACert(rootPem(FeedList::rootFor(feedUrl)));
      secureClient.setHandshakeTimeout(8);
    }
    HTTPClient http;
    const bool begun = secure ? http.begin(secureClient, feedUrl)
                              : http.begin(plainClient, feedUrl);
    if (!begun) {
      std::snprintf(error, sizeof(error), "Nao foi possivel iniciar HTTPS.");
    } else {
      http.setUserAgent(FEED_USER_AGENT);
      http.setTimeout(8000);
      const int status = http.GET();
      if (status != HTTP_CODE_OK) {
        if (status == 429) {
          std::snprintf(error, sizeof(error), "Site com limite de pedidos (429). Tente mais tarde.");
        } else if (status < 0) {
          std::snprintf(error, sizeof(error), "Sem ligacao HTTPS: %s",
                        HTTPClient::errorToString(status).c_str());
        } else {
          std::snprintf(error, sizeof(error), "Falha HTTP: %d", status);
        }
      } else {
        char* xml = readSabemosBody(http, error, sizeof(error));
        if (xml) {
          count = parseSabemosRss(xml, parsed, MAX_SABEMOS_ITEMS);
          MicroKernel::release(xml);
          if (count) succeeded = true;
          else std::snprintf(error, sizeof(error), "Feed vazio ou formato invalido.");
        }
      }
      http.end();
    }
  }
  if (!succeeded) CPOS_LOGE("sabemos", "feed RSS: %s", error);
  CPOS_LOGI("sabemos", "stack livre minima da tarefa: %u B",
            static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));

  portENTER_CRITICAL(&sabemosFetchMux);
  if (succeeded) {
    std::memcpy(sabemosItems, parsed, sizeof(SabemosItem) * MAX_SABEMOS_ITEMS);
    sabemosItemCount = count;
  }
  std::snprintf(sabemosFetchError, sizeof(sabemosFetchError), "%s", error);
  sabemosFetchSucceeded = succeeded;
  sabemosFetchFinished = true;
  portEXIT_CRITICAL(&sabemosFetchMux);
  delete[] parsed;
  vTaskDelete(nullptr);
}
#endif

#ifdef ARDUINO
// --- Imagem da noticia (ecra Imagem) ---
// Descarregada numa tarefa, como o feed. Imagens grandes sao recusadas: o
// ESP32-S3 do Cardputer nao tem PSRAM e o bloco livre contiguo e pequeno.
void freeSabemosImage() {
  free(sabemosImageData);
  sabemosImageData = nullptr;
  sabemosImageSize = 0;
  sabemosImageFinished = false;
  sabemosImageError[0] = '\0';
}

void sabemosImageTask(void* parameter) {
  char* url = static_cast<char*>(parameter);
  uint8_t* data = nullptr;
  size_t size = 0;
  char error[48] = {};
  const bool secure = FeedList::isSecure(url);
  if (secure && !rootPem(FeedList::rootFor(url))) {
    std::snprintf(error, sizeof(error), "Sem certificado para esta imagem.");
  } else if (secure && ESP.getMaxAllocHeap() < SABEMOS_TLS_HEAP_NEEDED) {
    std::snprintf(error, sizeof(error), "Pouca memoria para HTTPS.");
  } else {
    WiFiClientSecure secureClient;
    WiFiClient plainClient;
    if (secure) {
      secureClient.setCACert(rootPem(FeedList::rootFor(url)));
      secureClient.setHandshakeTimeout(8);
    }
    HTTPClient http;
    const bool begun = secure ? http.begin(secureClient, url) : http.begin(plainClient, url);
    if (!begun) {
      std::snprintf(error, sizeof(error), "Nao foi possivel pedir a imagem.");
    } else {
      http.setUserAgent(FEED_USER_AGENT);
      http.setTimeout(8000);
      const int status = http.GET();
      if (status != HTTP_CODE_OK) {
        std::snprintf(error, sizeof(error), status < 0 ? "Sem ligacao a imagem." : "Imagem: HTTP %d", status);
      } else {
        const int declared = http.getSize();
        if (declared > static_cast<int>(SABEMOS_IMAGE_LIMIT)) {
          std::snprintf(error, sizeof(error), "Imagem grande de mais (%d B).", declared);
        } else {
          const size_t capacity = declared > 0 ? static_cast<size_t>(declared) : SABEMOS_IMAGE_LIMIT;
          data = static_cast<uint8_t*>(malloc(capacity));
          if (!data) {
            std::snprintf(error, sizeof(error), "Sem memoria para a imagem.");
          } else {
            WiFiClient* stream = http.getStreamPtr();
            uint32_t lastData = millis();
            while (size < capacity) {
              if (declared > 0 && size >= static_cast<size_t>(declared)) break;
              const size_t available = stream ? stream->available() : 0;
              if (available) {
                const int got = stream->readBytes(reinterpret_cast<char*>(data + size),
                                                  std::min(available, capacity - size));
                if (got > 0) {
                  size += static_cast<size_t>(got);
                  lastData = millis();
                }
              } else if (!http.connected() || millis() - lastData > 8000) {
                break;
              } else {
                delay(5);
              }
            }
            if (!size) {
              std::snprintf(error, sizeof(error), "Imagem vazia.");
              free(data);
              data = nullptr;
            }
          }
        }
      }
      http.end();
    }
  }
  free(url);
  portENTER_CRITICAL(&sabemosImageMux);
  sabemosImageData = data;
  sabemosImageSize = size;
  std::snprintf(sabemosImageError, sizeof(sabemosImageError), "%s", error);
  sabemosImageFinished = true;
  portEXIT_CRITICAL(&sabemosImageMux);
  vTaskDelete(nullptr);
}

// Pede a imagem do item selecionado e passa ao ecra Imagem.
void startSabemosImage() {
  freeSabemosImage();
  const char* source = sabemosItems[selectedSabemosItem].image;
  char* url = static_cast<char*>(malloc(std::strlen(source) + 1));
  if (!url) {
    std::snprintf(sabemosImageError, sizeof(sabemosImageError), "Sem memoria para a imagem.");
    sabemosImageFinished = true;
  } else {
    std::strcpy(url, source);
    if (xTaskCreate(sabemosImageTask, "sabemos-img", 12288, url, 1, nullptr) != pdPASS) {
      free(url);
      std::snprintf(sabemosImageError, sizeof(sabemosImageError), "Sem memoria para a imagem.");
      sabemosImageFinished = true;
    }
  }
  sabemosImageShown = false;
  sabemosPhase = SabemosPhase::Image;
  drawSabemos();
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
  if (xTaskCreate(sabemosFetchTask, "sabemos-rss", 12288, nullptr, 1, nullptr) !=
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
constexpr uint32_t WIFI_START_MIN_FREE = 56 * 1024;
constexpr uint32_t WIFI_START_MIN_BLOCK = 28 * 1024;

bool prepareSabemosWifi() {
  // Libertar o bloco reservado no arranque: passa a ser o bloco contiguo do Wi-Fi.
  MemoryManager::releaseReserveForWifi();
#ifdef CARDPUTER_DEBUG_MIRROR
  // Como no Tempo: com o espelho residente a heap fica abaixo do bloco que o
  // Wi-Fi precisa. Pausar o espelho liberta essa memoria antes de arrancar.
  // Sempre: a copia do ecra (~65 KB) fragmenta o heap mesmo com 90 KB livres.
  DebugMirror::pauseForWifi();
#endif
#ifndef CARDPUTER_OS_NO_MESH
  char connectivityError[72] = {};
  if (!MeshtasticApp::prepareForWifi(connectivityError,
                                     sizeof(connectivityError))) {
    std::snprintf(sabemosError, sizeof(sabemosError), "%s",
                  connectivityError);
    return false;
  }
#endif
  // O controlador Wi-Fi precisa de ~55 KB internos para arrancar. Se falhar
  // por falta de memoria, o ESP-IDF nao devolve o que ja reservou ("Failed
  // to deinit Wi-Fi"): cada nova tentativa perdia mais memoria e o resto do
  // OS (HTTPS, Mercado) deixava de funcionar. Por isso: verificar antes e
  // nao repetir depois de uma falha.
  static bool wifiStartFailed = false;
  if (WiFi.getMode() == WIFI_OFF) {
    if (wifiStartFailed) {
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Wi-Fi falhou por falta de memoria. Reinicie o Cardputer.");
      return false;
    }
    const uint32_t freeHeap = ESP.getFreeHeap();
    const uint32_t block = ESP.getMaxAllocHeap();
    if (freeHeap < WIFI_START_MIN_FREE || block < WIFI_START_MIN_BLOCK) {
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Wi-Fi: %u/%u KB livres, bloco %u/%u KB.",
                    static_cast<unsigned>(freeHeap / 1024),
                    static_cast<unsigned>(WIFI_START_MIN_FREE / 1024),
                    static_cast<unsigned>(block / 1024),
                    static_cast<unsigned>(WIFI_START_MIN_BLOCK / 1024));
      CPOS_LOGW("wifi", "sem memoria para arrancar: %u livres, bloco %u",
                static_cast<unsigned>(freeHeap), static_cast<unsigned>(block));
      return false;
    }
  }
  WiFi.persistent(false);
  if (!WiFi.mode(WIFI_STA)) {
    wifiStartFailed = true;
    std::snprintf(sabemosError, sizeof(sabemosError), "Nao foi possivel iniciar Wi-Fi.");
    return false;
  }
  esp_err_t storageResult = esp_wifi_set_storage(WIFI_STORAGE_RAM);
  if (storageResult != ESP_OK) {
    std::snprintf(sabemosError, sizeof(sabemosError), "Falha na memoria Wi-Fi: %s",
                  esp_err_to_name(storageResult));
    CPOS_LOGE("wifi", "esp_wifi_set_storage: %s", esp_err_to_name(storageResult));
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
    nearbyState = NearbyScan::Idle;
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

// Guarda a rede atual no cofre cifrado do microSD (para a proxima vez).
[[maybe_unused]] void rememberCurrentNetwork() {
  if (!wifiSsid[0]) return;
  const WifiVault::Result result = WifiVault::remember(wifiSsid, wifiPassword);
  if (result == WifiVault::Result::Ok) {
    CPOS_LOGI("wifi", "rede guardada (cifrada) em %s", WifiVault::VAULT_PATH);
  } else {
    CPOS_LOGW("wifi", "rede nao guardada: %s", WifiVault::describe(result));
  }
}

// Preenche wifiSsid/wifiPassword com a rede guardada mais recente.
bool loadLastSavedNetwork() {
  WifiVault::Network networks[WifiVault::MAX_NETWORKS];
  size_t count = 0;
  const WifiVault::Result result = WifiVault::load(networks, WifiVault::MAX_NETWORKS, count);
  bool loaded = false;
  if (result == WifiVault::Result::Ok && count) {
    std::snprintf(wifiSsid, sizeof(wifiSsid), "%s", networks[0].ssid);
    std::snprintf(wifiPassword, sizeof(wifiPassword), "%s", networks[0].password);
    loaded = true;
  } else if (result != WifiVault::Result::NoFile && result != WifiVault::Result::NoCard) {
    CPOS_LOGW("wifi", "redes guardadas ilegiveis: %s (NVS apagada por outro firmware?); guarde a rede de novo", WifiVault::describe(result));
  }
  volatile char* wipe = reinterpret_cast<volatile char*>(networks);
  for (size_t i = 0; i < sizeof(networks); ++i) wipe[i] = 0;
  return loaded;
}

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

// Para a pesquisa (Pesquisa.cpp): raiz TLS de um feed e lista de fontes do SD.
const char* tlsRootPem(FeedList::TlsRoot root) {
#ifdef ARDUINO
  return rootPem(root);
#else
  (void)root;
  return nullptr;
#endif
}

void ensureFeedsLoaded() { loadFeeds(); }

void openSabemos() {
  MemoryManager::logMemory("abrir Sabemos");
#ifdef CPOS_SABEMOS_NEEDS_RESTART
  if (!AppStore::installerMode()) {
    confirmRestart = true;
    drawSabemosConfirm();
    return;
  }
#endif
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  wifiSettingsOnly = false;
  if (sabemosPhase == SabemosPhase::WifiReady) sabemosPhase = SabemosPhase::Idle;
#endif
  if (sabemosPhase == SabemosPhase::Idle) {
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    if (wifiSsid[0] || loadLastSavedNetwork()) retrySabemos();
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
  wifiReturnToSearch = false;
  wifiReturnToVoice = false;
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  wifiReturnToCsi = false;
#endif
  showWifiPassword = false;
  if (sabemosPhase == SabemosPhase::Fetching) {
    drawSabemos();
  } else {
    startWifiScan();
  }
}

// Configurar o Wi-Fi a partir da app Pesquisa: ao terminar, volta a Pesquisa.
void openWifiSettingsFromSearch() {
  setScreen(Screen::Sabemos);
  openWifiSettings();
  wifiReturnToSearch = true;
}

// Ligacao pedida pelo Mercado (janela modal): usa a mesma sequencia da Sabemos.
void connectWifiFor(const char* ssid, const char* password) {
  std::snprintf(wifiSsid, sizeof(wifiSsid), "%s", ssid);
  std::snprintf(wifiPassword, sizeof(wifiPassword), "%s", password);
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  startSabemosConnection();
#endif
}

// Aberto pelo Mercado (tecla W sem Wi-Fi): depois de ligar, volta ao Mercado.
void openWifiSettingsFromMarket() {
  setScreen(Screen::Sabemos);
  openWifiSettings();
  wifiReturnToMarket = true;
}

// Aberto pela Voz (chamada sem Wi-Fi): depois de ligar, volta a Voz.
void openWifiSettingsFromVoice() {
  Voice::close();  // liberta o microfone enquanto a janela de Wi-Fi esta aberta
  setScreen(Screen::Sabemos);
  openWifiSettings();
  wifiReturnToVoice = true;
}

#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
void openWifiSettingsFromCsi() {
  setScreen(Screen::Sabemos);
  openWifiSettings();
  wifiReturnToCsi = true;
}
#endif
#endif

bool startNearbyScan(char* error, size_t capacity) {
#if defined(CARDPUTER_WIFI_SETUP_EXPERIMENTAL) && defined(ARDUINO)
  if (wifiScanPending || autoConnecting || busy()) {
    std::snprintf(error, capacity, "Wi-Fi ocupado; tente mais tarde.");
    return false;
  }
  if (!prepareSabemosWifi()) {
    std::snprintf(error, capacity, "%s", sabemosError);
    return false;
  }
  if (WiFi.scanNetworks(true, false) != WIFI_SCAN_RUNNING) {
    std::snprintf(error, capacity, "Falha ao procurar redes Wi-Fi.");
    return false;
  }
  wifiScanPending = true;
  nearbyScanOwner = true;
  nearbyState = NearbyScan::Scanning;
  nearbyError[0] = '\0';
  wifiNetworkCount = selectedWifiNetwork = 0;
  return true;
#elif defined(EMULATOR_MESH)
  (void)error;
  (void)capacity;
  simulatedNearbyScan = true;
  return true;
#else
  std::snprintf(error, capacity, "Pesquisa Wi-Fi indisponivel.");
  return false;
#endif
}

NearbyScan nearbyScanState() {
#if defined(CARDPUTER_WIFI_SETUP_EXPERIMENTAL)
  return nearbyState;
#elif defined(EMULATOR_MESH)
  return simulatedNearbyScan ? NearbyScan::Ready : NearbyScan::Idle;
#else
  return NearbyScan::Idle;
#endif
}

bool getNearbyWifi(size_t index, NearbyWifi& network) {
#if defined(CARDPUTER_WIFI_SETUP_EXPERIMENTAL)
  if (nearbyState != NearbyScan::Ready || index >= wifiNetworkCount) return false;
  network = wifiNetworks[index];
  return true;
#elif defined(EMULATOR_MESH)
  static const NearbyWifi examples[] = {{"Rede exemplo", -53, 6, false},
                                        {"Visitantes", -78, 11, true}};
  if (!simulatedNearbyScan || index >= sizeof(examples) / sizeof(examples[0])) return false;
  network = examples[index];
  return true;
#else
  (void)index;
  (void)network;
  return false;
#endif
}

const char* nearbyScanError() {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  return nearbyError;
#else
  return "Pesquisa Wi-Fi indisponivel.";
#endif
}

void cancelAutoConnect() { autoConnecting = false; }

bool autoConnectBusy() { return autoConnecting; }

void autoConnectSaved() {
#ifdef ARDUINO
  // Antes: saia se ja houvesse um SSID em memoria, mesmo com o Wi-Fi desligado
  // (a gestao de memoria desliga-o depois de usar a Sabemos). Assim, Tempo,
  // Mercado e Wi-Fi CSI nunca voltavam a ligar. Agora so respeita uma ligacao
  // ja em curso.
  if (WiFi.status() == WL_CONNECTED) return;
  if (autoConnecting &&
      static_cast<uint32_t>(millis() - autoConnectStarted) < WIFI_CONNECT_TIMEOUT_MS) {
    return;
  }
  if (!wifiSsid[0] && !loadLastSavedNetwork()) return;
  if (!prepareSabemosWifi()) {
    CPOS_LOGW("wifi", "ligacao automatica: %s", sabemosError);
    sabemosError[0] = '\0';
    return;
  }
  WiFi.begin(wifiSsid, wifiPassword);
  autoConnecting = true;
  autoConnectStarted = millis();
  CPOS_LOGI("wifi", "a ligar a rede guardada...");
#endif
}

void updateAutoConnect() {
#ifdef ARDUINO
  if (autoConnecting) {
    if (WiFi.status() == WL_CONNECTED) {
      autoConnecting = false;
      CPOS_LOGI("wifi", "ligado automaticamente a rede guardada");
    } else if (static_cast<uint32_t>(millis() - autoConnectStarted) >= WIFI_CONNECT_TIMEOUT_MS) {
      autoConnecting = false;
      CPOS_LOGW("wifi", "rede guardada nao ligou (estado %d)", static_cast<int>(WiFi.status()));
    }
  }
#endif
}

void updateSabemos() {
#ifdef ARDUINO
  // A imagem chega numa tarefa: quando termina, o ecra Imagem redesenha-se.
  if (sabemosPhase == SabemosPhase::Image && !sabemosImageShown) {
    bool finished = false;
    portENTER_CRITICAL(&sabemosImageMux);
    finished = sabemosImageFinished;
    portEXIT_CRITICAL(&sabemosImageMux);
    if (finished) {
      sabemosImageShown = true;
      drawSabemos();
    }
  }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (wifiScanPending) {
    const int result = WiFi.scanComplete();
    if (result != WIFI_SCAN_RUNNING) {
      wifiScanPending = false;
      if (nearbyScanOwner || sabemosPhase == SabemosPhase::Scanning) {
        if (result < 0) {
          if (nearbyScanOwner) {
            nearbyState = NearbyScan::Error;
            std::snprintf(nearbyError, sizeof(nearbyError), "Falha na pesquisa de redes.");
          } else {
            sabemosPhase = SabemosPhase::Error;
            std::snprintf(sabemosError, sizeof(sabemosError), "Falha na pesquisa de redes.");
          }
          CPOS_LOGE("wifi", "pesquisa de redes falhou (%d)", result);
        } else {
          for (int i = 0; i < result && i < 256 && wifiNetworkCount < MAX_WIFI_NETWORKS; ++i) {
            const String ssid = WiFi.SSID(i);
            if (!ssid.length() || ssid.length() > WIFI_SSID_CAPACITY) continue;
            NearbyWifi& network = wifiNetworks[wifiNetworkCount++];
            std::snprintf(network.ssid, sizeof(network.ssid), "%s", ssid.c_str());
            network.rssi = WiFi.RSSI(i);
            network.channel = WiFi.channel(i);
            network.open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
          }
          if (nearbyScanOwner) nearbyState = NearbyScan::Ready;
          else sabemosPhase = SabemosPhase::Networks;
        }
        if (!nearbyScanOwner && currentScreen() == Screen::Sabemos) drawSabemos();
      }
      nearbyScanOwner = false;
      WiFi.scanDelete();
    }
  }
#endif
  updateAutoConnect();
  if (sabemosPhase == SabemosPhase::Connecting) {
    if (WiFi.status() == WL_CONNECTED) {
      rememberCurrentNetwork();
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
      CPOS_LOGE("wifi", "ligacao falhou: estado %d (%s)", static_cast<int>(status), message);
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

bool busy() {
  return sabemosPhase == SabemosPhase::Connecting ||
         sabemosPhase == SabemosPhase::SyncingTime ||
         sabemosPhase == SabemosPhase::Fetching;
}

void handleSabemosBack() {
  if (sabemosPhase == SabemosPhase::Feeds) {
    leaveFeeds();
    return;
  }
  if (sabemosPhase == SabemosPhase::FeedName ||
      sabemosPhase == SabemosPhase::FeedUrl) {
    feedMessage[0] = '\0';
    sabemosPhase = SabemosPhase::Feeds;
    drawSabemos();
    return;
  }
#ifdef CPOS_SABEMOS_NEEDS_RESTART
  if (confirmRestart) {
    leaveSabemosToMenu();
    return;
  }
#endif
  if (sabemosPhase == SabemosPhase::Image) {
#ifdef ARDUINO
    freeSabemosImage();
#endif
    sabemosPhase = SabemosPhase::Article;
    drawSabemos();
    return;
  }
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
    leaveSabemosToMenu();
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
    leaveSabemosToMenu();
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
  if (sabemosPhase == SabemosPhase::Feeds &&
      (direction == Direction::Up || direction == Direction::Down)) {
    moveFeedSel(direction == Direction::Up ? -1 : 1);
    return;
  }
  if (direction != Direction::Up && direction != Direction::Down) return;
  if (sabemosPhase != SabemosPhase::List && sabemosPhase != SabemosPhase::Article
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      && sabemosPhase != SabemosPhase::Networks
#endif
     ) return;
  moveSabemosSelection(direction == Direction::Up ? -1 : 1);
}

void processSabemosKeys(const Keyboard_Class::KeysState& keys) {
#ifdef CPOS_SABEMOS_NEEDS_RESTART
  if (confirmRestart) {
    for (char character : keys.word) {
      if (character == 'y' || character == 'Y') {
        confirmRestart = false;
        AppStore::restartWithoutMesh(Screen::Sabemos);
        // So chega aqui no emulador (no aparelho reinicia).
        if (AppStore::installerMode()) openSabemos();
        return;
      }
      if (character == 'n' || character == 'N') {
        leaveSabemosToMenu();
        return;
      }
    }
    if (keys.del) leaveSabemosToMenu();
    return;
  }
#endif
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
    leaveSabemosToMenu();
#endif
    return;
  }
  if (sabemosPhase == SabemosPhase::Feeds) {
    if (keys.del) {
      leaveFeeds();
      return;
    }
    if (keys.enter && feedSel < FeedList::feedCount) {
      FeedList::makeFirst(feedSel);
      feedSel = 0;
      saveFeeds();
      sabemosPhase = SabemosPhase::List;
      retrySabemos();
      return;
    }
    for (char character : keys.word) {
      char lower = character;
      if (lower >= 'A' && lower <= 'Z') lower += 'a' - 'A';
      if (lower == 'a') {
        startFeedInput();
        return;
      }
      if (lower == 'd') {
        deleteFeed();
        return;
      }
    }
    return;
  }
  if (sabemosPhase == SabemosPhase::FeedName ||
      sabemosPhase == SabemosPhase::FeedUrl) {
    if (keys.del) {
      if (feedInputLength) {
        feedInput[--feedInputLength] = '\0';
        drawSabemos();
      } else {
        sabemosPhase = SabemosPhase::Feeds;
        feedMessage[0] = '\0';
        drawSabemos();
      }
      return;
    }
    for (char character : keys.word) appendFeedInput(character);
    if (keys.enter) {
      confirmFeedInput();
      return;
    }
    drawSabemos();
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
      // Rede ja guardada (cifrada no microSD): liga sem pedir a palavra-passe.
      WifiVault::Network saved;
      if (WifiVault::find(wifiSsid, saved)) {
        std::snprintf(wifiPassword, sizeof(wifiPassword), "%s", saved.password);
        std::memset(saved.password, 0, sizeof(saved.password));
        CPOS_LOGI("wifi", "a usar a palavra-passe guardada");
        startSabemosConnection();
        return;
      }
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
    if (character == 'i' && sabemosPhase == SabemosPhase::Article &&
        selectedSabemosItem < sabemosItemCount &&
        sabemosItems[selectedSabemosItem].image[0]) {
#ifdef ARDUINO
      startSabemosImage();
#endif
      return;
    }
    if (sabemosPhase == SabemosPhase::List) {
      if (character == 'r') {
        retrySabemos();
      } else if (character == 'f') {
        openFeeds();
        return;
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
