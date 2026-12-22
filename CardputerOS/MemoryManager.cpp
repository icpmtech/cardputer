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
constexpr uint32_t SABEMOS_HOLD_MS = 120000;
bool sabemosHold = false;  // verdadeiro depois de a Sabemos ter estado aberta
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
         screen == Screen::BleScanner || screen == Screen::Voice;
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

// Reserva de bloco contiguo (resolve a fragmentacao do heap). No arranque, ainda
// antes do Meshtastic, reserva-se um bloco; antes do Wi-Fi liga-se, esse bloco
// e libertado e fica livre como bloco contiguo para o Wi-Fi/TLS. Quando o Wi-Fi
// desliga, volta a reservar-se. Sem esta reserva, o Meshtastic e as apps partem o
// heap e o maior bloco cai abaixo dos ~28 KB que o Wi-Fi precisa.
namespace {
// 32 KB: no aparelho o maior bloco livre no arranque e 36852 B; 36 KB falhava por 12 bytes.
constexpr size_t RESERVE_BYTES = 32u * 1024u;
void* reserved = nullptr;
}  // namespace

void reserveForWifi() {
#ifdef ARDUINO
  if (reserved) return;
  reserved = heap_caps_malloc(RESERVE_BYTES, MALLOC_CAP_8BIT);
  CPOS_LOGI("mem", "reserva para Wi-Fi: %s (%u KB)", reserved ? "ok" : "falhou",
            static_cast<unsigned>(RESERVE_BYTES / 1024));
#endif
}

void logMemory(const char* where) {
#ifdef ARDUINO
  CPOS_LOGI("mem", "%s: heap %u KB, maior %u KB, minimo %u KB",
            where ? where : "",
            static_cast<unsigned>(ESP.getFreeHeap() / 1024),
            static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024),
            static_cast<unsigned>(ESP.getMinFreeHeap() / 1024));
#else
  (void)where;
#endif
}

uint32_t releaseReserveForWifi() {
#ifdef ARDUINO
  if (!reserved) return 0;
  heap_caps_free(reserved);
  reserved = nullptr;
  return RESERVE_BYTES;
#else
  return 0;
#endif
}

uint32_t releaseWifi() {
  sabemosHold = false;
  if (!wifiOn()) return 0;
#ifdef ARDUINO
  const uint32_t before = ESP.getFreeHeap();
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  const uint32_t after = ESP.getFreeHeap();
  const uint32_t gained = after > before ? after - before : 0;
  CPOS_LOGI("mem", "Wi-Fi desligado: +%u KB livres (agora %u KB)",
            static_cast<unsigned>(gained / 1024), static_cast<unsigned>(after / 1024));
  reserveForWifi();
  return gained;
#else
  hostWifi = false;
  return 0;
#endif
}

void update(Screen screen, uint32_t nowMs, bool appBusy) {
  if (screen == Screen::Sabemos) sabemosHold = true;
  else if (needsWifi(screen)) sabemosHold = false;
  if (needsWifi(screen) || appBusy || MeshtasticApp::wifiOwnedByMesh()) {
    lastWifiUse = nowMs;
    return;
  }
  // Ao sair da Sabemos o Wi-Fi fica ligado mais tempo (SABEMOS_HOLD_MS), para que
  // a proxima abertura nao falhe o DNS logo apos reassociar.
  const uint32_t limit = sabemosHold ? SABEMOS_HOLD_MS : IDLE_RELEASE_MS;
  if (wifiOn() && nowMs - lastWifiUse >= limit) releaseWifi();
}

uint32_t releaseAll() { return releaseWifi(); }

}  // namespace MemoryManager
}  // namespace CardputerOS
