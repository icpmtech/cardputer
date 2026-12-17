#include "MemoryManager.h"

#include "DebugLog.h"
#include "MeshtasticApp.h"
#include <cstdio>
#ifdef ARDUINO
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <Arduino.h>
#endif

namespace CardputerOS {
namespace MemoryManager {
namespace {

// Depois de sair de uma app de Wi-Fi, espera-se um pouco: voltar logo a
// abrir a Sabemos nao paga outra ligacao.
constexpr uint32_t IDLE_RELEASE_MS = 3000;
uint32_t lastWifiUse = 0;

#ifdef ARDUINO
bool wifiOn() { return WiFi.getMode() != WIFI_OFF; }
#else
bool hostWifi = false;
bool wifiOn() { return hostWifi; }
#endif

}  // namespace

bool needsWifi(Screen screen) {
  return screen == Screen::Sabemos || screen == Screen::Market ||
         screen == Screen::Tempo || screen == Screen::WifiCsi ||
         screen == Screen::Apps || screen == Screen::Search ||
         screen == Screen::BleScanner;
}

bool shouldRelease(bool wifiOn, bool inUse, bool ownedByMesh, uint32_t idleMs) {
  if (!wifiOn || inUse || ownedByMesh) return false;
  return idleMs >= IDLE_RELEASE_MS;
}

Stats stats() {
  Stats result{};
#ifdef ARDUINO
  result.freeHeap = ESP.getFreeHeap();
  result.largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  result.wifiOn = wifiOn();
#else
  result.freeHeap = 200000;
  result.largestBlock = 160000;
  result.wifiOn = hostWifi;
#endif
  return result;
}

uint32_t releaseWifi() {
  if (!wifiOn()) return 0;
#ifdef ARDUINO
  const uint32_t before = ESP.getFreeHeap();
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  const uint32_t after = ESP.getFreeHeap();
  const uint32_t gained = after > before ? after - before : 0;
  CPOS_LOGI("mem", "Wi-Fi desligado: +%u KB livres (agora %u KB)",
            static_cast<unsigned>(gained / 1024), static_cast<unsigned>(after / 1024));
  return gained;
#else
  hostWifi = false;
  return 0;
#endif
}

void update(Screen screen, uint32_t nowMs, bool appBusy) {
  if (needsWifi(screen) || appBusy || MeshtasticApp::wifiOwnedByMesh()) {
    lastWifiUse = nowMs;
    return;
  }
  if (shouldRelease(wifiOn(), false, false, nowMs - lastWifiUse)) releaseWifi();
}

uint32_t releaseAll() { return releaseWifi(); }

}  // namespace MemoryManager
}  // namespace CardputerOS
