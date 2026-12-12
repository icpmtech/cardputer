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
char errorText[80] = {};
uint32_t started = 0;
uint32_t lastSample = 0;
uint32_t lastDraw = 0;

#ifdef ARDUINO
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
uint8_t apAddress[6] = {};
int8_t pending[128] = {};
bool hasPending = false;
bool receivedSample = false;
wifi_ps_type_t previousPowerSave = WIFI_PS_NONE;
bool powerSaveChanged = false;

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

void release() {
  if (running) {
    esp_err_t result = esp_wifi_set_csi(false);
    if (result != ESP_OK) reportError("Desativar CSI", result);
    running = false;
  }
  esp_err_t result = esp_wifi_set_csi_rx_cb(nullptr, nullptr);
  if (result != ESP_OK) reportError("Remover callback", result);
  if (powerSaveChanged) {
    result = esp_wifi_set_ps(previousPowerSave);
    if (result != ESP_OK) reportError("Restaurar Wi-Fi", result);
    powerSaveChanged = false;
  }
}
#endif

void draw() {
  Ui::frame("WI-FI CSI | EXPERIMENTAL", "C calibrar  BACKSPACE voltar");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 25);
  if (errorText[0]) {
    display.print(errorText);
    return;
  }
  if (!running) {
    display.print("CSI indisponivel.");
    return;
  }
  display.drawCircle(48, 69, 37, Ui::UI_ACCENT);
  display.drawCircle(48, 69, 24, Ui::UI_ACCENT);
  display.drawCircle(48, 69, 11, Ui::UI_ACCENT);
  display.drawLine(11, 69, 85, 69, Ui::UI_ACCENT);
  display.drawLine(48, 32, 48, 106, Ui::UI_ACCENT);
  display.setCursor(94, 25);
  display.print("RADAR CSI");
  if (!detector.calibrated()) {
    display.setCursor(94, 41);
    display.print("Calibrar: quieto");
    display.setCursor(94, 55);
    display.printf("Amostras: %u", detector.samples());
    display.setCursor(94, 69);
    display.print("Minimo: 10 s");
  } else {
    display.setCursor(94, 41);
#ifdef ARDUINO
    if (!receivedSample || static_cast<uint32_t>(millis() - lastSample) > STALE_MS) {
      display.print("Sem amostras");
    } else
#endif
    {
      display.print(detector.score() > detector.threshold()
                      ? "Sinal alterado" : "Sinal estavel");
      display.setCursor(94, 55);
      display.printf("Variacao: %.3f", detector.score());
      display.setCursor(94, 69);
      display.printf("Limite: %.3f", detector.threshold());
      const float scaled = detector.threshold() > 0
        ? detector.score() / (2 * detector.threshold()) : 0;
      const int width = scaled >= 1 ? 120 : static_cast<int>(scaled * 120);
      display.fillRect(94, 79, 120, 4, Ui::UI_SURFACE);
      display.fillRect(94, 79, width, 4, Ui::UI_ACCENT);
    }
  }
  display.setCursor(94, 86);
  display.print("SEM posicao");
  display.setCursor(94, 98);
  display.print("ou identificacao");
}
}

void open() {
  detector.reset();
  errorText[0] = '\0';
  running = false;
  started = lastSample = lastDraw = 0;
#ifdef ARDUINO
  portENTER_CRITICAL(&mux);
  hasPending = false;
  portEXIT_CRITICAL(&mux);
  receivedSample = false;
  if (WiFi.status() != WL_CONNECTED) {
    std::snprintf(errorText, sizeof(errorText), "Ligue Wi-Fi em Sabemos primeiro.");
    draw();
    return;
  }
  wifi_ap_record_t ap = {};
  esp_err_t result = esp_wifi_sta_get_ap_info(&ap);
  if (result != ESP_OK) {
    reportError("Consultar AP", result);
    draw();
    return;
  }
  portENTER_CRITICAL(&mux);
  std::memcpy(apAddress, ap.bssid, sizeof(apAddress));
  portEXIT_CRITICAL(&mux);
  result = esp_wifi_get_ps(&previousPowerSave);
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
  if (result == ESP_OK) result = esp_wifi_set_csi_rx_cb(onCsi, nullptr);
  if (result == ESP_OK) result = esp_wifi_set_csi(true);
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
  if (running || powerSaveChanged) release();
#endif
}

void handleKey(char key) {
  if (key != 'c' || !running) return;
  detector.reset();
#ifdef ARDUINO
  portENTER_CRITICAL(&mux);
  hasPending = false;
  portEXIT_CRITICAL(&mux);
  receivedSample = false;
  started = millis();
#endif
  draw();
}

void update() {
#ifdef ARDUINO
  if (!running) return;
  if (WiFi.status() != WL_CONNECTED) {
    std::snprintf(errorText, sizeof(errorText), "Wi-Fi desligado.");
    release();
    draw();
    return;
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
  const uint32_t now = millis();
  if (available && detector.sample(sample, sizeof(sample))) {
    lastSample = now;
    receivedSample = true;
  }
  if (!detector.calibrated() &&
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
