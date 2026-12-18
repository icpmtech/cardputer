#include "Tempo.h"
#include "DebugLog.h"
#if defined(CARDPUTER_INSTALLER_EXPERIMENTAL) && !defined(CARDPUTER_OS_NO_MESH)
// Com Meshtastic nao ha memoria para Wi-Fi + HTTPS: a app reinicia sem a
// malha (o "modo instalador" da app Apps) e volta ao normal no fim.
#include "AppStore.h"
#define CPOS_TEMPO_NEEDS_RESTART 1
#endif
#include "Sabemos.h"
#include "TempoIpma.h"
#include "Ui.h"
#ifdef CARDPUTER_DEBUG_MIRROR
#include "DebugMirror.h"
#include "MemoryManager.h"
#endif
#ifdef ARDUINO
#include "SdBus.h"
#include <SD.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif
#include <M5Cardputer.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <new>
#include <time.h>

namespace CardputerOS {
namespace Tempo {
namespace {
using namespace TempoIpma;

constexpr const char* USER_AGENT = "CardputerOS/0.3";
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
constexpr uint32_t CLOCK_TIMEOUT_MS = 20000;
constexpr time_t MIN_VALID_TIME = 1700000000;
constexpr uint32_t MIN_FREE = 40 * 1024;
constexpr uint32_t MIN_BLOCK = 20 * 1024;
constexpr size_t FORECAST_CAPACITY = 4096;
// Fonte dos dados: o proxy do PC (tools/emulador/server.js, rota /tempo/...)
// faz o HTTPS ao IPMA; o aparelho recebe os mesmos dados por HTTP na rede local,
// sem o TLS que nao cabe na RAM do ESP32-S3. Pode ser mudado na compilacao.
#ifndef TEMPO_PROXY_BASE
#define TEMPO_PROXY_BASE "http://calatolo.sabemos.app"
#endif
constexpr const char* PROXY_BASE = TEMPO_PROXY_BASE;
constexpr int ROWS_LOCAIS = 9;

enum class View : uint8_t { Previsao, Locais, Avisos, Confirmar };
enum class Phase : uint8_t { Idle, WaitWifi, WaitClock, Fetch, Error };

View view = View::Previsao;
Phase phase = Phase::Idle;
size_t local = LISBOA;
size_t cursor = LISBOA;
size_t avisoTop = 0;
uint32_t phaseStarted = 0;
char errorText[64] = {};
char atualizado[24] = {};
Dia dias[MAX_DIAS] = {};
size_t diaCount = 0;
Aviso avisos[MAX_AVISOS] = {};
size_t avisoCount = 0;
bool loaded = false;  // ha previsao para "local"
bool fromCache = false;  // previsao lida do microSD (sem rede)

void loadLocal() {
  Preferences preferences;
  if (preferences.begin("cpos", true)) {
    local = indexOf(preferences.getUInt("tempo_local", LOCAIS[LISBOA].id));
    preferences.end();
  }
}

void saveLocal() {
  Preferences preferences;
  if (preferences.begin("cpos", false)) {
    preferences.putUInt("tempo_local", LOCAIS[local].id);
    preferences.end();
  }
}

uint16_t nivelCor(const char* nivel) {
  if (std::strcmp(nivel, "red") == 0) return 0xF800;
  if (std::strcmp(nivel, "orange") == 0) return 0xFC00;
  return 0xFFE0;
}

const char* nivelTexto(const char* nivel) {
  if (std::strcmp(nivel, "red") == 0) return "vermelho";
  if (std::strcmp(nivel, "orange") == 0) return "laranja";
  return "amarelo";
}

// Pior nivel entre os avisos lidos (0 = nenhum, 1 amarelo, 2 laranja, 3 vermelho).
int piorNivel() {
  int worst = 0;
  for (size_t i = 0; i < avisoCount; ++i) {
    const int level = std::strcmp(avisos[i].nivel, "red") == 0      ? 3
                      : std::strcmp(avisos[i].nivel, "orange") == 0 ? 2
                                                                     : 1;
    if (level > worst) worst = level;
  }
  return worst;
}

void drawIcon(Icone icon, int x, int y) {
  auto& d = M5Cardputer.Display;
  constexpr uint16_t SUN = 0xFE60, CLOUD = 0xC618, RAIN = 0x5D1F, BOLT = 0xFFE0;
  switch (icon) {
    case Icone::Sol:
      d.fillRoundRect(x + 3, y + 3, 9, 9, 4, SUN);
      d.drawLine(x + 7, y, x + 7, y + 1, SUN);
      d.drawLine(x + 7, y + 14, x + 7, y + 15, SUN);
      d.drawLine(x, y + 7, x + 1, y + 7, SUN);
      d.drawLine(x + 14, y + 7, x + 15, y + 7, SUN);
      break;
    case Icone::PoucasNuvens:
      d.fillRoundRect(x + 6, y + 1, 9, 9, 4, SUN);
      d.fillRoundRect(x, y + 7, 13, 7, 3, CLOUD);
      break;
    case Icone::Nuvens:
      d.fillRoundRect(x + 3, y + 3, 9, 7, 3, CLOUD);
      d.fillRoundRect(x, y + 6, 16, 7, 3, CLOUD);
      break;
    case Icone::Chuva:
      d.fillRoundRect(x, y + 2, 16, 7, 3, CLOUD);
      for (int i = 0; i < 3; ++i) d.drawLine(x + 3 + i * 5, y + 11, x + 1 + i * 5, y + 15, RAIN);
      break;
    case Icone::Trovoada:
      d.fillRoundRect(x, y + 1, 16, 7, 3, CLOUD);
      d.drawLine(x + 9, y + 8, x + 6, y + 12, BOLT);
      d.drawLine(x + 6, y + 12, x + 10, y + 12, BOLT);
      d.drawLine(x + 10, y + 12, x + 7, y + 15, BOLT);
      break;
    case Icone::Nevoeiro:
      for (int i = 0; i < 4; ++i) d.fillRect(x + (i % 2) * 2, y + 2 + i * 4, 14, 2, CLOUD);
      break;
    case Icone::Neve:
      d.fillRoundRect(x, y + 1, 16, 7, 3, CLOUD);
      for (int i = 0; i < 3; ++i) {
        d.fillRect(x + 2 + i * 5, y + 11, 2, 2, Ui::UI_TEXT);
        d.fillRect(x + 4 + i * 5, y + 14, 2, 2, Ui::UI_TEXT);
      }
      break;
  }
}

void drawStatus(const char* line1, const char* line2) {
  auto& d = M5Cardputer.Display;
  d.setCursor(3, 50);
  d.print(line1);
  if (line2) {
    d.setCursor(3, 66);
    d.print(line2);
  }
}

void drawPrevisao() {
  char title[40];
  std::snprintf(title, sizeof(title), "TEMPO | %s", LOCAIS[local].nome);
  Ui::frame(title, "L local  A avisos  R atualizar");
  auto& d = M5Cardputer.Display;
  if (phase == Phase::WaitWifi) {
    drawStatus("A ligar ao Wi-Fi...", "Rede guardada em Definicoes (W).");
    return;
  }
  if (phase == Phase::WaitClock) {
    drawStatus("A sincronizar a hora...", "Aguarde a hora da rede.");
    return;
  }
  if (phase == Phase::Fetch) {
    drawStatus("A descarregar do IPMA...", nullptr);
    return;
  }
  if (phase == Phase::Error) {
    drawStatus(errorText, "R: tentar de novo");
    return;
  }
  if (!loaded || diaCount == 0) {
    drawStatus("Sem previsao.", "R: descarregar");
    return;
  }
  for (size_t i = 0; i < diaCount; ++i) {
    const Dia& dia = dias[i];
    const int y = 23 + static_cast<int>(i) * 17;
    drawIcon(icone(dia.tipo), 3, y);
    d.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
    d.setCursor(23, y + 4);
    d.printf("%s %2d %3.0f/%-3.0f", diaSemana(dia.data), std::atoi(dia.data + 8), dia.tMin,
             dia.tMax);
    d.setTextColor(dia.chuva >= 50 ? 0x5D1F : Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    d.printf("%3d%% ", dia.chuva);
    d.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    char tipo[20];
    std::snprintf(tipo, sizeof(tipo), "%s", tipoTexto(dia.tipo));
    d.print(tipo);
  }
  d.setCursor(3, 110);
  const int worst = piorNivel();
  if (worst) {
    const char* nivel = worst == 3 ? "red" : worst == 2 ? "orange" : "yellow";
    d.setTextColor(nivelCor(nivel), Ui::UI_BACKGROUND);
    d.printf("Avisos: %u (%s)", static_cast<unsigned>(avisoCount), nivelTexto(nivel));
  } else {
    d.setTextColor(Ui::UI_POSITIVE, Ui::UI_BACKGROUND);
    d.print("Sem avisos");
  }
  d.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
  // "AAAA-MM-DDTHH:MM:SS" -> "IPMA DD/MM HH:MM"
  if (std::strlen(atualizado) >= 16) {
    d.setCursor(138, 110);
    d.printf("%s %.2s/%.2s %.5s", fromCache ? "CACHE" : "IPMA", atualizado + 8, atualizado + 5,
             atualizado + 11);
  }
  d.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void drawLocais() {
  Ui::frame("TEMPO | LOCAL", "setas  ENTER escolher  BACK");
  auto& d = M5Cardputer.Display;
  size_t top = cursor >= static_cast<size_t>(ROWS_LOCAIS) / 2 ? cursor - ROWS_LOCAIS / 2 : 0;
  if (top + ROWS_LOCAIS > LOCAL_COUNT) top = LOCAL_COUNT - ROWS_LOCAIS;
  for (int row = 0; row < ROWS_LOCAIS; ++row) {
    const size_t i = top + static_cast<size_t>(row);
    const int y = 22 + row * 10;
    const bool selected = i == cursor;
    if (selected) d.fillRect(0, y - 1, 240, 10, Ui::UI_ACCENT);
    d.setTextColor(selected ? Ui::UI_BACKGROUND : Ui::UI_TEXT,
                   selected ? Ui::UI_ACCENT : Ui::UI_BACKGROUND);
    d.setCursor(3, y);
    d.printf("%c %s", i == local ? '*' : ' ', LOCAIS[i].nome);
  }
  d.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void drawAvisos() {
  char title[40];
  std::snprintf(title, sizeof(title), "AVISOS | %s", LOCAIS[local].nome);
  Ui::frame(title, "setas  BACKSPACE: previsao");
  auto& d = M5Cardputer.Display;
  if (!loaded) {
    drawStatus("Sem dados: R na previsao.", nullptr);
    return;
  }
  if (avisoCount == 0) {
    d.setTextColor(Ui::UI_POSITIVE, Ui::UI_BACKGROUND);
    drawStatus("Sem avisos para esta area.", nullptr);
    d.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
    return;
  }
  int y = 23;
  for (size_t i = avisoTop; i < avisoCount && y < 112; ++i) {
    const Aviso& aviso = avisos[i];
    d.setTextColor(nivelCor(aviso.nivel), Ui::UI_BACKGROUND);
    d.setCursor(3, y);
    // "Precipitacao laranja 14 21:00-15 06:00"
    d.printf("%.14s %s %.2s %.5s-%.2s %.5s", aviso.tipo, nivelTexto(aviso.nivel),
             aviso.inicio + 8, aviso.inicio + 11, aviso.fim + 8, aviso.fim + 11);
    d.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    // Texto em ate 2 linhas de 38 colunas.
    const size_t length = std::strlen(aviso.texto);
    for (size_t offset = 0, line = 0; offset < length && line < 2; offset += 38, ++line) {
      y += 10;
      d.setCursor(9, y);
      d.printf("%.38s", aviso.texto + offset);
    }
    y += 13;
  }
  d.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void drawConfirmar() {
  Ui::frame("TEMPO", "Y reiniciar  N cancelar");
  auto& d = M5Cardputer.Display;
  const char* lines[] = {"Com o Meshtastic a correr nao ha",
                         "memoria para Wi-Fi + HTTPS.", "",
                         "Reiniciar sem Meshtastic e abrir",
                         "o Tempo? BACKSPACE no fim volta",
                         "ao normal (reinicia de novo)."};
  for (int i = 0; i < 6; ++i) {
    d.setCursor(3, 26 + i * 13);
    d.print(lines[i]);
  }
}

void draw() {
  if (view == View::Confirmar) drawConfirmar();
  else if (view == View::Locais) drawLocais();
  else if (view == View::Avisos) drawAvisos();
  else drawPrevisao();
}

void fail(const char* text) {
  std::snprintf(errorText, sizeof(errorText), "%s", text);
  CPOS_LOGW("tempo", "%s", errorText);
  phase = Phase::Error;
  view = View::Previsao;
  draw();
}

void startFetch() {
#ifdef CPOS_TEMPO_NEEDS_RESTART
  if (!AppStore::installerMode()) {
    view = View::Confirmar;
    phase = Phase::Idle;
    draw();
    return;
  }
#endif
  view = View::Previsao;
  phase = Phase::WaitWifi;
  phaseStarted = millis();
#ifdef CARDPUTER_DEBUG_MIRROR
  // Sempre: a copia do ecra (~65 KB) fragmenta o heap mesmo com 90 KB livres.
  DebugMirror::pauseForTempo();
#endif
  if (WiFi.status() != WL_CONNECTED) Sabemos::autoConnectSaved();
  draw();
}

// Regista a memoria livre e o maior bloco contiguo em cada passo da ligacao.
void logMemory(const char* step) {
  CPOS_LOGI("tempo", "%s: heap livre %u, maior bloco %u", step,
            static_cast<unsigned>(ESP.getFreeHeap()),
            static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
}

// GET por HTTPS; entrega o corpo aos bocados a "sink". Devolve o codigo
// HTTP (negativo em falha de ligacao) ou 0 se faltou memoria.
template <typename Sink>
int httpsGet(const char* url, Sink&& sink) {
  WiFiClientSecure* tls = new (std::nothrow) WiFiClientSecure;
  HTTPClient* http = new (std::nothrow) HTTPClient;
  char* chunk = static_cast<char*>(std::malloc(512));
  int code = 0;
  if (tls && http && chunk) {
    // O IPMA e consultado sem autenticar o servidor, a pedido do utilizador.
    tls->setInsecure();
    tls->setTimeout(15);
    http->useHTTP10(true);
    http->setUserAgent(USER_AGENT);
    http->setTimeout(15000);
    // http:// (proxy na rede local) dispensa o TLS; https:// usa o WiFiClientSecure.
    const bool plain = std::strncmp(url, "http://", 7) == 0;
    if (plain ? http->begin(url) : http->begin(*tls, url)) {
      logMemory("HTTPS: antes do GET");
      code = http->GET();
      CPOS_LOGI("tempo", "HTTPS: GET devolveu %d", code);
      logMemory("HTTPS: depois do GET");
      if (code < 0) {
        char tlsError[128] = {};
        const int tlsCode = tls->lastError(tlsError, sizeof(tlsError));
        CPOS_LOGW("tempo", "HTTPS %d, TLS %d: %s", code, tlsCode,
                  tlsCode ? tlsError : "sem detalhe TLS");
        (void)tlsCode;
      }
      if (code == 200) {
        WiFiClient* stream = http->getStreamPtr();
        const int size = http->getSize();
        size_t received = 0;
        uint32_t lastData = millis();
        while ((size < 0 || received < static_cast<size_t>(size)) &&
               static_cast<uint32_t>(millis() - lastData) < 15000) {
          const size_t available = stream->available();
          if (available) {
            const int got = stream->readBytes(chunk, available < 512 ? available : 512);
            if (got > 0) {
              sink(chunk, static_cast<size_t>(got));
              received += static_cast<size_t>(got);
              lastData = millis();
            }
          } else if (!http->connected()) {
            break;
          } else {
            delay(5);
          }
        }
      }
      http->end();
    }
  }
  std::free(chunk);
  delete http;
  delete tls;
  return code;
}

// Pedido HTTPS numa tarefa propria. O loop principal continua a correr enquanto
// o TLS espera pelo servidor: o batimento e o espelho nao param, e a ponte nao
// reinicia o aparelho por silencio. Estado: 0 a correr, 1 terminado (a app
// consome), 2 abandonado (a tarefa liberta a memoria ao terminar).
constexpr uint32_t JOB_TIMEOUT_MS = 90000;
constexpr uint32_t WORKER_STACK = 10240;
enum class Stage : uint8_t { None, Forecast, Warnings };

struct FetchJob {
  char url[160] = {};
  char* body = nullptr;  // previsao: FORECAST_CAPACITY bytes
  size_t capacity = 0;
  size_t length = 0;
  bool overflow = false;
  LeitorAvisos* leitor = nullptr;  // avisos: alimentado aos bocados
  int code = 0;
  std::atomic<int> state{0};
};

Stage stage = Stage::None;
FetchJob* job = nullptr;
uint32_t jobStarted = 0;

void freeJob(FetchJob* j) {
  std::free(j->body);
  delete j->leitor;
  delete j;
}

void fetchWorker(void* arg) {
  FetchJob* j = static_cast<FetchJob*>(arg);
  const bool warnings = j->leitor != nullptr;
  j->code = httpsGet(j->url, [j, warnings](const char* data, size_t size) {
    if (warnings) {
      j->leitor->feed(data, size);
      return;
    }
    if (!j->body) return;
    if (j->length + size >= j->capacity) {
      j->overflow = true;
      return;
    }
    std::memcpy(j->body + j->length, data, size);
    j->length += size;
  });
  int expected = 0;
  if (!j->state.compare_exchange_strong(expected, 1)) freeJob(j);  // ja abandonado
#ifdef ARDUINO
  vTaskDelete(nullptr);
#endif
}

// Cria a tarefa do pedido; devolve false se faltar memoria.
bool spawnJob(Stage next) {
  FetchJob* j = new (std::nothrow) FetchJob;
  if (!j) return false;
  if (next == Stage::Forecast) {
    std::snprintf(j->url, sizeof(j->url), "%s/tempo/forecast/%lu.json", PROXY_BASE,
                  static_cast<unsigned long>(LOCAIS[local].id));
    j->body = static_cast<char*>(std::malloc(FORECAST_CAPACITY));
    j->capacity = FORECAST_CAPACITY - 1;  // deixa espaco para o '\0'
    if (!j->body) {
      delete j;
      return false;
    }
  } else {
    std::snprintf(j->url, sizeof(j->url), "%s/tempo/warnings.json", PROXY_BASE);
    j->leitor = new (std::nothrow) LeitorAvisos(LOCAIS[local].area);
    if (!j->leitor) {
      delete j;
      return false;
    }
  }
  job = j;
  stage = next;
  jobStarted = millis();
#ifdef ARDUINO
  if (xTaskCreate(fetchWorker, "tempo-https", WORKER_STACK, j, 1, nullptr) != pdPASS) {
    job = nullptr;
    stage = Stage::None;
    freeJob(j);
    return false;
  }
#else
  fetchWorker(j);  // host: sincrono
#endif
  logMemory(next == Stage::Forecast ? "tarefa da previsao criada" : "tarefa dos avisos criada");
  return true;
}

// Cache no microSD: a ultima previsao recebida com sucesso de cada local,
// em /tempo/<id>.json (no maximo FORECAST_CAPACITY bytes).
void cachePath(char* out, size_t size) {
  std::snprintf(out, size, "/tempo/%lu.json", static_cast<unsigned long>(LOCAIS[local].id));
}

void saveCache(const char* body, size_t length) {
#ifdef ARDUINO
  if (!SdBus::mount(true)) return;
  if (!SD.exists("/tempo")) SD.mkdir("/tempo");
  char path[32];
  cachePath(path, sizeof(path));
  if (SD.exists(path)) SD.remove(path);
  File file = SD.open(path, FILE_WRITE);
  if (!file) return;
  file.write(reinterpret_cast<const uint8_t*>(body), length);
  file.close();
#else
  (void)body;
  (void)length;
#endif
}

bool loadCache() {
#ifdef ARDUINO
  if (!SdBus::mount(true)) return false;
  char path[32];
  cachePath(path, sizeof(path));
  if (!SD.exists(path)) return false;
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  char* body = static_cast<char*>(std::malloc(FORECAST_CAPACITY));
  if (!body) {
    file.close();
    return false;
  }
  const size_t length = file.readBytes(body, FORECAST_CAPACITY - 1);
  file.close();
  body[length] = '\0';
  const size_t count = parsePrevisao(body, dias, MAX_DIAS, atualizado, sizeof(atualizado));
  std::free(body);
  if (!count) return false;
  diaCount = count;
  avisoCount = 0;
  loaded = true;
  fromCache = true;
  CPOS_LOGI("tempo", "previsao lida do microSD (%u dias)", static_cast<unsigned>(count));
  return true;
#else
  return false;
#endif
}

void finishWarnings(FetchJob* j) {
  avisoCount = 0;
  if (j->code == 200) {
    avisoCount = j->leitor->count();
    for (size_t i = 0; i < avisoCount; ++i) avisos[i] = j->leitor->aviso(i);
  } else {
    CPOS_LOGW("tempo", "avisos: HTTP %d", j->code);
  }
  CPOS_LOGI("tempo", "%s: %u dias, %u avisos", LOCAIS[local].nome,
            static_cast<unsigned>(diaCount), static_cast<unsigned>(avisoCount));
  freeJob(j);
  stage = Stage::None;
  phase = Phase::Idle;
  draw();
}

void finishForecast(FetchJob* j) {
  size_t count = 0;
  if (j->body) j->body[j->length] = '\0';
  if (j->code == 200 && j->body && !j->overflow) {
    count = parsePrevisao(j->body, dias, MAX_DIAS, atualizado, sizeof(atualizado));
    if (count) saveCache(j->body, j->length);
  }
  const int code = j->code;
  freeJob(j);
  stage = Stage::None;
  if (code != 200 || count == 0) {
    if (loadCache()) {
      phase = Phase::Idle;
      draw();
      return;
    }
    char text[64];
    if (code == 0) std::snprintf(text, sizeof(text), "Sem memoria para HTTPS.");
    else if (code < 0) std::snprintf(text, sizeof(text), "Falha HTTPS (%d).", code);
    else if (code != 200) std::snprintf(text, sizeof(text), "IPMA respondeu %d.", code);
    else std::snprintf(text, sizeof(text), "Previsao invalida.");
    fail(text);
    return;
  }
  diaCount = count;
  loaded = true;
  fromCache = false;
  // Avisos depois da previsao, tambem em tarefa propria.
  if (!spawnJob(Stage::Warnings)) {
    avisoCount = 0;
    phase = Phase::Idle;
    draw();
  }
}

void abandonJob() {
  FetchJob* j = job;
  job = nullptr;
  stage = Stage::None;
  int expected = 0;
  // Se a tarefa ainda corre, ela liberta o pedido ao terminar; senao libertamos nos.
  if (!j->state.compare_exchange_strong(expected, 2)) freeJob(j);
}

// Chamado em cada volta do loop enquanto a app esta em Fetch.
void fetchNow() {
  if (!job && stage == Stage::None) {
    const uint32_t free = ESP.getFreeHeap();
    const uint32_t block = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    if (free < MIN_FREE || block < MIN_BLOCK) {
      if (loadCache()) {
        phase = Phase::Idle;
        draw();
        return;
      }
      char text[64];
      std::snprintf(text, sizeof(text), "Pouca memoria: %u KB, bloco %u KB.",
                    static_cast<unsigned>(free / 1024), static_cast<unsigned>(block / 1024));
      fail(text);
      return;
    }
#ifdef CARDPUTER_DEBUG_MIRROR
    // Diagnostico do TLS: o registo do mbedtls/ssl_client mostra as fases do handshake.
    esp_log_level_set("ssl_client", ESP_LOG_DEBUG);
    esp_log_level_set("WiFiClientSecure", ESP_LOG_DEBUG);
    esp_log_level_set("esp-tls", ESP_LOG_DEBUG);
#endif
    if (!spawnJob(Stage::Forecast)) {
      fail("Sem memoria para a previsao.");
    }
    return;
  }
  if (!job) return;
  if (job->state.load() == 0) {
    if (static_cast<uint32_t>(millis() - jobStarted) >= JOB_TIMEOUT_MS) {
      const Stage current = stage;
      abandonJob();
      if (current == Stage::Forecast) {
        if (loadCache()) {
          phase = Phase::Idle;
          draw();
        } else {
          fail("O IPMA nao respondeu a tempo.");
        }
      } else {
        avisoCount = 0;
        phase = Phase::Idle;
        draw();
      }
    }
    return;
  }
  FetchJob* finished = job;
  job = nullptr;
  if (stage == Stage::Forecast) finishForecast(finished);
  else finishWarnings(finished);
}
}  // namespace

void open() {
  loadLocal();
  view = View::Previsao;
  if (!loaded) startFetch();
  else draw();
}

void close() {
  if (phase != Phase::Error) phase = Phase::Idle;
}

void update() {
  if (phase == Phase::WaitWifi) {
    if (WiFi.status() == WL_CONNECTED) {
      if (time(nullptr) < MIN_VALID_TIME) {
        configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
        phase = Phase::WaitClock;
        phaseStarted = millis();
      } else {
        phase = Phase::Fetch;
        CPOS_LOGI("tempo", "hora UTC: %lu", static_cast<unsigned long>(time(nullptr)));
      }
      draw();
      return;
    }
    if (static_cast<uint32_t>(millis() - phaseStarted) >= WIFI_TIMEOUT_MS) {
      fail("Sem Wi-Fi. Guarde uma rede (W).");
    }
  } else if (phase == Phase::WaitClock) {
    if (WiFi.status() != WL_CONNECTED) {
      fail("Wi-Fi desligado. Tente de novo.");
    } else if (time(nullptr) >= MIN_VALID_TIME) {
      phase = Phase::Fetch;
      CPOS_LOGI("tempo", "hora sincronizada UTC: %lu",
                static_cast<unsigned long>(time(nullptr)));
      draw();
    } else if (static_cast<uint32_t>(millis() - phaseStarted) >= CLOCK_TIMEOUT_MS) {
      fail("Falha ao sincronizar hora.");
    }
  } else if (phase == Phase::Fetch) {
    fetchNow();
  }
}

void handleKey(char key) {
  if (view == View::Confirmar) {
#ifdef CPOS_TEMPO_NEEDS_RESTART
    if (key == 'y') {
      AppStore::restartWithoutMesh(Screen::Tempo);
      // So chega aqui no emulador (no aparelho reinicia).
      if (AppStore::installerMode()) startFetch();
      return;
    }
#endif
    if (key == 'n') {
      view = View::Previsao;
      draw();
    }
    return;
  }
  if (phase == Phase::WaitWifi || phase == Phase::WaitClock || phase == Phase::Fetch) return;
  if (key == 'r') {
    startFetch();
  } else if (key == 'l') {
    cursor = local;
    view = View::Locais;
    draw();
  } else if (key == 'a') {
    avisoTop = 0;
    view = View::Avisos;
    draw();
  }
}

void handleEnter() {
  if (view == View::Locais) {
    const bool changed = cursor != local;
    local = cursor;
    saveLocal();
    if (changed || !loaded) {
      loaded = false;
      diaCount = avisoCount = 0;
      startFetch();
    } else {
      view = View::Previsao;
      draw();
    }
  } else if (view == View::Previsao && phase == Phase::Error) {
    startFetch();
  }
}

void handleDirection(Direction direction) {
  if (view == View::Locais) {
    if (direction == Direction::Up) cursor = cursor ? cursor - 1 : LOCAL_COUNT - 1;
    else if (direction == Direction::Down) cursor = (cursor + 1) % LOCAL_COUNT;
    else return;
    draw();
  } else if (view == View::Avisos) {
    if (direction == Direction::Up && avisoTop > 0) --avisoTop;
    else if (direction == Direction::Down && avisoTop + 1 < avisoCount) ++avisoTop;
    else return;
    draw();
  }
}

bool handleBack() {
  if (view != View::Previsao) {
    view = View::Previsao;
    draw();
    return true;
  }
#ifdef CPOS_TEMPO_NEEDS_RESTART
  // Sair do Tempo em modo instalador reinicia com Meshtastic.
  AppStore::leaveInstallerMode();
#endif
  return false;
}
}  // namespace Tempo
}  // namespace CardputerOS
