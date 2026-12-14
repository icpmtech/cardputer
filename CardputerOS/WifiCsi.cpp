#include "WifiCsi.h"
#include "CsiSignal.h"
#include "Ui.h"
#include "DebugLog.h"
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
enum class View { Radar, Waterfall, Graph };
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
// Posicao desenhada (suavizada): angulo em graus a partir do router e
// distancia relativa ao raio do radar.
float personAngle = 75.0f;
float personDistance = 0.9f;
bool personPlaced = false;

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
  personPlaced = false;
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

// Zona e posicao seguem as ultimas ~2 s de movimento: a zona e a mais
// frequente na janela; a posicao e suavizada para o boneco deslizar.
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
  float angle, distance;
  CsiSignal::estimatePosition(drop, force, angle, distance);
  if (!personPlaced) {
    personAngle = angle;
    personDistance = distance;
    personPlaced = true;
  } else {
    personAngle += 0.15f * (angle - personAngle);
    personDistance += 0.15f * (distance - personDistance);
  }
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
// INTENSIDADE da alteracao; a pessoa e desenhada na zona estimada (nao e uma
// posicao exata: uma so ligacao nao da angulo nem distancia).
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
  // Router (topo) e Cardputer (centro).
  display.fillRect(cx - 3, cy - radius - 2, 7, 4, Ui::UI_ACCENT);
  display.drawLine(cx, cy - radius - 2, cx, cy - radius - 5, Ui::UI_ACCENT);
  display.fillRect(cx - 2, cy - 1, 5, 3, Ui::UI_TEXT);
  const uint16_t personColor = motion ? Ui::UI_NEGATIVE : Ui::UI_ACCENT;
  if (presenceActive() && personPlaced) {
    // Angulo 0 = para cima (router); positivo = para a direita.
    const float radians = personAngle * 3.14159f / 180.0f;
    const float reach = personDistance * static_cast<float>(radius - 6);
    drawPerson(cx + static_cast<int>(std::sin(radians) * reach),
               cy - static_cast<int>(std::cos(radians) * reach), personColor);
  } else if (motion) {
    drawPerson(cx + 9, cy + 2, personColor);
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
    display.print("PESSOA EM MOVIMENTO");
  } else if (presence) {
    display.setTextColor(Ui::UI_ACCENT, Ui::UI_BACKGROUND);
    display.printf(compact ? "Presenca (ha %us)" : "Presenca provavel (ha %us)",
                   static_cast<unsigned>(sinceMotion / 1000));
  } else {
    display.setTextColor(Ui::UI_POSITIVE, Ui::UI_BACKGROUND);
    display.print("Sem movimento");
  }
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}

void draw() {
  Ui::frame("WI-FI CSI | EXPERIMENTAL", "V vista C calibrar R tentar BACK");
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
    display.print(connected ? "Verifique o CSI." : "Wi-Fi: Definicoes > W");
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
      display.printf("Eventos: %u", motionEvents);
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
#ifdef ARDUINO
  if (csiEnabled || callbackRegistered || powerSaveChanged) release();
#endif
}

void handleKey(char key) {
#ifdef ARDUINO
  if (key == 'r') {
    open();
    return;
  }
#endif
  if (key == 'v') {
    view = view == View::Radar ? View::Waterfall
         : view == View::Waterfall ? View::Graph : View::Radar;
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

void update() {
#ifdef ARDUINO
  if (!running) return;
  if (WiFi.status() != WL_CONNECTED) {
    connected = apInfoAvailable = false;
    std::snprintf(errorText, sizeof(errorText), "Wi-Fi desligado.");
    release();
    draw();
    return;
  }
  const uint32_t now = millis();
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
    CPOS_LOGI("csi", "callbacks %u: aceites %u (40MHz %u), curtos %u, outro MAC %u "
              "(%02x:%02x:%02x:%02x:%02x:%02x); pings ok %u falhas %u; %u/s",
              static_cast<unsigned>(snapshot.total), static_cast<unsigned>(snapshot.accepted),
              static_cast<unsigned>(snapshot.wide), static_cast<unsigned>(snapshot.tooShort),
              static_cast<unsigned>(snapshot.otherMac), snapshot.lastOtherMac[0],
              snapshot.lastOtherMac[1], snapshot.lastOtherMac[2], snapshot.lastOtherMac[3],
              snapshot.lastOtherMac[4], snapshot.lastOtherMac[5], replies, timeouts,
              samplesPerSecond);
  }
  if (static_cast<uint32_t>(now - lastDraw) >= drawInterval()) {
    lastDraw = now;
    draw();
  }
#endif
}
}
}
