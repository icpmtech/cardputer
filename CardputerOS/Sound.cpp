#include "Sound.h"
#include "MeshSounds.h"
#include "WavHeader.h"
#include "Language.h"
#ifdef ARDUINO
#include <SD.h>
#include "DebugLog.h"
#include "SdBus.h"
#endif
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
constexpr uint8_t VOLUME = 72;  // nivel por omissao
constexpr uint8_t VOLUME_MIN = 8;
constexpr uint8_t VOLUME_MAX = 255;
constexpr int VOLUME_PASSO = 24;
uint8_t volumeAtual = VOLUME;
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
    volumeAtual = preferences.getUChar("snd_vol", VOLUME);
    preferences.end();
  }
  if (volumeAtual < VOLUME_MIN) volumeAtual = VOLUME_MIN;
  // Tarefa do altifalante (M5Unified): pilha = 1536 + dma_buf_len*4. Com 256 estourava
  // ao escrever um log (canario, PANIC). 512 x 4 da pilha maior e a mesma memoria DMA.
  auto speakerCfg = M5Cardputer.Speaker.config();
  speakerCfg.dma_buf_len = 512;
  speakerCfg.dma_buf_count = 4;
  M5Cardputer.Speaker.config(speakerCfg);
  speakerReady = M5Cardputer.Speaker.begin();
  if (speakerReady) M5Cardputer.Speaker.setVolume(volumeAtual);
#else
  speakerReady = true;
#endif
}

void suspend(bool value) { suspended = value; }

uint8_t volumeLevel() { return volumeAtual; }

void changeVolume(int delta) {
  int novo = static_cast<int>(volumeAtual) + delta;
  if (novo < VOLUME_MIN) novo = VOLUME_MIN;
  if (novo > VOLUME_MAX) novo = VOLUME_MAX;
  volumeAtual = static_cast<uint8_t>(novo);
#ifdef ARDUINO
  if (speakerReady) M5Cardputer.Speaker.setVolume(volumeAtual);
  Preferences preferences;
  if (preferences.begin("cpos", false)) {
    preferences.putUChar("snd_vol", volumeAtual);
    preferences.end();
  }
#endif
  play(delta > 0 ? 1320 : 660, 60);  // confirmacao audivel do novo nivel
}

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

// ---- Sons do Meshtastic (declarados em MeshSounds.h) ----
namespace CardputerOS {
namespace MeshSounds {

namespace {

constexpr size_t BLOCO_AMOSTRAS = 512;  // 64 ms a 8 kHz
constexpr size_t BLOCOS = 3;            // com isPlaying() < 2, tres blocos chegam (ver playRaw)

bool preferenceLoaded = false;
bool preferenceOn = true;

#ifdef ARDUINO
int16_t anel[BLOCOS][BLOCO_AMOSTRAS];  // playRaw nao copia: os blocos ficam intactos ate tocarem
size_t anelAtual = 0;
bool tocando = false;
uint32_t restante = 0;       // bytes de amostras por ler
uint32_t taxa = 8000;
File ficheiro;

// Pasta do idioma atual: /sons/pt, /sons/en, /sons/es, /sons/fr.
const char* pastaIdioma() {
  switch (Language::current()) {
    case Language::Id::EN: return "en";
    case Language::Id::ES: return "es";
    case Language::Id::FR: return "fr";
    default: return "pt";
  }
}

const char* nomeEvento(Evento evento) {
  return evento == Evento::Recebida ? "recebida" : "enviada";
}

void carregarPreferencia() {
  if (preferenceLoaded) return;
  preferenceLoaded = true;
  Preferences preferences;
  if (preferences.begin("cpos", false)) {
    preferenceOn = preferences.getBool("snd_mesh", true);
    preferences.end();
  }
}

// Tom de reserva quando nao ha ficheiro: o mesmo da interface.
void tomDeReserva(Evento evento) {
  if (evento == Evento::Recebida) Sound::message();
  else Sound::select();
}
#endif

}  // namespace

bool enabled() {
#ifdef ARDUINO
  carregarPreferencia();
  return preferenceOn;
#else
  return true;
#endif
}

void setEnabled(bool on) {
#ifdef ARDUINO
  preferenceLoaded = true;
  preferenceOn = on;
  Preferences preferences;
  if (preferences.begin("cpos", false)) {
    preferences.putBool("snd_mesh", on);
    preferences.end();
  }
  if (!on) stop();
#else
  (void)on;
#endif
}

void pathFor(Evento evento, char* out, size_t capacity) {
#ifdef ARDUINO
  std::snprintf(out, capacity, "/sons/%s/%s.wav", pastaIdioma(), nomeEvento(evento));
#else
  (void)evento;
  if (capacity) out[0] = '\0';
#endif
}

void stop() {
#ifdef ARDUINO
  if (ficheiro) ficheiro.close();
  tocando = false;
  restante = 0;
#endif
}

void play(Evento evento) {
#ifdef ARDUINO
  if (!enabled()) return;
  stop();
  char caminho[40];
  pathFor(evento, caminho, sizeof(caminho));
  if (!SdBus::mount(false) || !SD.exists(caminho)) {
    CPOS_LOGI("mesh", "som: sem %s; tom de reserva", caminho);
    tomDeReserva(evento);
    return;
  }
  File aberto = SD.open(caminho, FILE_READ);
  if (!aberto) {
    tomDeReserva(evento);
    return;
  }
  uint8_t cabecalho[256];
  const size_t lidos = aberto.read(cabecalho, sizeof(cabecalho));
  WavHeader::Info info = {};
  if (!WavHeader::parse(cabecalho, lidos, info)) {
    CPOS_LOGW("mesh", "som: %s nao e WAV PCM 16 bits mono", caminho);
    aberto.close();
    tomDeReserva(evento);
    return;
  }
  aberto.seek(info.dataOffset);
  const uint32_t tamanhoFicheiro = static_cast<uint32_t>(aberto.size());
  if (tamanhoFicheiro <= info.dataOffset) {
    aberto.close();
    tomDeReserva(evento);
    return;
  }
  const uint32_t disponiveis = tamanhoFicheiro - info.dataOffset;
  restante = info.dataSize < disponiveis ? info.dataSize : disponiveis;
  taxa = info.sampleRate;
  ficheiro = aberto;
  anelAtual = 0;
  tocando = true;
  CPOS_LOGI("mesh", "som: a tocar %s (%u Hz, %u B)", caminho, static_cast<unsigned>(taxa),
            static_cast<unsigned>(restante));
  update();
#else
  (void)evento;
#endif
}

void update() {
#ifdef ARDUINO
  if (!tocando) return;
  // Enche os blocos enquanto a fila do altifalante tem lugar (menos de 2 pedidos).
  while (restante > 0 && M5Cardputer.Speaker.isPlaying(0) < 2) {
    const size_t pedir = restante < sizeof(anel[0]) ? restante : sizeof(anel[0]);
    const int lidos = ficheiro.read(reinterpret_cast<uint8_t*>(anel[anelAtual]), pedir);
    if (lidos <= 0) {
      restante = 0;
      break;
    }
    restante -= static_cast<uint32_t>(lidos);
    if (!M5Cardputer.Speaker.playRaw(anel[anelAtual], static_cast<size_t>(lidos / 2), taxa, false, 1, 0)) {
      stop();
      return;
    }
    anelAtual = (anelAtual + 1) % BLOCOS;
  }
  // Acabou quando as amostras lidas ja tocaram.
  if (restante == 0 && M5Cardputer.Speaker.isPlaying(0) == 0) stop();
#endif
}

}  // namespace MeshSounds
}  // namespace CardputerOS
