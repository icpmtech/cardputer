#include "WifiCsi.h"
#include "CsiSignal.h"
#include "Ui.h"
#include <M5Cardputer.h>
#include <cstdio>
#include <cstring>

#ifdef ARDUINO
#include <WiFi.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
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

#ifdef ARDUINO
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
uint8_t apAddress[6] = {};
int8_t pending[128] = {};
bool hasPending = false;
bool callbackRegistered = false;
bool csiEnabled = false;
wifi_ps_type_t previousPowerSave = WIFI_PS_NONE;
bool powerSaveChanged = false;

void resetCalibration(uint32_t now) {
  detector.reset();
  portENTER_CRITICAL(&mux);
  hasPending = false;
  portEXIT_CRITICAL(&mux);
  receivedSample = false;
  started = now;
}

void onCsi(void*, wifi_csi_info_t* info) {
  if (!info || !info->buf || info->len < sizeof(pending) ||
      info->rx_ctrl.cwb != 0) {
    return;
  }
  portENTER_CRITICAL(&mux);
  if (!hasPending && std::memcmp(info->mac, apAddress, sizeof(apAddress)) == 0) {
    std::memcpy(pending, info->buf, sizeof(pending));
    hasPending = true;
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

void draw() {
  Ui::frame("WI-FI CSI | EXPERIMENTAL", "C calibrar R tentar BACK voltar");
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
  display.drawCircle(35, 75, 23, Ui::UI_ACCENT);
  display.drawCircle(35, 75, 15, Ui::UI_ACCENT);
  display.drawCircle(35, 75, 7, Ui::UI_ACCENT);
  display.drawLine(12, 75, 58, 75, Ui::UI_ACCENT);
  display.drawLine(35, 52, 35, 98, Ui::UI_ACCENT);
  const bool fresh = receivedSample &&
    static_cast<uint32_t>(millis() - lastSample) <= STALE_MS;
  if (!apInfoAvailable) {
    display.setCursor(70, 47);
    display.print("Aguardar rede");
  } else if (!detector.calibrated()) {
    display.setCursor(70, 47);
    display.print("Calibrar: quieto");
    display.setCursor(70, 59);
    display.printf("Amostras: %u", detector.samples());
    display.setCursor(70, 71);
    display.print(fresh ? "Minimo: 10 s" : "Sem amostras CSI");
    if (!fresh) {
      display.setCursor(70, 82);
      display.print("Gere trafego Wi-Fi");
    }
  } else {
    display.setCursor(70, 47);
    if (!fresh) {
      display.print("Sem amostras");
      display.setCursor(70, 59);
      display.print("Gere trafego Wi-Fi");
    } else {
      display.print(detector.score() > detector.threshold()
                      ? "Sinal alterado" : "Sinal estavel");
      display.setCursor(70, 59);
      display.printf("Variacao: %.3f", detector.score());
      display.setCursor(70, 71);
      display.printf("Limite: %.3f", detector.threshold());
      const float scaled = detector.threshold() > 0
        ? detector.score() / (2 * detector.threshold()) : 0;
      const int width = scaled >= 1 ? 120 : static_cast<int>(scaled * 120);
      display.fillRect(70, 82, 120, 4, Ui::UI_SURFACE);
      display.fillRect(70, 82, width, 4, Ui::UI_ACCENT);
    }
  }
  display.setCursor(70, 94);
  display.print("Nao identifica");
  display.setCursor(70, 105);
  display.print("objetos/posicao");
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
  started = lastDraw = millis();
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
  if (static_cast<uint32_t>(now - lastDraw) >= DRAW_MS) {
    refreshAccessPoint(false, now);
  }
  int8_t sample[128];
  bool available;
  portENTER_CRITICAL(&mux);
  available = hasPending;
  if (available) {
    std::memcpy(sample, pending, sizeof(sample));
    hasPending = false;
  }
  portEXIT_CRITICAL(&mux);
  if (apInfoAvailable && available && detector.sample(sample, sizeof(sample))) {
    lastSample = now;
    receivedSample = true;
  }
  if (apInfoAvailable && !detector.calibrated() && receivedSample &&
      static_cast<uint32_t>(now - lastSample) <= STALE_MS &&
      static_cast<uint32_t>(now - started) >= CALIBRATION_MS) {
    detector.calibrate();
  }
  if (static_cast<uint32_t>(now - lastDraw) >= DRAW_MS) {
    lastDraw = now;
    draw();
  }
#endif
}
}
}
