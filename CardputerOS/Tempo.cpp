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
#include <M5Cardputer.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <time.h>

namespace CardputerOS {
namespace Tempo {
namespace {
using namespace TempoIpma;

// Raiz de api.ipma.pt (cadeia *.ipma.pt -> GEANT TLS RSA 1 -> HARICA 2021).
const char HARICA_TLS_RSA_ROOT_2021[] = R"PEM(-----BEGIN CERTIFICATE-----
MIIFpDCCA4ygAwIBAgIQOcqTHO9D88aOk8f0ZIk4fjANBgkqhkiG9w0BAQsFADBs
MQswCQYDVQQGEwJHUjE3MDUGA1UECgwuSGVsbGVuaWMgQWNhZGVtaWMgYW5kIFJl
c2VhcmNoIEluc3RpdHV0aW9ucyBDQTEkMCIGA1UEAwwbSEFSSUNBIFRMUyBSU0Eg
Um9vdCBDQSAyMDIxMB4XDTIxMDIxOTEwNTUzOFoXDTQ1MDIxMzEwNTUzN1owbDEL
MAkGA1UEBhMCR1IxNzA1BgNVBAoMLkhlbGxlbmljIEFjYWRlbWljIGFuZCBSZXNl
YXJjaCBJbnN0aXR1dGlvbnMgQ0ExJDAiBgNVBAMMG0hBUklDQSBUTFMgUlNBIFJv
b3QgQ0EgMjAyMTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAIvC569l
mwVnlskNJLnQDmT8zuIkGCyEf3dRywQRNrhe7Wlxp57kJQmXZ8FHws+RFjZiPTgE
4VGC/6zStGndLuwRo0Xua2s7TL+MjaQenRG56Tj5eg4MmOIjHdFOY9TnuEFE+2uv
a9of08WRiFukiZLRgeaMOVig1mlDqa2YUlhu2wr7a89o+uOkXjpFc5gH6l8Cct4M
pbOfrqkdtx2z/IpZ525yZa31MJQjB/OCFks1mJxTuy/K5FrZx40d/JiZ+yykgmvw
Kh+OC19xXFyuQnspiYHLA6OZyoieC0AJQTPb5lh6/a6ZcMBaD9YThnEvdmn8kN3b
LW7R8pv1GmuebxWMevBLKKAiOIAkbDakO/IwkfN4E8/BPzWr8R0RI7VDIp4BkrcY
AuUR0YLbFQDMYTfBKnya4dC6s1BG7oKsnTH4+yPiAwBIcKMJJnkVU2DzOFytOOqB
AGMUuTNe3QvboEUHGjMJ+E20pwKmafTCWQWIZYVWrkvL4N48fS0ayOn7H6NhStYq
E613TBoYm5EPWNgGVMWX+Ko/IIqmhaZ39qb8HOLubpQzKoNQhArlT4b4UEV4AIHr
W2jjJo3Me1xR9BQsQL4aYB16cmEdH2MtiKrOokWQCPxrvrNQKlr9qEgYRtaQQJKQ
CoReaDH46+0N0x3GfZkYVVYnZS6NRcUk7M7jAgMBAAGjQjBAMA8GA1UdEwEB/wQF
MAMBAf8wHQYDVR0OBBYEFApII6ZgpJIKM+qTW8VX6iVNvRLuMA4GA1UdDwEB/wQE
AwIBhjANBgkqhkiG9w0BAQsFAAOCAgEAPpBIqm5iFSVmewzVjIuJndftTgfvnNAU
X15QvWiWkKQUEapobQk1OUAJ2vQJLDSle1mESSmXdMgHHkdt8s4cUCbjnj1AUz/3
f5Z2EMVGpdAgS1D0NTsY9FVqQRtHBmg8uwkIYtlfVUKqrFOFrJVWNlar5AWMxaja
H6NpvVMPxP/cyuN+8kyIhkdGGvMA9YCRotxDQpSbIPDRzbLrLFPCU3hKTwSUQZqP
JzLB5UkZv/HywouoCjkxKLR9YjYsTewfM7Z+d21+UPCfDtcRj88YxeMn/ibvBZ3P
zzfF0HvaO7AWhAw6k9a+F9sPPg4ZeAnHqQJyIkv3N3a6dcSFA1pj1bF1BcK5vZSt
jBWZp5N99sXzqnTPBIWUmAD04vnKJGW/4GKvyMX6ssmeVkjaef2WdhW+o45WxLM0
/L5H9MG0qPzVMIho7suuyWPEdr6sOBjhXlzPrjoiUevRi7PzKzMHVIf6tLITe7pT
BGIBnfHAT+7hOtSLIBD6Alfm78ELt5BGnBkpjNxvoEppaZS3JGWg/6w/zgH7IS79
aPib8qXPMThcFarmlwDB31qlpzmq6YR/PFGoOtmUW4y/Twhx5duoXNTSpv4Ao8YW
xw/ogM4cKGR0GQjTQuPOAF1/sdwTsOEFy9EgqoZ0njnnkf3/W9b3raYvAwtt41dU
63ZTGI0RmLo=
-----END CERTIFICATE-----
)PEM";

constexpr const char* USER_AGENT = "CardputerOS/0.3";
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
constexpr uint32_t CLOCK_TIMEOUT_MS = 20000;
constexpr time_t MIN_VALID_TIME = 1700000000;
constexpr uint32_t MIN_FREE = 40 * 1024;
constexpr uint32_t MIN_BLOCK = 20 * 1024;
constexpr size_t FORECAST_CAPACITY = 4096;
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
    drawStatus("A sincronizar a hora...", "Necessaria para HTTPS.");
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
    d.printf("IPMA %.2s/%.2s %.5s", atualizado + 8, atualizado + 5, atualizado + 11);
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
  if (MemoryManager::stats().freeHeap < 90u * 1024u)
    DebugMirror::pauseForTempo();
#endif
  if (WiFi.status() != WL_CONNECTED) Sabemos::autoConnectSaved();
  draw();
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
    tls->setCACert(HARICA_TLS_RSA_ROOT_2021);
    tls->setTimeout(15);
    http->useHTTP10(true);
    http->setUserAgent(USER_AGENT);
    http->setTimeout(15000);
    if (http->begin(*tls, url)) {
      code = http->GET();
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

void fetchNow() {
  const uint32_t free = ESP.getFreeHeap();
  const uint32_t block = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  if (free < MIN_FREE || block < MIN_BLOCK) {
    char text[64];
    std::snprintf(text, sizeof(text), "Pouca memoria: %u KB, bloco %u KB.",
                  static_cast<unsigned>(free / 1024), static_cast<unsigned>(block / 1024));
    fail(text);
    return;
  }
  char* body = static_cast<char*>(std::malloc(FORECAST_CAPACITY));
  if (!body) {
    fail("Sem memoria para a previsao.");
    return;
  }
  size_t length = 0;
  bool overflow = false;
  char url[112];
  std::snprintf(url, sizeof(url),
                "https://api.ipma.pt/open-data/forecast/meteorology/cities/daily/%lu.json",
                static_cast<unsigned long>(LOCAIS[local].id));
  const int code = httpsGet(url, [&](const char* data, size_t size) {
    if (length + size >= FORECAST_CAPACITY) {
      overflow = true;
      return;
    }
    std::memcpy(body + length, data, size);
    length += size;
  });
  body[length] = '\0';
  size_t count = 0;
  if (code == 200 && !overflow) {
    count = parsePrevisao(body, dias, MAX_DIAS, atualizado, sizeof(atualizado));
  }
  std::free(body);
  if (code != 200 || count == 0) {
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
  // Avisos (~40 KB): lidos aos bocados; um erro aqui nao apaga a previsao.
  avisoCount = 0;
  LeitorAvisos* leitor = new (std::nothrow) LeitorAvisos(LOCAIS[local].area);
  if (leitor) {
    const int avisosCode =
        httpsGet("https://api.ipma.pt/open-data/forecast/warnings/warnings_www.json",
                 [&](const char* data, size_t size) { leitor->feed(data, size); });
    if (avisosCode == 200) {
      avisoCount = leitor->count();
      for (size_t i = 0; i < avisoCount; ++i) avisos[i] = leitor->aviso(i);
    } else {
      CPOS_LOGW("tempo", "avisos: HTTP %d", avisosCode);
    }
    delete leitor;
  }
  CPOS_LOGI("tempo", "%s: %u dias, %u avisos", LOCAIS[local].nome,
            static_cast<unsigned>(diaCount), static_cast<unsigned>(avisoCount));
  phase = Phase::Idle;
  draw();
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
