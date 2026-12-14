#pragma once

#include <cstdint>
#include <cstring>

using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
constexpr esp_err_t ESP_FAIL = 1;
enum wifi_ps_type_t { WIFI_PS_NONE, WIFI_PS_MIN_MODEM };
struct wifi_ap_record_t {
  uint8_t bssid[6] = {};
  uint8_t ssid[33] = {};
  uint8_t primary = 0;
  int8_t rssi = 0;
};
struct wifi_csi_config_t { bool lltf_en = false; };
struct wifi_csi_info_t {
  int8_t* buf = nullptr;
  uint16_t len = 0;
  struct { int cwb = 0; int rssi = -50; } rx_ctrl;
  uint8_t mac[6] = {};
};
using wifi_csi_cb_t = void (*)(void*, wifi_csi_info_t*);
inline wifi_ap_record_t fakeAp;
inline wifi_csi_cb_t fakeCallback = nullptr;
inline wifi_ps_type_t fakePowerSave = WIFI_PS_MIN_MODEM;
inline bool fakeCsiEnabled = false;
inline esp_err_t fakeApResult = ESP_OK;
inline esp_err_t fakeConfigResult = ESP_OK;
inline esp_err_t fakeDisableResult = ESP_OK;
inline const char* esp_err_to_name(esp_err_t) { return "ESP_FAIL"; }
inline esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t* ap) {
  if (fakeApResult == ESP_OK) *ap = fakeAp;
  return fakeApResult;
}
inline esp_err_t esp_wifi_get_ps(wifi_ps_type_t* ps) {
  *ps = fakePowerSave;
  return ESP_OK;
}
inline esp_err_t esp_wifi_set_ps(wifi_ps_type_t ps) {
  fakePowerSave = ps;
  return ESP_OK;
}
inline esp_err_t esp_wifi_set_csi_config(const wifi_csi_config_t*) {
  return fakeConfigResult;
}
inline esp_err_t esp_wifi_set_csi_rx_cb(wifi_csi_cb_t callback, void*) {
  fakeCallback = callback;
  return ESP_OK;
}
inline esp_err_t esp_wifi_set_csi(bool enabled) {
  if (!enabled && fakeDisableResult != ESP_OK) return fakeDisableResult;
  fakeCsiEnabled = enabled;
  return ESP_OK;
}
