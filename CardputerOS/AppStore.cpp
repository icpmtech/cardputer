#include "AppStore.h"
#include "AppCatalog.h"
#include "DebugLog.h"
#include "FirmwareInstall.h"
#include "MarketApi.h"
#include "Sabemos.h"
#include "SdBus.h"
#include "Ui.h"
#include <M5Cardputer.h>
#include <SD.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <esp_attr.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace CardputerOS {
namespace AppStore {
namespace {
constexpr const char* CATALOG_URL = "https://m5burner-api.m5stack.com/api/firmware";
constexpr const char* CDN_URL = "https://m5burner-cdn.m5stack.com/firmware/";
constexpr const char* USER_AGENT = "CardputerOS/0.3";
constexpr const char* CATEGORY = "cardputer";
constexpr const char* APPS_DIR = "/apps";
constexpr const char* CATALOG_CACHE = "/apps/catalogo.tsv";
constexpr size_t MAX_SD_APPS = 24;
constexpr size_t CHUNK = 4096;
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
constexpr uint32_t STALL_TIMEOUT_MS = 20000;
// Wi-Fi ligado + HTTPS: o mbedTLS reserva ~17 KB seguidos para a receção.
constexpr uint32_t TLS_MIN_FREE = 40 * 1024;
constexpr uint32_t TLS_MIN_BLOCK = 20 * 1024;
constexpr uint32_t INSTALLER_MAGIC = 0xA9915701;

RTC_NOINIT_ATTR uint32_t installerBoot;
bool installer = false;

enum class View { Home, Catalog, Detail, SdApps, Busy, Message, ConfirmRestart };
enum class Job { None, Catalog, Download };
enum class Step { Idle, WaitWifi, Connect, Transfer };

View view = View::Home;
View messageReturn = View::Home;
int homeItem = 0;
char installedText[48] = {};
bool hasInstalled = false;

AppCatalog::Entry* entries = nullptr;  // so enquanto a app esta aberta
size_t entryCount = 0;
size_t selected = 0;
bool catalogFromCache = false;

String sdApps[MAX_SD_APPS];
size_t sdCount = 0;
size_t sdSelected = 0;

char message[96] = {};

// Transferencia em curso (catalogo ou ficheiro).
Job job = Job::None;
Step step = Step::Idle;
uint32_t stepStarted = 0;
uint32_t lastData = 0;
WiFiClientSecure* tls = nullptr;
HTTPClient* http = nullptr;
uint8_t* chunk = nullptr;
AppCatalog::Reader* reader = nullptr;
AppCatalog::Entry* incoming = nullptr;
File output;
char targetPath[64] = {};
char partPath[68] = {};
int64_t total = -1;
size_t received = 0;
uint32_t lastDraw = 0;

unsigned kb(size_t bytes) { return static_cast<unsigned>((bytes + 1023) / 1024); }

void draw();

void showMessage(const char* text, View back) {
  std::snprintf(message, sizeof(message), "%s", text);
  messageReturn = back;
  view = View::Message;
  draw();
}

bool ensureEntries() {
  if (entries) return true;
  entries = static_cast<AppCatalog::Entry*>(
      std::calloc(AppCatalog::MAX_ENTRIES, sizeof(AppCatalog::Entry)));
  return entries != nullptr;
}

void releaseEntries() {
  std::free(entries);
  entries = nullptr;
  entryCount = 0;
}

void refreshInstalled() {
  hasInstalled = FirmwareInstall::installedName(installedText, sizeof(installedText));
}

// ---- cache do catalogo no microSD ----
bool loadCache() {
  if (!ensureEntries() || !SdBus::mount(true) || !SD.exists(CATALOG_CACHE)) return false;
  File file = SD.open(CATALOG_CACHE, FILE_READ);
  if (!file) return false;
  entryCount = 0;
  char line[200];
  while (file.available() && entryCount < AppCatalog::MAX_ENTRIES) {
    size_t length = 0;
    int c;
    while ((c = file.read()) >= 0 && c != '\n') {
      if (length + 1 < sizeof(line)) line[length++] = static_cast<char>(c);
    }
    line[length] = '\0';
    char* fields[5] = {};
    size_t count = 0;
    char* cursor = line;
    while (count < 5) {
      fields[count++] = cursor;
      char* tab = std::strchr(cursor, '\t');
      if (!tab) break;
      *tab = '\0';
      cursor = tab + 1;
    }
    if (count < 5) continue;
    AppCatalog::Entry& entry = entries[entryCount++];
    std::snprintf(entry.name, sizeof(entry.name), "%s", fields[0]);
    std::snprintf(entry.author, sizeof(entry.author), "%s", fields[1]);
    std::snprintf(entry.version, sizeof(entry.version), "%s", fields[2]);
    std::snprintf(entry.file, sizeof(entry.file), "%s", fields[3]);
    entry.downloads = static_cast<uint32_t>(std::strtoul(fields[4], nullptr, 10));
  }
  file.close();
  return entryCount > 0;
}

void saveCache() {
  if (!SdBus::mount(false)) return;
  if (!SD.exists(APPS_DIR)) SD.mkdir(APPS_DIR);
  File file = SD.open(CATALOG_CACHE, FILE_WRITE);
  if (!file) return;
  for (size_t i = 0; i < entryCount; ++i) {
    const AppCatalog::Entry& e = entries[i];
    char line[200];
    const int length = std::snprintf(line, sizeof(line), "%s\t%s\t%s\t%s\t%lu\n", e.name,
                                     e.author, e.version, e.file,
                                     static_cast<unsigned long>(e.downloads));
    if (length > 0) {
      file.write(reinterpret_cast<const uint8_t*>(line),
                 std::min(static_cast<size_t>(length), sizeof(line) - 1));
    }
  }
  file.close();
}

// ---- apps no microSD ----
void loadSdApps() {
  sdCount = 0;
  sdSelected = 0;
  if (!SdBus::mount(true)) return;
  if (!SD.exists(APPS_DIR)) SD.mkdir(APPS_DIR);
  File dir = SD.open(APPS_DIR);
  if (!dir || !dir.isDirectory()) return;
  File entry = dir.openNextFile();
  while (entry && sdCount < MAX_SD_APPS) {
    String name = entry.name();
    const int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);
    String extension = name.length() >= 4 ? name.substring(name.length() - 4) : String("");
    extension.toLowerCase();
    if (!entry.isDirectory() && extension == ".bin") sdApps[sdCount++] = name;
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();
}

// ---- transferencias ----
void closeTransfer() {
  if (http) {
    http->end();
    delete http;
    http = nullptr;
  }
  if (tls) {
    tls->stop();
    delete tls;
    tls = nullptr;
  }
  std::free(chunk);
  chunk = nullptr;
  delete reader;
  reader = nullptr;
  std::free(incoming);
  incoming = nullptr;
  if (output) output.close();
  job = Job::None;
  step = Step::Idle;
}

void failTransfer(const char* text, View back) {
  CPOS_LOGE("apps", "%s", text);
  if (job == Job::Download && partPath[0]) {
    if (output) output.close();
    if (SD.exists(partPath)) SD.remove(partPath);
  }
  closeTransfer();
  showMessage(text, back);
}

bool memoryForTls(char* why, size_t capacity) {
  const uint32_t free = ESP.getFreeHeap();
  const uint32_t block = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  if (free >= TLS_MIN_FREE && block >= TLS_MIN_BLOCK) return true;
  std::snprintf(why, capacity, "Pouca memoria: %u KB livres, bloco %u KB.",
                static_cast<unsigned>(free / 1024), static_cast<unsigned>(block / 1024));
  return false;
}

void startJob(Job next) {
#ifndef CARDPUTER_OS_NO_MESH
  // Com a malha a correr nao ha memoria para Wi-Fi + HTTPS.
  if (!installer) {
    view = View::ConfirmRestart;
    draw();
    return;
  }
#endif
  if (next == Job::Download) {
    if (!SdBus::mount(true)) {
      showMessage("microSD nao responde.", View::Detail);
      return;
    }
    if (!SD.exists(APPS_DIR)) SD.mkdir(APPS_DIR);
    char name[40];
    AppCatalog::fileNameFor(entries[selected], name, sizeof(name));
    std::snprintf(targetPath, sizeof(targetPath), "%s/%s", APPS_DIR, name);
    std::snprintf(partPath, sizeof(partPath), "%s.part", targetPath);
  } else {
    partPath[0] = '\0';
  }
  job = next;
  received = 0;
  total = -1;
  step = Step::WaitWifi;
  stepStarted = millis();
  if (WiFi.status() != WL_CONNECTED) Sabemos::autoConnectSaved();
  view = View::Busy;
  draw();
}

void beginRequest() {
  char why[64];
  const View back = job == Job::Download ? View::Detail : View::Home;
  if (!memoryForTls(why, sizeof(why))) {
    failTransfer(why, back);
    return;
  }
  chunk = static_cast<uint8_t*>(std::malloc(CHUNK));
  tls = new (std::nothrow) WiFiClientSecure;
  http = new (std::nothrow) HTTPClient;
  if (!chunk || !tls || !http) {
    failTransfer("Sem memoria para o pedido.", back);
    return;
  }
  tls->setCACert(MarketApi::digicertGlobalRootG2());
  tls->setTimeout(15);
  // HTTP/1.0: resposta sem "chunked", lida diretamente do socket.
  http->useHTTP10(true);
  http->setUserAgent(USER_AGENT);
  http->setTimeout(15000);
  http->setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  char url[128];
  if (job == Job::Catalog) std::snprintf(url, sizeof(url), "%s", CATALOG_URL);
  else std::snprintf(url, sizeof(url), "%s%s", CDN_URL, entries[selected].file);
  if (!http->begin(*tls, url)) {
    failTransfer("Endereco invalido.", back);
    return;
  }
  const int code = http->GET();
  if (code != 200) {
    char text[64];
    if (code < 0) std::snprintf(text, sizeof(text), "Falha HTTPS (%d).", code);
    else std::snprintf(text, sizeof(text), "Servidor respondeu %d.", code);
    failTransfer(text, back);
    return;
  }
  total = http->getSize();
  if (job == Job::Catalog) {
    incoming = static_cast<AppCatalog::Entry*>(
        std::calloc(AppCatalog::MAX_ENTRIES, sizeof(AppCatalog::Entry)));
    reader = incoming ? new (std::nothrow) AppCatalog::Reader(CATEGORY, incoming,
                                                              AppCatalog::MAX_ENTRIES)
                      : nullptr;
    if (!reader) {
      failTransfer("Sem memoria para o catalogo.", back);
      return;
    }
  } else {
    if (SD.exists(partPath)) SD.remove(partPath);
    output = SD.open(partPath, FILE_WRITE);
    if (!output) {
      failTransfer("Nao foi possivel escrever no microSD.", back);
      return;
    }
  }
  CPOS_LOGI("apps", "%s: HTTP 200, %lld B", job == Job::Catalog ? "catalogo" : "descarga",
            static_cast<long long>(total));
  step = Step::Transfer;
  lastData = millis();
  draw();
}

void finishTransfer() {
  if (job == Job::Catalog) {
    if (reader->failed() || reader->count() == 0) {
      failTransfer("Catalogo invalido ou vazio.", View::Home);
      return;
    }
    if (!ensureEntries()) {
      failTransfer("Sem memoria para o catalogo.", View::Home);
      return;
    }
    entryCount = reader->count();
    std::memcpy(entries, incoming, entryCount * sizeof(AppCatalog::Entry));
    CPOS_LOGI("apps", "catalogo: %lu apps da categoria, %u guardadas",
              static_cast<unsigned long>(reader->seen()), static_cast<unsigned>(entryCount));
    closeTransfer();
    catalogFromCache = false;
    selected = 0;
    saveCache();
    view = View::Catalog;
    draw();
    return;
  }
  output.close();
  if (total > 0 && static_cast<int64_t>(received) != total) {
    failTransfer("Descarga incompleta.", View::Detail);
    return;
  }
  if (SD.exists(targetPath)) SD.remove(targetPath);
  if (!SD.rename(partPath, targetPath)) {
    failTransfer("Falha ao gravar no microSD.", View::Detail);
    return;
  }
  CPOS_LOGI("apps", "descarregado %s (%u KB)", targetPath, kb(received));
  closeTransfer();
  view = View::Detail;  // o instalador volta ao detalhe desta app
  FirmwareInstall::open(String(targetPath), Screen::Apps);
}

void pump() {
  const View back = job == Job::Download ? View::Detail : View::Home;
  WiFiClient* stream = http->getStreamPtr();
  const uint32_t started = millis();
  while (static_cast<uint32_t>(millis() - started) < 30) {
    const int available = stream ? stream->available() : 0;
    if (available <= 0) break;
    const size_t want = static_cast<size_t>(available) < CHUNK ? static_cast<size_t>(available)
                                                               : CHUNK;
    const int count = stream->read(chunk, want);
    if (count <= 0) break;
    lastData = millis();
    received += static_cast<size_t>(count);
    if (job == Job::Catalog) {
      reader->feed(reinterpret_cast<const char*>(chunk), static_cast<size_t>(count));
      if (reader->failed()) {
        failTransfer("Catalogo invalido.", back);
        return;
      }
    } else if (output.write(chunk, static_cast<size_t>(count)) != static_cast<size_t>(count)) {
      failTransfer("microSD cheio ou com erro.", back);
      return;
    }
  }
  const bool complete = total > 0 && static_cast<int64_t>(received) >= total;
  const bool closed = !stream || (!stream->connected() && stream->available() <= 0);
  if (complete || closed) {
    finishTransfer();
    return;
  }
  if (static_cast<uint32_t>(millis() - lastData) > STALL_TIMEOUT_MS) {
    failTransfer("A ligacao parou.", back);
    return;
  }
  if (static_cast<uint32_t>(millis() - lastDraw) > 500) draw();
}

// ---- desenho ----
void drawRow(int y, const char* text, bool current) {
  auto& display = M5Cardputer.Display;
  if (current) {
    display.fillRect(0, y - 1, 240, 11, Ui::UI_ACCENT);
    display.setTextColor(Ui::UI_TEXT, Ui::UI_ACCENT);
  } else {
    display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
  }
  display.setCursor(3, y);
  display.print(text);
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void formatDownloads(uint32_t n, char* out, size_t capacity) {
  if (n >= 1000) std::snprintf(out, capacity, "%luk", static_cast<unsigned long>(n / 1000));
  else std::snprintf(out, capacity, "%lu", static_cast<unsigned long>(n));
}

void drawHome() {
  Ui::frame(installer ? "APPS | MODO INSTALADOR" : "APPS", "setas ENTER abrir BACK menu");
  auto& display = M5Cardputer.Display;
  char installedRow[48];
  std::snprintf(installedRow, sizeof(installedRow), "Arrancar: %s",
                hasInstalled ? installedText : "(nenhuma)");
  const char* rows[] = {"Catalogo online (M5Burner)", "Apps no microSD (/apps)", installedRow};
  for (int i = 0; i < 3; ++i) drawRow(26 + i * 11, rows[i], i == homeItem);
  display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
  display.setCursor(3, 66);
  display.print("A app externa vai para ota_1; o");
  display.setCursor(3, 77);
  display.print("CardputerOS fica. Para voltar:");
  display.setCursor(3, 88);
  display.print("RST, ou desligar e ligar.");
#ifndef CARDPUTER_OS_NO_MESH
  if (installer) {
    display.setCursor(3, 101);
    display.print("Meshtastic parado. BACK reinicia.");
  }
#endif
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void drawCatalog() {
  char title[40];
  std::snprintf(title, sizeof(title), "CATALOGO %u/%u%s", static_cast<unsigned>(selected + 1),
                static_cast<unsigned>(entryCount), catalogFromCache ? " (SD)" : "");
  Ui::frame(title, "ENTER ver  A atualizar  BACK");
  const size_t first = (selected / 8) * 8;
  for (size_t i = first; i < entryCount && i < first + 8; ++i) {
    char downloads[8];
    char row[41];
    formatDownloads(entries[i].downloads, downloads, sizeof(downloads));
    std::snprintf(row, sizeof(row), "%-34.34s%5s", entries[i].name, downloads);
    drawRow(24 + static_cast<int>(i - first) * 11, row, i == selected);
  }
}

void drawDetail() {
  const AppCatalog::Entry& e = entries[selected];
  Ui::frame("APP", "D descarregar  BACK lista");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 25);
  display.print(e.name);
  display.setCursor(3, 40);
  display.printf("Autor: %s", e.author);
  display.setCursor(3, 52);
  display.printf("Versao: %s", e.version);
  display.setCursor(3, 64);
  display.printf("Descargas: %lu", static_cast<unsigned long>(e.downloads));
  char name[40];
  AppCatalog::fileNameFor(e, name, sizeof(name));
  display.setCursor(3, 80);
  display.printf("-> %s/%s", APPS_DIR, name);
  display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
  display.setCursor(3, 95);
  display.print("Verificar o tamanho antes de gravar.");
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void drawSdApps() {
  Ui::frame("APPS NO MICROSD", "ENTER instalar  BACK");
  auto& display = M5Cardputer.Display;
  if (!sdCount) {
    display.setCursor(3, 28);
    display.print("Sem ficheiros .bin em /apps.");
    display.setCursor(3, 44);
    display.print("Copie-os pelo PC ou use o catalogo.");
    return;
  }
  const size_t first = (sdSelected / 8) * 8;
  for (size_t i = first; i < sdCount && i < first + 8; ++i) {
    drawRow(24 + static_cast<int>(i - first) * 11,
            Ui::displayName(sdApps[i], 38).c_str(), i == sdSelected);
  }
}

void drawBusy() {
  lastDraw = millis();
  Ui::frame(job == Job::Catalog ? "CATALOGO" : "DESCARREGAR", "BACK cancelar");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 28);
  if (step == Step::WaitWifi) {
    display.print("A ligar a rede Wi-Fi guardada...");
    return;
  }
  if (step == Step::Connect) {
    display.print("A ligar ao servidor (HTTPS)...");
    return;
  }
  if (job == Job::Catalog) {
    display.printf("A ler o catalogo: %u KB", kb(received));
    display.setCursor(3, 44);
    display.printf("Apps Cardputer: %lu", reader ? static_cast<unsigned long>(reader->seen()) : 0UL);
  } else {
    display.print(entries[selected].name);
    display.setCursor(3, 44);
    if (total > 0) display.printf("%u / %u KB", kb(received), kb(static_cast<size_t>(total)));
    else display.printf("%u KB", kb(received));
  }
  if (total > 0) {
    const int width = 234;
    const int filled = static_cast<int>(static_cast<int64_t>(received) * width / total);
    display.drawRect(3, 60, width, 8, Ui::UI_SUBTEXT);
    display.fillRect(3, 60, filled, 8, Ui::UI_ACCENT);
  }
  display.setCursor(3, 78);
  display.printf("Memoria livre: %u KB", static_cast<unsigned>(ESP.getFreeHeap() / 1024));
}

void drawMessage() {
  Ui::frame("APPS", "BACK voltar");
  auto& display = M5Cardputer.Display;
  // Quebra simples a 38 colunas.
  const size_t length = std::strlen(message);
  int y = 30;
  for (size_t at = 0; at < length && y < 110; y += 14) {
    size_t take = length - at > 38 ? 38 : length - at;
    if (at + take < length) {
      size_t space = take;
      while (space > 0 && message[at + space] != ' ') --space;
      if (space > 0) take = space;
    }
    display.setCursor(3, y);
    display.printf("%.*s", static_cast<int>(take), message + at);
    at += take;
    while (at < length && message[at] == ' ') ++at;
  }
}

void drawConfirmRestart() {
  Ui::frame("MODO INSTALADOR", "Y reiniciar  N cancelar");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 28);
  display.print("O catalogo e as descargas usam");
  display.setCursor(3, 40);
  display.print("Wi-Fi + HTTPS: nao ha memoria com");
  display.setCursor(3, 52);
  display.print("o Meshtastic a correr.");
  display.setCursor(3, 70);
  display.print("Y reinicia sem Meshtastic e abre");
  display.setCursor(3, 82);
  display.print("esta app. O arranque seguinte");
  display.setCursor(3, 94);
  display.print("volta ao normal.");
}

void draw() {
  switch (view) {
    case View::Home: drawHome(); break;
    case View::Catalog: drawCatalog(); break;
    case View::Detail: drawDetail(); break;
    case View::SdApps: drawSdApps(); break;
    case View::Busy: drawBusy(); break;
    case View::Message: drawMessage(); break;
    case View::ConfirmRestart: drawConfirmRestart(); break;
  }
}

void openCatalog(bool online) {
  if (!ensureEntries()) {
    showMessage("Sem memoria para o catalogo.", View::Home);
    return;
  }
  if (!online && loadCache()) {
    catalogFromCache = true;
    selected = 0;
    view = View::Catalog;
    draw();
    return;
  }
  startJob(Job::Catalog);
}
}  // namespace

bool takeInstallerBoot() {
  installer = installerBoot == INSTALLER_MAGIC;
  installerBoot = 0;
  return installer;
}

bool installerMode() { return installer; }

void open() {
  setScreen(Screen::Apps);
  view = View::Home;
  refreshInstalled();
  draw();
}

void returnHere() {
  setScreen(Screen::Apps);
  refreshInstalled();
  if (view == View::Busy || view == View::Message || view == View::ConfirmRestart) {
    view = View::Home;
  }
  if (view == View::SdApps) loadSdApps();
  draw();
}

void handleKey(char key) {
  if (view == View::ConfirmRestart) {
    if (key == 'y') {
#ifdef EMULATOR_MESH
      // O emulador nao reinicia: simula o arranque em modo instalador.
      installer = true;
      open();
      return;
#endif
      installerBoot = INSTALLER_MAGIC;
      CPOS_LOGI("apps", "a reiniciar em modo instalador");
      delay(100);
      ESP.restart();
    } else if (key == 'n') {
      view = View::Home;
      draw();
    }
    return;
  }
  if (view == View::Catalog && key == 'a') {
    startJob(Job::Catalog);
  } else if (view == View::Detail && key == 'd') {
    startJob(Job::Download);
  }
}

void handleEnter() {
  if (view == View::Message) {
    handleBack();
    return;
  }
  if (view == View::Home) {
    if (homeItem == 0) {
      openCatalog(false);
    } else if (homeItem == 1) {
      loadSdApps();
      view = View::SdApps;
      draw();
    } else {
      FirmwareInstall::openInstalled(Screen::Apps);
    }
  } else if (view == View::Catalog && entryCount) {
    view = View::Detail;
    draw();
  } else if (view == View::Detail) {
    // Ja descarregado: instala do microSD sem nova descarga.
    char name[40];
    char path[64];
    AppCatalog::fileNameFor(entries[selected], name, sizeof(name));
    std::snprintf(path, sizeof(path), "%s/%s", APPS_DIR, name);
    if (SdBus::mount(true) && SD.exists(path)) FirmwareInstall::open(String(path), Screen::Apps);
    else startJob(Job::Download);
  } else if (view == View::SdApps && sdCount) {
    FirmwareInstall::open(String(APPS_DIR) + "/" + sdApps[sdSelected], Screen::Apps);
  }
}

bool handleBack() {
  switch (view) {
    case View::Busy:
      failTransfer("Cancelado.", job == Job::Download ? View::Detail : View::Home);
      return true;
    case View::Message:
      view = messageReturn;
      if (view == View::Catalog && !entryCount) view = View::Home;
      if (view == View::Detail && !entryCount) view = View::Home;
      draw();
      return true;
    case View::Detail:
      view = View::Catalog;
      draw();
      return true;
    case View::Catalog:
    case View::SdApps:
    case View::ConfirmRestart:
      view = View::Home;
      draw();
      return true;
    case View::Home:
      break;
  }
  closeTransfer();
  releaseEntries();
#ifndef CARDPUTER_OS_NO_MESH
  // Sair do modo instalador reinicia com Meshtastic.
  if (installer) {
    CPOS_LOGI("apps", "fim do modo instalador: a reiniciar");
#ifdef EMULATOR_MESH
    installer = false;
#else
    delay(100);
    ESP.restart();
#endif
  }
#endif
  return false;
}

void handleDirection(Direction direction) {
  const bool up = direction == Direction::Up;
  const bool down = direction == Direction::Down;
  if (view == View::Home) {
    if (up && homeItem > 0) --homeItem;
    else if (down && homeItem < 2) ++homeItem;
    else return;
  } else if (view == View::Catalog) {
    if (up && selected > 0) --selected;
    else if (down && selected + 1 < entryCount) ++selected;
    else if (direction == Direction::Right && selected + 8 < entryCount) selected += 8;
    else if (direction == Direction::Left && selected >= 8) selected -= 8;
    else return;
  } else if (view == View::SdApps) {
    if (up && sdSelected > 0) --sdSelected;
    else if (down && sdSelected + 1 < sdCount) ++sdSelected;
    else return;
  } else {
    return;
  }
  draw();
}

void update() {
  if (job == Job::None) return;
  const View back = job == Job::Download ? View::Detail : View::Home;
  if (step == Step::WaitWifi) {
    if (WiFi.status() == WL_CONNECTED) {
      step = Step::Connect;
      draw();  // mostra "a ligar ao servidor" antes do GET, que bloqueia
      return;
    }
    if (static_cast<uint32_t>(millis() - stepStarted) > WIFI_TIMEOUT_MS) {
      failTransfer("Sem Wi-Fi. Guarde uma rede em Definicoes (W).", back);
    }
    return;
  }
  if (step == Step::Connect) {
    beginRequest();
    return;
  }
  if (step == Step::Transfer) pump();
}
}
}
