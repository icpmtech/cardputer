#include "Sound.h"
#include <M5Cardputer.h>
#include <cstddef>
#ifdef ARDUINO
#include <Preferences.h>
#endif

namespace CardputerOS {
namespace Sound {
namespace {
bool navigationOn = true;
bool quotesOn = true;
bool speakerReady = false;
bool suspended = false;
constexpr uint8_t VOLUME = 72;
constexpr int CHANNEL = 0;

#ifndef ARDUINO
uint32_t tonesPlayed[64] = {};
size_t toneCount = 0;
#endif

// Toca uma nota; queue=true junta-a a seguir a anterior (melodias curtas).
void play(uint32_t frequency, uint32_t durationMs, bool queue = false) {
  if (suspended) return;
#ifdef ARDUINO
  if (!speakerReady) return;
  M5Cardputer.Speaker.tone(static_cast<float>(frequency), durationMs, CHANNEL, !queue);
#else
  (void)durationMs;
  (void)queue;
  if (toneCount < sizeof(tonesPlayed) / sizeof(tonesPlayed[0])) {
    tonesPlayed[toneCount++] = frequency;
  }
#endif
}

void savePreference(const char* key, bool value) {
#ifdef ARDUINO
  Preferences preferences;
  if (preferences.begin("cpos", false)) {
    preferences.putBool(key, value);
    preferences.end();
  }
#else
  (void)key;
  (void)value;
#endif
}
}

void begin() {
#ifdef ARDUINO
  Preferences preferences;
  // Modo de escrita: na primeira utilizacao cria o espaco "cpos" na NVS
  // (em modo so de leitura, o ESP-IDF regista "nvs_open failed: NOT_FOUND").
  if (preferences.begin("cpos", false)) {
    navigationOn = preferences.getBool("snd_nav", true);
    quotesOn = preferences.getBool("snd_quote", true);
    preferences.end();
  }
  // Tarefa do altifalante (M5Unified): pilha = 1536 + dma_buf_len*4. Com 256 estourava
  // ao escrever um log (canario, PANIC). 512 x 4 da pilha maior e a mesma memoria DMA.
  auto speakerCfg = M5Cardputer.Speaker.config();
  speakerCfg.dma_buf_len = 512;
  speakerCfg.dma_buf_count = 4;
  M5Cardputer.Speaker.config(speakerCfg);
  speakerReady = M5Cardputer.Speaker.begin();
  if (speakerReady) M5Cardputer.Speaker.setVolume(VOLUME);
#else
  speakerReady = true;
#endif
}

void suspend(bool value) { suspended = value; }

bool navigationEnabled() { return navigationOn; }
bool quotesEnabled() { return quotesOn; }

void setNavigationEnabled(bool enabled) {
  navigationOn = enabled;
  savePreference("snd_nav", enabled);
  if (enabled) select();
}

void setQuotesEnabled(bool enabled) {
  quotesOn = enabled;
  savePreference("snd_quote", enabled);
  if (enabled) quoteUp();
}

void navigate() { if (navigationOn) play(2400, 8); }
void select() { if (navigationOn) play(1760, 25); }
void back() { if (navigationOn) play(1100, 25); }

void quoteUp() {
  if (!quotesOn) return;
  play(880, 50);
  play(1320, 70, true);
}

void quoteDown() {
  if (!quotesOn) return;
  play(1320, 50);
  play(880, 70, true);
}

void quoteSame() { if (quotesOn) play(1000, 20); }

void alert() {
  if (!quotesOn) return;
  play(1568, 120);
  play(2093, 120, true);
  play(1568, 120, true);
}

void message() {
  if (!navigationOn) return;
  play(1319, 60);
  play(1760, 90, true);
}

#ifndef ARDUINO
const uint32_t* testTones(size_t& count) {
  count = toneCount;
  return tonesPlayed;
}
void clearTestTones() { toneCount = 0; }
#endif

}
}
