#include "WifiCsi.h"
#include "CsiPlaces.h"
#include "CsiSignal.h"
#include "Ui.h"
#include "DebugLog.h"
#include "Sabemos.h"
#if defined(CARDPUTER_WIFI_SETUP_EXPERIMENTAL) && defined(CARDPUTER_INSTALLER_EXPERIMENTAL) && !defined(CARDPUTER_OS_NO_MESH)
#include "AppStore.h"
#define CPOS_CSI_NEEDS_RESTART 1
#endif
#if defined(CARDPUTER_WIFI_SETUP_EXPERIMENTAL) && defined(CARDPUTER_DEBUG_MIRROR)
#include "DebugMirror.h"
#endif
#include <M5Cardputer.h>
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef ARDUINO
#include <WiFi.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#endif
#ifdef ESP_PLATFORM
#include <ping/ping_sock.h>
#endif

namespace CardputerOS {
namespace WifiCsi {
namespace {
constexpr uint32_t CALIBRATION_MS = 10000;
constexpr uint32_t STALE_MS = 3000;
constexpr uint32_t DRAW_MS = 500;
CsiSignal::Detector detector;
bool running = false;
#ifdef ARDUINO
// A espera da rede guardada (Sabemos::autoConnectSaved), ate 20 s.
bool waitingWifi = false;
uint32_t waitStarted = 0;
#endif
bool connected = false;
bool apInfoAvailable = false;
bool receivedSample = false;
char ssid[33] = {};
int signalDbm = 0;
unsigned channel = 0;
char errorText[80] = {};
uint32_t started = 0;
uint32_t lastSample = 0;
uint32_t lastDraw = 0;
// Amostras por segundo (janela de 1 s), para mostrar se ha trafego suficiente.
uint32_t rateWindowStart = 0;
unsigned rateWindowCount = 0;
unsigned samplesPerSecond = 0;
bool trafficRunning = false;
// Vistas (tecla V): radar da intensidade, cascata 3D do sinal, grafico.
enum class View { Radar, Waterfall, Graph, Places };
View view = View::Radar;
constexpr uint32_t ANIMATION_MS = 200;

[[maybe_unused]] uint32_t drawInterval() {
  return view == View::Graph ? DRAW_MS : ANIMATION_MS;
}
// Presenca: uma pessoa a mexer-se altera o canal. Depois do ultimo
// movimento, a presenca mantem-se "provavel" durante este tempo (alguem
// parado quase nao altera o CSI).
constexpr uint32_t PRESENCE_HOLD_MS = 30000;
uint32_t lastMotionAt = 0;
bool motionSeen = false;
unsigned motionEvents = 0;
bool previousMotion = false;
// Inicio do evento atual: um "movimento" com minutos indica uma sala que
// mudou desde a calibracao (sugere-se C).
uint32_t motionSince = 0;
constexpr uint32_t LONG_MOTION_MS = 120000;
// Zona estimada (RSSI + forca do CSI); fica com o valor do ultimo movimento.
CsiSignal::RssiTracker rssiTracker;
CsiSignal::Zone zone = CsiSignal::Zone::None;
CsiSignal::ZoneWindow zoneWindow;
// Aprender lugares (impressao digital do CSI): L pede um nome, da 3 s para
// a pessoa ir para o sitio e grava 10 s do perfil das subportadoras.
enum class Learn { Off, Naming, Countdown, Recording };
Learn learn = Learn::Off;
char placeName[CsiPlaces::NAME_CAPACITY + 1] = {};
size_t placeNameLength = 0;
uint32_t learnStarted = 0;
CsiPlaces::Learner learner;
constexpr uint32_t COUNTDOWN_MS = 3000;
constexpr uint32_t RECORD_MS = 10000;
// Perfil atual suavizado (cerca de 0,5 s) e o lugar mais parecido.
float placeProfile[CsiPlaces::BINS] = {};
bool placeProfileReady = false;
CsiPlaces::Match placeMatch;
char placesMessage[40] = {};
bool confirmForget = false;
#ifdef CPOS_CSI_NEEDS_RESTART
bool confirmWifiRestart = false;
#endif
char bssidText[18] = {};
[[maybe_unused]] bool placesLoaded = false;

void setPlacesMessage(const char* text) {
  std::snprintf(placesMessage, sizeof(placesMessage), "%s", text);
}

[[maybe_unused]] void onProfileSample(const float* profile) {
  if (!profile) return;
  if (!placeProfileReady) {
    std::memcpy(placeProfile, profile, sizeof(placeProfile));
    placeProfileReady = true;
  } else {
    for (size_t i = 0; i < CsiPlaces::BINS; ++i) {
      placeProfile[i] += 0.1f * (profile[i] - placeProfile[i]);
    }
  }
  if (learn == Learn::Recording) learner.add(profile);
  placeMatch = CsiPlaces::match(placeProfile,
                                detector.calibrated() ? detector.baseline() : nullptr,
                                CsiPlaces::all(), CsiPlaces::count());
}

[[maybe_unused]] void updateLearning(uint32_t now) {
  if (learn == Learn::Countdown &&
      static_cast<uint32_t>(now - learnStarted) >= COUNTDOWN_MS) {
    learn = Learn::Recording;
    learnStarted = now;
    learner.begin(placeName);
    CPOS_LOGI("csi", "a aprender o lugar %s", placeName);
  } else if (learn == Learn::Recording &&
             static_cast<uint32_t>(now - learnStarted) >= RECORD_MS) {
    learn = Learn::Off;
    view = View::Places;
    CsiPlaces::Place place;
    if (!learner.finish(place)) {
      setPlacesMessage("Poucas amostras: tente de novo.");
      CPOS_LOGW("csi", "lugar %s nao aprendido: %u amostras", placeName, learner.samples());
      return;
    }
    if (!CsiPlaces::add(place)) {
      setPlacesMessage("Maximo de 8 lugares (X apaga).");
      return;
    }
    const bool saved = CsiPlaces::save(bssidText);
    char text[40];
    std::snprintf(text, sizeof(text), saved ? "%s guardado (%u am.)" : "%s so em memoria",
                  placeName, learner.samples());
    setPlacesMessage(text);
    CPOS_LOGI("csi", "lugar %s aprendido: %u amostras%s", placeName, learner.samples(),
              saved ? ", guardado no microSD" : "");
  }
}

[[maybe_unused]] void trackPresence(uint32_t now) {
  const bool motion = detector.calibrated() && detector.motion();
  if (motion) {
    lastMotionAt = now;
    motionSeen = true;
    if (!previousMotion) {
      ++motionEvents;
      motionSince = now;
      CPOS_LOGI("csi", "movimento detetado (evento %u, variacao %.4f)", motionEvents,
                detector.smoothed());
    }
  }
  previousMotion = motion;
}

[[maybe_unused]] void countSampleForRate(uint32_t now) {
  ++rateWindowCount;
  if (static_cast<uint32_t>(now - rateWindowStart) >= 1000) {
    samplesPerSecond = rateWindowCount;
    rateWindowCount = 0;
    rateWindowStart = now;
  }
}

[[maybe_unused]] void decayRate(uint32_t now) {
  if (static_cast<uint32_t>(now - rateWindowStart) >= 2000) {
    samplesPerSecond = rateWindowCount;
    rateWindowCount = 0;
    rateWindowStart = now;
  }
}

#ifdef ESP_PLATFORM
// O CSI so e medido em tramas recebidas do router. Sem trafego, o router
// envia pouco (beacons a ~10/s, por vezes filtrados) e a deteccao fica sem
// amostras: pings ao gateway a 20/s garantem respostas regulares.
esp_ping_handle_t pingHandle = nullptr;
volatile uint32_t pingReplies = 0;
volatile uint32_t pingTimeouts = 0;

void onPingSuccess(esp_ping_handle_t, void*) { ++pingReplies; }
void onPingTimeout(esp_ping_handle_t, void*) { ++pingTimeouts; }

void startTraffic() {
  if (pingHandle) return;
  const IPAddress gateway = WiFi.gatewayIP();
  if (gateway == IPAddress(0, 0, 0, 0)) {
    CPOS_LOGW("csi", "sem gateway: sem trafego de pings");
    return;
  }
  esp_ping_config_t config = ESP_PING_DEFAULT_CONFIG();
  IP_ADDR4(&config.target_addr, gateway[0], gateway[1], gateway[2], gateway[3]);
  config.count = ESP_PING_COUNT_INFINITE;
  config.interval_ms = 50;
  config.timeout_ms = 1000;
  config.data_size = 8;
  esp_ping_callbacks_t callbacks = {};
  callbacks.on_ping_success = onPingSuccess;
  callbacks.on_ping_timeout = onPingTimeout;
  pingReplies = pingTimeouts = 0;
  if (esp_ping_new_session(&config, &callbacks, &pingHandle) != ESP_OK) {
    pingHandle = nullptr;
    CPOS_LOGE("csi", "nao foi possivel criar a sessao de ping");
    return;
  }
  if (esp_ping_start(pingHandle) != ESP_OK) {
    esp_ping_delete_session(pingHandle);
    pingHandle = nullptr;
    CPOS_LOGE("csi", "nao foi possivel iniciar os pings");
    return;
  }
  trafficRunning = true;
  CPOS_LOGI("csi", "pings ao gateway %s a 20/s", gateway.toString().c_str());
}

void stopTraffic() {
  if (!pingHandle) return;
  esp_ping_stop(pingHandle);
  esp_ping_delete_session(pingHandle);
  pingHandle = nullptr;
  trafficRunning = false;
}
#else
[[maybe_unused]] void startTraffic() {}
[[maybe_unused]] void stopTraffic() {}
#endif

#ifdef ARDUINO
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
// Contadores de diagnostico do callback (porque nao ha amostras?).
struct CsiCounters {
  uint32_t total = 0;
  uint32_t tooShort = 0;
  uint32_t otherMac = 0;
  uint32_t wide = 0;
  uint32_t accepted = 0;
  uint32_t copied = 0;
  uint32_t rawChanges = 0;
  uint8_t lastOtherMac[6] = {};
};
CsiCounters counters;
uint8_t apAddress[6] = {};
int8_t pending[128] = {};
int pendingRssi = 0;
bool hasPending = false;
bool callbackRegistered = false;
bool csiEnabled = false;
wifi_ps_type_t previousPowerSave = WIFI_PS_NONE;
bool powerSaveChanged = false;

void resetCalibration(uint32_t now) {
  detector.reset();
  portENTER_CRITICAL(&mux);
  hasPending = false;
  counters = CsiCounters{};
  portEXIT_CRITICAL(&mux);
  receivedSample = false;
  started = now;
  rateWindowStart = now;
  rateWindowCount = 0;
  samplesPerSecond = 0;
  motionSeen = previousMotion = false;
  motionEvents = 0;
  lastMotionAt = 0;
  rssiTracker.reset();
  zone = CsiSignal::Zone::None;
  zoneWindow.reset();
  placeProfileReady = false;
  placeMatch = CsiPlaces::Match{};
}


void onCsi(void*, wifi_csi_info_t* info) {
  portENTER_CRITICAL(&mux);
  ++counters.total;
  if (!info || !info->buf || info->len < sizeof(pending)) {
    ++counters.tooShort;
  } else if (std::memcmp(info->mac, apAddress, sizeof(apAddress)) != 0) {
    ++counters.otherMac;
    std::memcpy(counters.lastOtherMac, info->mac, sizeof(counters.lastOtherMac));
  } else {
    // Canal de 40 MHz (cwb=1): o buffer comeca igualmente pelas 64
    // subportadoras do LLTF; usam-se essas em vez de deitar a trama fora.
    if (info->rx_ctrl.cwb != 0) ++counters.wide;
    ++counters.accepted;
    if (!hasPending) {
      if (counters.copied != 0 && std::memcmp(pending, info->buf, sizeof(pending)) != 0) {
        ++counters.rawChanges;
      }
      ++counters.copied;
      std::memcpy(pending, info->buf, sizeof(pending));
      pendingRssi = info->rx_ctrl.rssi;
      hasPending = true;
    }
  }
  portEXIT_CRITICAL(&mux);
}

void reportError(const char* operation, esp_err_t error) {
  std::snprintf(errorText, sizeof(errorText), "%s: %s", operation,
                esp_err_to_name(error));
  Serial.printf("CSI: %s\n", errorText);
}

bool release() {
  bool ok = true;
  stopTraffic();
  if (csiEnabled) {
    esp_err_t result = esp_wifi_set_csi(false);
    if (result != ESP_OK) {
      reportError("Desativar CSI", result);
      ok = false;
    } else csiEnabled = false;
  }
  running = false;
  esp_err_t result;
  if (callbackRegistered) {
    result = esp_wifi_set_csi_rx_cb(nullptr, nullptr);
    if (result != ESP_OK) {
      reportError("Remover callback", result);
      ok = false;
    } else callbackRegistered = false;
  }
  if (powerSaveChanged) {
    result = esp_wifi_set_ps(previousPowerSave);
    if (result != ESP_OK) {
      reportError("Restaurar Wi-Fi", result);
      ok = false;
    } else {
      powerSaveChanged = false;
    }
  }
  return ok;
}

bool refreshAccessPoint(bool initial, uint32_t now) {
  connected = WiFi.status() == WL_CONNECTED;
  if (!connected) {
    apInfoAvailable = false;
    return false;
  }
  wifi_ap_record_t ap = {};
  const esp_err_t result = esp_wifi_sta_get_ap_info(&ap);
  if (result != ESP_OK) {
    apInfoAvailable = false;
    return false;
  }
  apInfoAvailable = true;
  std::memcpy(ssid, ap.ssid, sizeof(ssid) - 1);
  ssid[sizeof(ssid) - 1] = '\0';
  signalDbm = ap.rssi;
  const bool channelChanged = channel != ap.primary;
  channel = ap.primary;
  bool changed;
  portENTER_CRITICAL(&mux);
  changed = std::memcmp(apAddress, ap.bssid, sizeof(apAddress)) != 0;
  if (changed) {
    std::memcpy(apAddress, ap.bssid, sizeof(apAddress));
    hasPending = false;
  }
  portEXIT_CRITICAL(&mux);
  if ((changed || channelChanged) && !initial) resetCalibration(now);
  if (changed || !placesLoaded) {
    std::snprintf(bssidText, sizeof(bssidText), "%02x:%02x:%02x:%02x:%02x:%02x",
                  ap.bssid[0], ap.bssid[1], ap.bssid[2], ap.bssid[3], ap.bssid[4],
                  ap.bssid[5]);
    placesLoaded = true;
    if (CsiPlaces::load(bssidText) == CsiPlaces::LoadResult::OtherNetwork) {
      setPlacesMessage("Lugares de outro router ignorados.");
    }
  }
  return true;
}
#endif

void drawHistory(int x, int y, int width, int height) {
  auto& display = M5Cardputer.Display;
  display.fillRect(x, y, width, height, Ui::UI_SURFACE);
  const size_t count = detector.historyCount();
  if (!count) return;
  // Escala: o limite fica a meia altura; acima de 2x o limite corta.
  const float top = detector.calibrated() && detector.threshold() > 0
    ? detector.threshold() * 2.0f : 0.2f;
  const int barWidth = width / static_cast<int>(CsiSignal::Detector::HISTORY);
  for (size_t i = 0; i < count; ++i) {
    const float value = detector.history(i);
    int barHeight = static_cast<int>(value / top * static_cast<float>(height));
    if (barHeight > height) barHeight = height;
    if (barHeight < 1) barHeight = 1;
    const bool over = detector.calibrated() && value > detector.threshold();
    display.fillRect(x + static_cast<int>(i) * barWidth, y + height - barHeight,
                     barWidth > 1 ? barWidth - 1 : 1, barHeight,
                     over ? Ui::UI_NEGATIVE : Ui::UI_ACCENT);
  }
  if (detector.calibrated()) {
    display.drawLine(x, y + height / 2, x + width - 1, y + height / 2, Ui::UI_SUBTEXT);
  }
}

// Intensidade do movimento relativa ao limite (1 = no limite).
float intensity() {
  if (!detector.calibrated() || detector.threshold() <= 0) return 0;
  return detector.smoothed() / detector.threshold();
}

bool presenceActive() {
  return motionSeen &&
    static_cast<uint32_t>(millis() - lastMotionAt) < PRESENCE_HOLD_MS;
}

// Zona heuristica mais frequente nas ultimas ~2 s de movimento.
[[maybe_unused]] void updateZone() {
  if (!detector.calibrated() || !detector.motion()) return;
  const float drop = rssiTracker.drop();
  const float force = intensity();
  zoneWindow.add(CsiSignal::classifyZone(true, drop, force));
  const CsiSignal::Zone next = zoneWindow.current();
  if (next != zone) {
    CPOS_LOGI("csi", "zona estimada: %s (RSSI %.1f dB abaixo da base, forca %.1fx)",
              CsiSignal::zoneName(next), drop, force);
  }
  zone = next;
}

void drawPerson(int x, int y, uint16_t color) {
  auto& display = M5Cardputer.Display;
  display.drawCircle(x, y - 7, 3, color);
  display.drawLine(x, y - 4, x, y + 3, color);
  display.drawLine(x - 4, y - 2, x + 4, y - 2, color);
  display.drawLine(x, y + 3, x - 3, y + 8, color);
  display.drawLine(x, y + 3, x + 3, y + 8, color);
}

// Radar centrado no Cardputer, com o router em cima. O raio do eco mostra a
// INTENSIDADE da alteracao; o boneco fixo e um simbolo, nao uma posicao.
void drawRadar(int cx, int cy, int radius) {
  auto& display = M5Cardputer.Display;
  display.drawCircle(cx, cy, radius, Ui::UI_SURFACE);
  display.drawCircle(cx, cy, radius * 2 / 3, Ui::UI_SURFACE);
  display.drawCircle(cx, cy, radius / 3, Ui::UI_SURFACE);
  display.drawLine(cx - radius, cy, cx + radius, cy, Ui::UI_SURFACE);
  display.drawLine(cx, cy - radius, cx, cy + radius, Ui::UI_SURFACE);
  const float angle = static_cast<float>(millis() % 2400) / 2400.0f * 6.2832f;
  for (int trail = 3; trail >= 0; --trail) {
    const float a = angle - static_cast<float>(trail) * 0.12f;
    display.drawLine(cx, cy, cx + static_cast<int>(std::cos(a) * radius),
                     cy + static_cast<int>(std::sin(a) * radius),
                     trail == 0 ? Ui::UI_ACCENT : Ui::UI_SURFACE);
  }
  const float level = intensity();
  const bool motion = detector.motion();
  int echo = static_cast<int>(level * static_cast<float>(radius) / 2.0f);
  if (echo > radius) echo = radius;
  if (echo >= 2) {
    const uint16_t color = motion ? Ui::UI_NEGATIVE : Ui::UI_POSITIVE;
    display.drawCircle(cx, cy, echo, color);
    if (echo > 4) display.drawCircle(cx, cy, echo - 2, color);
  }
  // Router (topo) e simbolo fixo de movimento recente (centro).
  display.fillRect(cx - 3, cy - radius - 2, 7, 4, Ui::UI_ACCENT);
  display.drawLine(cx, cy - radius - 2, cx, cy - radius - 5, Ui::UI_ACCENT);
  if (presenceActive()) {
    drawPerson(cx, cy, motion ? Ui::UI_NEGATIVE : Ui::UI_ACCENT);
  } else {
    display.fillRect(cx - 2, cy - 1, 5, 3, Ui::UI_TEXT);
  }
}

// Cascata 3D: amplitude de cada subportadora (eixo X) ao longo do tempo
// (profundidade). Uma pessoa a mexer-se faz ondular as linhas da frente.
void drawWaterfall(int x, int baseY, int maxHeight) {
  auto& display = M5Cardputer.Display;
  const size_t rows = detector.profileCount();
  if (!rows) return;
  constexpr int STEP_X = 3;
  constexpr int DEPTH_X = 4;
  constexpr int DEPTH_Y = 3;
  const bool motion = detector.motion();
  // Do mais antigo (atras, acima a direita) para o mais recente (frente).
  for (size_t row = 0; row < rows; ++row) {
    const int depth = static_cast<int>(rows - 1 - row);
    const int ox = x + depth * DEPTH_X;
    const int oy = baseY - depth * DEPTH_Y;
    const bool newest = depth == 0;
    const uint16_t color = newest ? (motion ? Ui::UI_NEGATIVE : Ui::UI_ACCENT)
                         : depth < 4 ? Ui::UI_TEXT : Ui::UI_SUBTEXT;
    int previousX = ox;
    int previousY = oy - detector.profile(row, 0) * maxHeight / 255;
    for (size_t bin = 1; bin < CsiSignal::Detector::BINS; ++bin) {
      const int px = ox + static_cast<int>(bin) * STEP_X;
      const int py = oy - detector.profile(row, bin) * maxHeight / 255;
      display.drawLine(previousX, previousY, px, py, color);
      previousX = px;
      previousY = py;
    }
  }
  // Eixos da frente: subportadoras (X) e tempo (profundidade).
  const int axisEnd = x + static_cast<int>(CsiSignal::Detector::BINS - 1) * STEP_X;
  display.drawLine(x, baseY + 2, axisEnd, baseY + 2, Ui::UI_SURFACE);
  display.drawLine(axisEnd, baseY + 2,
                   axisEnd + static_cast<int>(CsiSignal::Detector::PROFILE_ROWS - 1) * DEPTH_X,
                   baseY + 2 - static_cast<int>(CsiSignal::Detector::PROFILE_ROWS - 1) * DEPTH_Y,
                   Ui::UI_SURFACE);
}

void drawPresenceText(int x, int y, bool compact) {
  auto& display = M5Cardputer.Display;
  const uint32_t sinceMotion = static_cast<uint32_t>(millis() - lastMotionAt);
  const bool presence = motionSeen && sinceMotion < PRESENCE_HOLD_MS;
  display.setCursor(x, y);
  if (detector.motion()) {
    display.setTextColor(Ui::UI_NEGATIVE, Ui::UI_BACKGROUND);
    display.print("MOVIMENTO POSSIVEL");
  } else if (presence) {
    display.setTextColor(Ui::UI_ACCENT, Ui::UI_BACKGROUND);
    display.printf(compact ? "Mov. ha %us" : "Movimento ha %us",
                   static_cast<unsigned>(sinceMotion / 1000));
  } else {
    display.setTextColor(Ui::UI_POSITIVE, Ui::UI_BACKGROUND);
    display.print("Sem movimento");
  }
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void drawLearning() {
  auto& display = M5Cardputer.Display;
  const uint32_t elapsed = static_cast<uint32_t>(millis() - learnStarted);
  display.setCursor(3, 45);
  if (learn == Learn::Naming) {
    display.print("Nome do lugar (ex: sofa):");
    display.setCursor(3, 58);
    display.setTextColor(Ui::UI_ACCENT, Ui::UI_BACKGROUND);
    display.printf("%s_", placeName);
    display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 76);
    display.print("ENTER: ir para o sitio e gravar");
    display.setCursor(3, 88);
    display.print("BACKSPACE: apagar ou cancelar");
  } else if (learn == Learn::Countdown) {
    display.setTextColor(Ui::UI_ACCENT, Ui::UI_BACKGROUND);
    display.printf("Va para: %s", placeName);
    display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 60);
    const unsigned left = elapsed >= COUNTDOWN_MS
      ? 0 : static_cast<unsigned>((COUNTDOWN_MS - elapsed + 999) / 1000);
    display.printf("A gravacao comeca em %us", left);
    display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 76);
    display.print("Fique parado nesse sitio.");
  } else {
    display.setTextColor(Ui::UI_NEGATIVE, Ui::UI_BACKGROUND);
    display.printf("A APRENDER: %s", placeName);
    display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 60);
    const unsigned left = elapsed >= RECORD_MS
      ? 0 : static_cast<unsigned>((RECORD_MS - elapsed + 999) / 1000);
    display.printf("Faltam %us | amostras %u", left, learner.samples());
    const int width = 234;
    const uint32_t done = elapsed > RECORD_MS ? RECORD_MS : elapsed;
    display.fillRect(3, 74, width, 6, Ui::UI_SURFACE);
    display.fillRect(3, 74, static_cast<int>(width * done / RECORD_MS), 6, Ui::UI_ACCENT);
    display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 88);
    display.print("Fique parado; BACK cancela");
  }
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

// Vista "Lugares": o lugar mais parecido e a semelhanca de cada um.
void drawPlaces() {
  auto& display = M5Cardputer.Display;
  const size_t total = CsiPlaces::count();
  display.setCursor(3, 45);
  if (total == 0) {
    display.print("Nenhum lugar aprendido.");
    display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 58);
    display.print("L: ensinar um sitio (10 s)");
    display.setCursor(3, 70);
    display.print("Ex: sofa, porta, secretaria");
  } else if (!placeProfileReady) {
    display.print("Lugar: a medir...");
  } else if (placeMatch.index < 0) {
    display.setTextColor(Ui::UI_POSITIVE, Ui::UI_BACKGROUND);
    display.print("Lugar: como na calibracao");
  } else {
    const bool sure = placeMatch.confidence >= 0.15f;
    display.setTextColor(sure ? Ui::UI_ACCENT : Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.printf(sure ? "Lugar: %s (%u%%)" : "Lugar: %s? (%u%%)",
                   CsiPlaces::at(static_cast<size_t>(placeMatch.index)).name,
                   static_cast<unsigned>(placeMatch.confidence * 100.0f + 0.5f));
  }
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
  if (total && placeProfileReady) {
    // Ordena por distancia (mais parecido primeiro) e mostra ate 4.
    size_t order[CsiPlaces::MAX_PLACES];
    for (size_t i = 0; i < total; ++i) order[i] = i;
    for (size_t i = 1; i < total; ++i) {
      for (size_t j = i; j > 0 &&
           placeMatch.distances[order[j]] < placeMatch.distances[order[j - 1]]; --j) {
        const size_t swap = order[j];
        order[j] = order[j - 1];
        order[j - 1] = swap;
      }
    }
    float worst = 0;
    for (size_t i = 0; i < total; ++i) {
      if (placeMatch.distances[i] > worst) worst = placeMatch.distances[i];
    }
    for (size_t row = 0; row < total && row < 4; ++row) {
      const size_t index = order[row];
      const int y = 58 + static_cast<int>(row) * 10;
      const bool best = static_cast<int>(index) == placeMatch.index;
      display.setTextColor(best ? Ui::UI_ACCENT : Ui::UI_TEXT, Ui::UI_BACKGROUND);
      display.setCursor(3, y);
      display.print(CsiPlaces::at(index).name);
      // Barra: 100% = distancia zero; 0% = o lugar mais diferente.
      const float similarity = worst > 0 ? 1.0f - placeMatch.distances[index] / (worst * 1.25f) : 1.0f;
      const int bar = static_cast<int>(120.0f * (similarity < 0 ? 0 : similarity));
      display.fillRect(110, y + 1, 120, 6, Ui::UI_SURFACE);
      display.fillRect(110, y + 1, bar, 6, best ? Ui::UI_ACCENT : Ui::UI_SUBTEXT);
    }
  }
  display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
  display.setCursor(3, 100);
  if (placesMessage[0]) {
    display.print(placesMessage);
  } else {
    display.printf("L aprender X apagar (%u/%u)", static_cast<unsigned>(total),
                   static_cast<unsigned>(CsiPlaces::MAX_PLACES));
  }
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void draw() {
#ifdef CPOS_CSI_NEEDS_RESTART
  if (confirmWifiRestart) {
    Ui::frame("WI-FI CSI | REINICIAR", "Y confirmar   N cancelar");
    auto& display = M5Cardputer.Display;
    display.setCursor(3, 30);
    display.print("Reiniciar sem Meshtastic?");
    display.setCursor(3, 46);
#ifdef CARDPUTER_DEBUG_MIRROR
    display.print("O espelho de debug sera pausado.");
#else
    display.print("A malha fica desligada.");
#endif
    display.setCursor(3, 62);
    display.print("Ao sair, Meshtastic volta.");
    return;
  }
#endif
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  Ui::frame("WI-FI CSI | EXPERIMENTAL", "W Wi-Fi V vista C cal R BACK");
#else
  Ui::frame("WI-FI CSI | EXPERIMENTAL", "V vista C calibrar R tentar BACK");
#endif
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 21);
  if (!connected) {
    display.print("Wi-Fi: desligado");
  } else if (!apInfoAvailable) {
    display.print("Wi-Fi: dados indisponiveis");
  } else {
    display.print("Wi-Fi: ");
    display.print(ssid[0] ? Ui::displayName(String(ssid), 29) : String("(oculta)"));
    if (std::strlen(ssid) > 29) display.print('~');
  }
  display.setCursor(3, 32);
  if (connected && apInfoAvailable) {
    display.printf("Sinal: %d dBm | Canal: %u", signalDbm, channel);
    if (running) display.printf(" | %u/s", samplesPerSecond);
  } else {
    display.print("Sinal: indisponivel");
  }
  display.setCursor(3, 49);
  if (errorText[0]) {
    display.print(Ui::displayName(String(errorText), 39));
    display.setCursor(3, 64);
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    display.print(connected ? "Verifique o CSI." : "W: ligar Wi-Fi");
#else
    display.print(connected ? "Verifique o CSI." : "Wi-Fi: Definicoes > W");
#endif
    display.setCursor(3, 76);
    display.print("R: tentar novamente");
    return;
  }
  if (!running) {
    display.print("CSI indisponivel.");
    return;
  }
  const bool fresh = receivedSample &&
    static_cast<uint32_t>(millis() - lastSample) <= STALE_MS;
  if (learn != Learn::Off) {
    drawLearning();
    return;
  }
  display.setCursor(3, 45);
  if (!apInfoAvailable) {
    display.print("Aguardar rede");
  } else if (!fresh && !detector.calibrated()) {
    display.print("Sem amostras CSI");
    display.setCursor(3, 56);
    display.print(trafficRunning ? "Router nao responde aos pings."
                                 : "Gere trafego Wi-Fi.");
  } else if (!detector.calibrated()) {
    const uint32_t elapsed = static_cast<uint32_t>(millis() - started);
    const unsigned remaining = elapsed >= CALIBRATION_MS
      ? 0 : static_cast<unsigned>((CALIBRATION_MS - elapsed + 999) / 1000);
    display.setTextColor(Ui::UI_ACCENT, Ui::UI_BACKGROUND);
    display.printf("A calibrar: %us - fique quieto", remaining);
    display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 56);
    display.printf("Amostras: %u", detector.samples());
  } else if (!fresh) {
    display.print("Sem amostras");
    display.setCursor(3, 56);
    display.print("Gere trafego Wi-Fi.");
  } else if (view == View::Places) {
    drawPlaces();
    return;
  } else if (view == View::Radar) {
    drawRadar(40, 78, 33);
    drawPresenceText(84, 45, true);
    display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.setCursor(84, 56);
    display.printf("Var %.3f Lim %.3f", detector.smoothed(), detector.threshold());
    display.setCursor(84, 67);
    if (detector.motion() &&
        static_cast<uint32_t>(millis() - motionSince) >= LONG_MOTION_MS) {
      display.setTextColor(Ui::UI_ACCENT, Ui::UI_BACKGROUND);
      display.print("Ativo >2 min: C recalibra");
      display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    } else {
      if (CsiPlaces::count() == 0) {
        display.print("Alvo: L ensina");
      } else if (!placeProfileReady || placeMatch.index < 0) {
        display.print("Alvo: nao reconhecido");
      } else {
        display.printf("Alvo: %s?", CsiPlaces::at(static_cast<size_t>(placeMatch.index)).name);
      }
    }
    display.setCursor(84, 80);
    display.print("Zona (estimativa):");
    display.setCursor(84, 90);
    display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
    display.print(presenceActive() && zone != CsiSignal::Zone::None
                    ? CsiSignal::zoneName(zone) : "-");
    display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.setCursor(84, 100);
    if (rssiTracker.ready()) {
      display.printf("RSSI %+.1f dB vs base", -rssiTracker.drop());
    } else {
      display.print("Router em cima");
    }
    display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
    return;
  } else if (view == View::Waterfall) {
    drawPresenceText(3, 45, false);
    drawWaterfall(8, 100, 18);
    display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 105);
    display.print("3D: subportadoras x tempo");
    display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
    return;
  } else {
    drawPresenceText(3, 45, false);
    display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
    display.setCursor(3, 56);
    display.printf("Var %.3f Lim %.3f Ev %u", detector.smoothed(), detector.threshold(),
                   motionEvents);
    display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
  }
  drawHistory(3, 68, 234, 34);
  display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
  display.setCursor(3, 105);
  display.print("Pessoas: so movimento, nao identifica");
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}
}

void open() {
#ifdef CPOS_CSI_NEEDS_RESTART
  confirmWifiRestart = false;
#endif
  detector.reset();
  errorText[0] = '\0';
  running = false;
  connected = apInfoAvailable = receivedSample = false;
  ssid[0] = '\0';
  started = lastSample = lastDraw = 0;
#ifdef ARDUINO
  if ((csiEnabled || callbackRegistered || powerSaveChanged) && !release()) {
    connected = WiFi.status() == WL_CONNECTED;
    draw();
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    // Liga a rede guardada; update() volta a abrir quando ligar.
    Sabemos::autoConnectSaved();
    waitingWifi = true;
    waitStarted = millis();
    std::snprintf(errorText, sizeof(errorText), "A ligar a rede guardada...");
    draw();
    return;
  }
  waitingWifi = false;
  if (!refreshAccessPoint(true, millis())) {
    std::snprintf(errorText, sizeof(errorText), connected
      ? "Nao foi possivel consultar a rede."
      : "Wi-Fi desligado.");
    draw();
    return;
  }
  resetCalibration(millis());
  esp_err_t result = esp_wifi_get_ps(&previousPowerSave);
  if (result == ESP_OK && previousPowerSave != WIFI_PS_NONE) {
    result = esp_wifi_set_ps(WIFI_PS_NONE);
    if (result == ESP_OK) powerSaveChanged = true;
  }
  if (result != ESP_OK) {
    reportError("Preparar Wi-Fi", result);
    draw();
    return;
  }
  wifi_csi_config_t config = {};
  config.lltf_en = true;
  result = esp_wifi_set_csi_config(&config);
  if (result == ESP_OK) {
    result = esp_wifi_set_csi_rx_cb(onCsi, nullptr);
    callbackRegistered = result == ESP_OK;
  }
  if (result == ESP_OK) {
    result = esp_wifi_set_csi(true);
    csiEnabled = result == ESP_OK;
  }
  if (result != ESP_OK) {
    reportError("Iniciar CSI", result);
    release();
    draw();
    return;
  }
  running = true;
  started = lastDraw = rateWindowStart = millis();
  startTraffic();
  CPOS_LOGI("csi", "ativo no canal %u (%d dBm)", channel, signalDbm);
#else
  std::snprintf(errorText, sizeof(errorText), "CSI requer o Cardputer.");
#endif
  draw();
}

void close() {
  learn = Learn::Off;
#ifdef CPOS_CSI_NEEDS_RESTART
  confirmWifiRestart = false;
#endif
#ifdef ARDUINO
  waitingWifi = false;
  if (csiEnabled || callbackRegistered || powerSaveChanged) release();
#endif
}

#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void openWifiSetup() {
  learn = Learn::Off;
#ifdef ARDUINO
  waitingWifi = false;
  if ((csiEnabled || callbackRegistered || powerSaveChanged) && !release()) {
    draw();
    return;
  }
#endif
#ifdef CARDPUTER_DEBUG_MIRROR
  DebugMirror::pauseForWifi();
#endif
  Sabemos::openWifiSettingsFromCsi();
}
#endif

void handleKey(char key) {
#ifdef CPOS_CSI_NEEDS_RESTART
  if (confirmWifiRestart) {
    if (key == 'y') {
      confirmWifiRestart = false;
      AppStore::restartWithoutMesh(Screen::WifiCsi);
      if (AppStore::installerMode()) openWifiSetup();
    } else if (key == 'n') {
      confirmWifiRestart = false;
      draw();
    }
    return;
  }
#endif
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (key == 'w') {
#ifdef CPOS_CSI_NEEDS_RESTART
    if (!AppStore::installerMode()) {
      confirmWifiRestart = true;
      draw();
      return;
    }
#endif
    openWifiSetup();
    return;
  }
#endif
#ifdef ARDUINO
  if (key == 'r') {
    open();
    return;
  }
#endif
  if (key != 'x') confirmForget = false;
  if (key == 'v') {
    view = view == View::Radar ? View::Waterfall
         : view == View::Waterfall ? View::Graph
         : view == View::Graph ? View::Places : View::Radar;
    placesMessage[0] = '\0';
    draw();
    return;
  }
  if (key == 'l') {
    if (!running || !receivedSample) {
      setPlacesMessage("Sem amostras CSI para aprender.");
      view = View::Places;
    } else {
      learn = Learn::Naming;
      placeName[0] = '\0';
      placeNameLength = 0;
      placesMessage[0] = '\0';
    }
    draw();
    return;
  }
  if (key == 'x' && view == View::Places) {
    if (!confirmForget) {
      confirmForget = true;
      setPlacesMessage("X de novo apaga todos.");
    } else {
      confirmForget = false;
      CsiPlaces::forget();
      placeMatch = CsiPlaces::Match{};
      setPlacesMessage("Lugares apagados.");
      CPOS_LOGI("csi", "lugares apagados");
    }
    draw();
    return;
  }
  if (key != 'c' || !running) return;
#ifdef ARDUINO
  resetCalibration(millis());
#else
  detector.reset();
#endif
  draw();
}

bool wantsTextInput() { return learn == Learn::Naming; }

bool capturesKeys() { return learn != Learn::Off; }

void processKeys(const Keyboard_Class::KeysState& keys) {
  if (learn == Learn::Naming) {
    if (keys.del) {
      if (placeNameLength > 0) {
        placeName[--placeNameLength] = '\0';
      } else {
        learn = Learn::Off;
      }
    } else if (keys.enter) {
      if (placeNameLength > 0) {
        learn = Learn::Countdown;
        learnStarted = millis();
      }
    } else {
      for (char key : keys.word) {
        if (placeNameLength >= CsiPlaces::NAME_CAPACITY) break;
        if (key < ' ' || key > '~' || key == ';' || key == ',') continue;
        placeName[placeNameLength++] = key;
        placeName[placeNameLength] = '\0';
      }
    }
  } else if (keys.del) {
    learn = Learn::Off;
    setPlacesMessage("Aprendizagem cancelada.");
    view = View::Places;
  }
  draw();
}

void update() {
#ifdef ARDUINO
  if (waitingWifi) {
    if (WiFi.status() == WL_CONNECTED) {
      open();
    } else if (static_cast<uint32_t>(millis() - waitStarted) >= 20000) {
      waitingWifi = false;
      std::snprintf(errorText, sizeof(errorText), "Sem Wi-Fi: a rede guardada nao ligou.");
      draw();
    }
    return;
  }
  if (!running) return;
  if (WiFi.status() != WL_CONNECTED) {
    connected = apInfoAvailable = false;
    std::snprintf(errorText, sizeof(errorText), "Wi-Fi desligado.");
    release();
    draw();
    return;
  }
  const uint32_t now = millis();
  updateLearning(now);
  if (static_cast<uint32_t>(now - lastDraw) >= drawInterval()) {
    refreshAccessPoint(false, now);
  }
  int8_t sample[128];
  int sampleRssi = 0;
  bool available;
  portENTER_CRITICAL(&mux);
  available = hasPending;
  if (available) {
    std::memcpy(sample, pending, sizeof(sample));
    sampleRssi = pendingRssi;
    hasPending = false;
  }
  portEXIT_CRITICAL(&mux);
  if (apInfoAvailable && available && detector.sample(sample, sizeof(sample))) {
    lastSample = now;
    receivedSample = true;
    countSampleForRate(now);
    rssiTracker.add(sampleRssi, !detector.calibrated());
    trackPresence(now);
    updateZone();
    onProfileSample(detector.current());
  } else {
    decayRate(now);
  }
  if (apInfoAvailable && !detector.calibrated() && receivedSample &&
      static_cast<uint32_t>(now - lastSample) <= STALE_MS &&
      static_cast<uint32_t>(now - started) >= CALIBRATION_MS) {
    if (detector.calibrate()) {
      CPOS_LOGI("csi", "calibrado: %u amostras, limite %.4f", detector.samples(),
                detector.threshold());
    }
  }
  static uint32_t lastDiagnostic = 0;
  if (static_cast<uint32_t>(now - lastDiagnostic) >= 5000) {
    lastDiagnostic = now;
    CsiCounters snapshot;
    portENTER_CRITICAL(&mux);
    snapshot = counters;
    portEXIT_CRITICAL(&mux);
#ifdef ESP_PLATFORM
    const unsigned replies = pingReplies;
    const unsigned timeouts = pingTimeouts;
#else
    const unsigned replies = 0;
    const unsigned timeouts = 0;
#endif
    (void)replies;
    (void)timeouts;
    (void)snapshot;
    unsigned activeBins = 0;
    float peakBin = 0;
    if (receivedSample) {
      for (size_t i = 0; i < CsiSignal::Detector::BINS; ++i) {
        const float value = detector.current()[i];
        if (value > 0) ++activeBins;
        if (value > peakBin) peakBin = value;
      }
    }
    (void)activeBins;
    (void)peakBin;
    CPOS_LOGI("csi", "callbacks %u: aceites %u (40MHz %u), curtos %u, outro MAC %u "
              "(%02x:%02x:%02x:%02x:%02x:%02x); pings ok %u falhas %u; %u/s; "
              "perfil %u bins pico %.4f var %.6f suav %.6f limite %.6f; "
              "brutas %u mudancas %u",
              static_cast<unsigned>(snapshot.total), static_cast<unsigned>(snapshot.accepted),
              static_cast<unsigned>(snapshot.wide), static_cast<unsigned>(snapshot.tooShort),
              static_cast<unsigned>(snapshot.otherMac), snapshot.lastOtherMac[0],
              snapshot.lastOtherMac[1], snapshot.lastOtherMac[2], snapshot.lastOtherMac[3],
              snapshot.lastOtherMac[4], snapshot.lastOtherMac[5], replies, timeouts,
              samplesPerSecond, activeBins, static_cast<double>(peakBin),
              static_cast<double>(detector.score()), static_cast<double>(detector.smoothed()),
              static_cast<double>(detector.threshold()), static_cast<unsigned>(snapshot.copied),
              static_cast<unsigned>(snapshot.rawChanges));
  }
  if (static_cast<uint32_t>(now - lastDraw) >= drawInterval()) {
    lastDraw = now;
    draw();
  }
#endif
}
}
}
