#pragma once

// Wi-Fi simulado para o emulador interativo: nao ha radio real nem rede, mas
// a app precisa de poder "ligar-se" para exercitar o resto da logica. Ligar
// com quaisquer credenciais tem sempre sucesso de imediato: o objetivo e
// validar o comportamento do firmware, nao testar uma rede real.
#include <Arduino.h>
#include <cstdint>

using wl_status_t = int;
constexpr wl_status_t WL_IDLE_STATUS = 0;
constexpr wl_status_t WL_NO_SSID_AVAIL = 1;
constexpr wl_status_t WL_SCAN_COMPLETED = 2;
constexpr wl_status_t WL_CONNECTED = 3;
constexpr wl_status_t WL_CONNECT_FAILED = 4;
constexpr wl_status_t WL_CONNECTION_LOST = 5;
constexpr wl_status_t WL_DISCONNECTED = 6;

enum wifi_mode_t { WIFI_OFF = 0, WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 };

inline wl_status_t wifiStatus = WL_DISCONNECTED;

struct FakeWiFi {
  String connectedSsid;
  bool persistent(bool) { return true; }
  bool mode(wifi_mode_t) { return true; }
  wifi_mode_t getMode() { return WIFI_OFF; }
  wl_status_t begin(const char* ssid, const char* = nullptr) {
    connectedSsid = String(ssid);
    wifiStatus = WL_CONNECTED;
    return wifiStatus;
  }
  wl_status_t status() const { return wifiStatus; }
  String SSID() const { return wifiStatus == WL_CONNECTED ? connectedSsid : String(); }
  // Endereco fixo do emulador (sem rede real): so para mostrar no ecra.
  struct Address {
    String toString() const { return String("192.168.4.2"); }
  };
  Address localIP() const { return {}; }
  void disconnect(bool = false, bool = false) { wifiStatus = WL_DISCONNECTED; }
};
inline FakeWiFi WiFi;

// A hora do sistema ja vem do relogio real do host (sempre muito depois de
// 2023), por isso nao precisamos de simular NTP: so um "nao faz nada".
inline void configTime(long, int, const char*, const char*) {}
