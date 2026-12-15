#include "SubGhz.h"

#include "AmEnvelope.h"
#include "Cc1101.h"
#include "OokCapture.h"
#include "RadioChannels.h"
#include "SdBus.h"
#include "Ui.h"
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshtasticApp.h"
#endif

#include <M5Cardputer.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef CPOS_CC1101_HARDWARE
#include <esp32-hal-timer.h>
#include "soc/gpio_reg.h"
#include "soc/soc.h"
#endif

namespace CardputerOS {
namespace SubGhz {

double binFrequency(const Preset& preset, size_t bin) {
  if (bin >= BINS) bin = BINS - 1;
  return preset.startMhz + (preset.endMhz - preset.startMhz) * bin / (BINS - 1);
}

uint16_t heatColor(double dbm) {
  double t = (dbm + 110.0) / 80.0;  // -110 dBm = 0, -30 dBm = 1
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  // Azul escuro -> ciano -> verde -> amarelo -> vermelho.
  double r = 0, g = 0, b = 0;
  if (t < 0.25) { b = 0.3 + t / 0.25 * 0.7; g = t / 0.25 * 0.6; }
  else if (t < 0.5) { b = 1.0 - (t - 0.25) / 0.25; g = 0.6 + (t - 0.25) / 0.25 * 0.4; }
  else if (t < 0.75) { r = (t - 0.5) / 0.25; g = 1.0; }
  else { r = 1.0; g = 1.0 - (t - 0.75) / 0.25; }
  return static_cast<uint16_t>(static_cast<int>(r * 31) << 11 | static_cast<int>(g * 63) << 5 |
                               static_cast<int>(b * 31));
}

uint16_t antennaFor(double mhz) {
  bool sw0 = false, sw1 = false;
  Cc1101::antennaSwitch(mhz, sw0, sw1);
  return sw0 && sw1 ? 868 : sw0 ? 433 : 315;
}

uint32_t foxInterval(float marginDb) {
  if (marginDb <= 3.0f) return 0;
  if (marginDb >= 40.0f) return 60;
  // 3 dB -> 1000 ms ... 40 dB -> 60 ms
  return static_cast<uint32_t>(1000.0f - (marginDb - 3.0f) * (940.0f / 37.0f));
}

uint16_t foxTone(float marginDb) {
  if (marginDb <= 3.0f) return 0;
  const float clamped = marginDb > 40.0f ? 40.0f : marginDb;
  return static_cast<uint16_t>(600.0f + (clamped - 3.0f) * (1400.0f / 37.0f));
}

size_t nextPreset(size_t current, uint16_t antenna, int direction) {
  for (size_t step = 1; step <= PRESET_COUNT; ++step) {
    const size_t index = direction > 0 ? (current + step) % PRESET_COUNT
                                       : (current + PRESET_COUNT * 2 - step) % PRESET_COUNT;
    if (PRESETS[index].antenna == antenna) return index;
  }
  return current;
}

namespace {

using namespace Ui;

constexpr uint16_t BLACK = 0x0000;
constexpr uint16_t GRID = 0x2945;
constexpr uint16_t YELLOW = 0xFFE0;
constexpr uint16_t WHITE = 0xFFFF;

constexpr int INFO_Y = 20;
constexpr int CURSOR_Y = 29;
constexpr int PLOT_TOP = 39;
constexpr int PLOT_BOTTOM = 105;  // exclusivo
constexpr int PLOT_HEIGHT = PLOT_BOTTOM - PLOT_TOP;
constexpr int AXIS_Y = 107;
constexpr double DB_MIN = -110.0;
constexpr double DB_MAX = -30.0;
constexpr float RSSI_MIN = -138.0f;

enum class View : uint8_t { Spectrum, Waterfall, Tune, Channels, Capture };

View view = View::Spectrum;
bool rfMode = false;
int rfThreshold = -80;
size_t preset = 3;  // faixa 433 (antena de 433 MHz por defeito)
size_t cursorBin = BINS / 2;
size_t bandwidth = 3;
size_t antenna = 1;  // indice em ANTENNAS: comeca na de 433 MHz
bool radioOk = false;
char radioError[48] = {};

float level[BINS];
float peak[BINS];
size_t sweepBin = 0;
uint32_t sweeps = 0;
float sweepMedian = 0;
bool sweepMedianReady = false;
size_t strongestBin = 0;
bool strongestReady = false;

// Cascata: um byte por ponto (dBm + 128), PLOT_HEIGHT linhas, so enquanto a
// app esta aberta (~8 KB do heap).
uint8_t* waterfall = nullptr;
size_t waterfallRow = 0;  // proxima linha a escrever

// Sintonia.
double tuneMhz = 433.92;
// 12,5 e 25 kHz: os canais LPD433 (433,075 + n x 25 kHz).
const double STEPS_KHZ[] = {10, 12.5, 25, 100, 1000, 10000};
size_t stepIndex = 3;

// Escuta experimental dos dados digitais do GDO0; nao e audio analogico.
enum class Listen : uint8_t { Off, Fm, FmWide, Ook };
// Filtro do audio (passa-baixo): suave corta mais chiado, cru e o bit puro.
constexpr int FILTER_DIVISORS[] = {8, 4, 1};
const char* const FILTER_NAMES[] = {"suave", "normal", "cru"};
int filterMode = 1;
uint8_t listenVolume = 220;
Listen listen = Listen::Off;
bool selectingListen = false;
size_t listenSelection = 0;
bool amProbeShown = false;
struct AmProbe {
  unsigned count = 0;
  unsigned late = 0;
  unsigned missed = 0;
  uint32_t elapsedUs = 0;
  uint32_t maxLagUs = 0;
  float minRssi = 0;
  float maxRssi = 0;
  float rms = 0;
};
AmProbe amProbe;
constexpr unsigned AM_PROBE_SAMPLES = 128;
constexpr uint32_t AM_PROBE_PERIOD_US = 125;
// Squelch desligado por omissao: ouve-se logo o recetor (chiado sem sinal);
// s liga-o para calar o ruido entre emissoes.
bool squelchOn = false;
bool squelchOpen = false;
constexpr float SQUELCH_DB = 8.0f;

// Caca a raposa (tecla c): um bip cada vez mais rapido e agudo quanto mais
// forte o sinal acima do ruido. Serve para encontrar o emissor a pe.
bool foxOn = false;

// Canais (vista Canais): lista do microSD, so enquanto a app esta aberta.
RadioChannels::Channel* channels = nullptr;
size_t channelCount = 0;
size_t channelSel = 0;
bool channelsFromSd = false;
bool fromChannels = false;  // Sintonia aberta a partir da lista
bool deleteArmed = false;
size_t scanIndex = 0;
bool scanning = false;
// Juntar canal: passo 0 frequencia, 1 nome.
bool inputOn = false;
bool scanInput = false;
int inputStep = 0;
char inputText[24] = {};
uint32_t inputHz = 0;
char channelMessage[40] = {};
char audioMessage[40] = {};
OokCapture::Recording recording;
double captureMhz = 433.92;
unsigned captureSlot = 0;
bool capturing = false;
bool captureReceiverActive = false;
bool captureTriggered = false;
bool captureAwaitRelease = false;
uint32_t captureStarted = 0;
uint32_t captureReceiverStarted = 0;
uint32_t captureLastDraw = 0;
float captureThreshold = -85.0f;
float captureRssi = -100.0f;
char captureMessage[48] = {};
size_t captureWavePage = 0;
constexpr size_t WAVE_PULSES = 32;
bool testToneActive = false;
uint32_t testToneStarted = 0;
constexpr uint32_t TEST_TONE_MS = 350;
constexpr int TEST_CHANNEL = 1;
constexpr uint8_t UI_VOLUME = 72;
void draw();
void drawChannels();
void drawCapture();
void startScan();
uint32_t lastFoxBeep = 0;

#ifdef CPOS_CC1101_HARDWARE
// Amostras de 1 bit do GDO0 (G15) a 15625 Hz, por interrupcao de um timer;
// o ciclo principal suaviza-as e entrega blocos ao M5 Speaker (fila de 2).
namespace Audio {
constexpr uint32_t RATE = 15625;  // 64 us
constexpr size_t RING = 4096;     // potencia de 2
constexpr size_t CHUNK = 1024;    // ~66 ms
constexpr int CHANNEL = 0;
// ~7 KB so enquanto se ouve (pedidos ao ligar, devolvidos ao desligar).
volatile uint8_t* ring = nullptr;
volatile uint32_t head = 0;
uint32_t tail = 0;
hw_timer_t* timer = nullptr;
int8_t* out = nullptr;  // 3 blocos de CHUNK
size_t outIndex = 0;
int smooth = 0;

void IRAM_ATTR sample() {
  ring[head & (RING - 1)] = (REG_READ(GPIO_IN_REG) >> 15) & 1;
  head = head + 1;
}

bool start() {
  if (timer) return true;
  if (!M5Cardputer.Speaker.isEnabled() || !M5Cardputer.Speaker.begin()) return false;
  ring = static_cast<volatile uint8_t*>(std::calloc(RING, 1));
  out = static_cast<int8_t*>(std::calloc(3 * CHUNK, 1));
  if (!ring || !out) {
    std::free(const_cast<uint8_t*>(ring));
    std::free(out);
    ring = nullptr;
    out = nullptr;
    return false;
  }
  head = 0;
  tail = 0;
  smooth = 0;
  timer = timerBegin(3, 80, true);  // 80 MHz / 80 = 1 us por tique
  if (!timer) {
    std::free(const_cast<uint8_t*>(ring));
    std::free(out);
    ring = nullptr;
    out = nullptr;
    return false;
  }
  timerAttachInterrupt(timer, &sample, false);
  timerAlarmWrite(timer, 1000000 / RATE, true);
  timerAlarmEnable(timer);
  M5Cardputer.Speaker.setVolume(listenVolume);
  return true;
}

bool stop() {
  if (!timer) return true;
  timerAlarmDisable(timer);
  timerDetachInterrupt(timer);
  timerEnd(timer);
  timer = nullptr;
  // end() waits until the speaker task releases the queued PCM buffers.
  M5Cardputer.Speaker.end();
  std::free(const_cast<uint8_t*>(ring));
  std::free(out);
  ring = nullptr;
  out = nullptr;
  M5Cardputer.Speaker.setVolume(UI_VOLUME);
  return M5Cardputer.Speaker.begin();
}

bool pump(bool open) {
  if (!timer) return false;
  if (head - tail > RING - CHUNK) tail = head - CHUNK;  // atrasado: salta
  while (head - tail >= CHUNK && M5Cardputer.Speaker.isPlaying(CHANNEL) < 2) {
    int8_t* buffer = out + outIndex * CHUNK;
    outIndex = (outIndex + 1) % 3;
    for (size_t i = 0; i < CHUNK; ++i) {
      const int x = ring[(tail + i) & (RING - 1)] ? 127 : -127;
      smooth += (x - smooth) / FILTER_DIVISORS[filterMode];  // passa-baixo
      buffer[i] = open ? static_cast<int8_t>(smooth) : 0;
    }
    tail += CHUNK;
    if (!M5Cardputer.Speaker.playRaw(buffer, CHUNK, RATE, false, 1, CHANNEL)) return false;
  }
  return true;
}
}  // namespace Audio
#endif

void radioFailure() {
#ifdef CPOS_CC1101_HARDWARE
  if (!Audio::stop()) std::snprintf(audioMessage, sizeof(audioMessage), "Erro: coluna nao reiniciou.");
#endif
  listen = Listen::Off;
  radioOk = false;
  std::snprintf(radioError, sizeof(radioError), "CC1101: erro RadioLib %d.",
                Cc1101::lastError());
}

bool setListen(Listen next) {
  squelchOpen = false;
#ifdef CPOS_CC1101_HARDWARE
  const bool speakerStopped = next != Listen::Off || Audio::stop();
#endif
  if (!Cc1101::setDemod(next == Listen::Fm       ? Cc1101::Demod::Fm
                        : next == Listen::FmWide ? Cc1101::Demod::FmWide
                                                 : Cc1101::Demod::Ook)) {
    radioFailure();
    return false;
  }
#ifdef CPOS_CC1101_HARDWARE
  if (!speakerStopped) {
    listen = Listen::Off;
    std::snprintf(audioMessage, sizeof(audioMessage), "Erro: coluna nao reiniciou.");
    return false;
  }
  if (next != Listen::Off && !Audio::start()) {
    listen = Listen::Off;
    std::snprintf(audioMessage, sizeof(audioMessage), "Erro: audio nao iniciou.");
    if (!Cc1101::setDemod(Cc1101::Demod::Ook)) radioFailure();
    return false;
  }
#endif
  listen = next;
  audioMessage[0] = '\0';
  return true;
}

bool applyBandwidth() {
  if (Cc1101::setBandwidth(bandwidth)) return true;
  radioFailure();
  draw();
  return false;
}

bool retune(double mhz) {
  if (Cc1101::tune(mhz)) return true;
  radioFailure();
  draw();
  return false;
}

void testSpeaker() {
  if (testToneActive) {
    M5Cardputer.Speaker.stop(TEST_CHANNEL);
    testToneActive = false;
  }
  if (!M5Cardputer.Speaker.isEnabled() || !M5Cardputer.Speaker.begin()) {
    std::snprintf(audioMessage, sizeof(audioMessage), "Erro: coluna indisponivel.");
  } else {
    M5Cardputer.Speaker.setVolume(listenVolume);
    if (M5Cardputer.Speaker.tone(1000, TEST_TONE_MS, TEST_CHANNEL, true)) {
      testToneActive = true;
      testToneStarted = millis();
      std::snprintf(audioMessage, sizeof(audioMessage), "Teste 1000Hz Vol %u%%",
                    static_cast<unsigned>(listenVolume * 100 / 255));
    } else {
      if (listen == Listen::Off) M5Cardputer.Speaker.setVolume(UI_VOLUME);
      std::snprintf(audioMessage, sizeof(audioMessage), "Erro: teste de som falhou.");
    }
  }
  draw();
}

void runAmProbe() {
  amProbe = {};
  AmEnvelope::Detector detector;
  float energy = 0;
  const uint32_t start = micros() + 200;
  for (unsigned i = 0; i < AM_PROBE_SAMPLES; ++i) {
    const uint32_t target = start + i * AM_PROBE_PERIOD_US;
    while (static_cast<int32_t>(micros() - target) < 0) delayMicroseconds(1);
    const uint32_t lag = static_cast<uint32_t>(micros() - target);
    amProbe.maxLagUs = std::max(amProbe.maxLagUs, lag);
    if (lag > 25) ++amProbe.late;
    const float rssi = static_cast<float>(Cc1101::readRssi());
    const float sample = detector.process(rssi);
    energy += sample * sample;
    if (i == 0) amProbe.minRssi = amProbe.maxRssi = rssi;
    else {
      amProbe.minRssi = std::min(amProbe.minRssi, rssi);
      amProbe.maxRssi = std::max(amProbe.maxRssi, rssi);
    }
    ++amProbe.count;
    amProbe.elapsedUs = static_cast<uint32_t>(micros() - start);
    if (static_cast<int32_t>(micros() - target) > static_cast<int32_t>(AM_PROBE_PERIOD_US))
      ++amProbe.missed;
    if (amProbe.elapsedUs > 50000) break;
  }
  if (amProbe.count) amProbe.rms = std::sqrt(energy / amProbe.count);
}
float history[BINS];
size_t historyHead = 0;
float noiseFloor = -100.0f;
bool aboveThreshold = false;
uint32_t bursts = 0;
uint32_t lastTuneDraw = 0;
float tuneLevel = -120.0f;

// Zoom: janela de +-1 MHz em volta do cursor, em 120 pontos (16,7 kHz por
// ponto) para ver canais de 12,5 e 25 kHz. Com zoom, current() e a janela.
constexpr double ZOOM_HALF_MHZ = 1.0;
bool zoomOn = false;
Preset zoomPreset{"zoom", 0, 0, 0};
size_t savedBandwidth = 3;  // largura guardada ao entrar no zoom
constexpr size_t CURSOR_STEPS[] = {1, 5, 10, 20};
size_t cursorStep = 0;
const Preset& current() { return zoomOn ? zoomPreset : PRESETS[preset]; }

int dbToY(double dbm) {
  double t = (dbm - DB_MIN) / (DB_MAX - DB_MIN);
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  return PLOT_BOTTOM - static_cast<int>(t * PLOT_HEIGHT);
}

uint16_t barColor(double dbm) {
  if (dbm < -90) return 0x2B5F;
  if (dbm < -70) return 0x3E4B;
  if (dbm < -50) return YELLOW;
  return 0xF8A0;
}

void resetSweep() {
  for (size_t i = 0; i < BINS; ++i) {
    level[i] = static_cast<float>(DB_MIN);
    peak[i] = RSSI_MIN;
  }
  sweepBin = 0;
  sweepMedianReady = false;
  strongestReady = false;
  if (waterfall) std::memset(waterfall, 0, BINS * PLOT_HEIGHT);
  waterfallRow = 0;
}

void text(int x, int y, uint16_t color, uint16_t background, const char* value) {
  auto& display = M5Cardputer.Display;
  display.setTextColor(color, background);
  display.setCursor(x, y);
  display.print(value);
}

void drawColumn(size_t bin) {
  auto& display = M5Cardputer.Display;
  const int x = static_cast<int>(bin) * 2;
  const int top = dbToY(level[bin]);
  display.fillRect(x, PLOT_TOP, 2, top - PLOT_TOP, BLACK);
  // Grelha de 20 em 20 dB por baixo das barras.
  for (int db = -100; db <= -40; db += 20) {
    const int y = dbToY(db);
    if (y < top && (bin % 3) == 0) display.fillRect(x, y, 1, 1, GRID);
  }
  if (PLOT_BOTTOM - top > 0) display.fillRect(x, top, 2, PLOT_BOTTOM - top, barColor(level[bin]));
  display.fillRect(x, dbToY(peak[bin]), 2, 1, YELLOW);
  if (bin == cursorBin) display.fillRect(x, PLOT_TOP, 1, PLOT_HEIGHT, WHITE);
}

void drawCursorLine() {
  char line[48];
  const double mhz = binFrequency(current(), cursorBin);
  if (sweepMedianReady) {
    std::snprintf(line, sizeof(line), "> %.3f MHz %4.0f P%4.0f N%4.0f dBm", mhz,
                  level[cursorBin], peak[cursorBin], sweepMedian);
  } else {
    std::snprintf(line, sizeof(line), "> %.3f MHz %4.0f P%4.0f N -- dBm", mhz,
                  level[cursorBin], peak[cursorBin]);
  }
  text(3, CURSOR_Y, WHITE, UI_BACKGROUND, line);
}

void drawScanInfo() {
  char line[48];
  if (current().antenna != ANTENNAS[antenna]) {
    std::snprintf(line, sizeof(line), "%s: use a antena de %u MHz (a)", current().name,
                  current().antenna);
    text(3, INFO_Y, YELLOW, UI_BACKGROUND, line);
  } else {
    if (rfMode && strongestReady) {
      std::snprintf(line, sizeof(line), "%s BW%uk P%.3f %4.0f L%d  ", current().name,
                    Cc1101::BANDWIDTHS[bandwidth].khz,
                    binFrequency(current(), strongestBin), peak[strongestBin], rfThreshold);
    } else if (rfMode) {
      std::snprintf(line, sizeof(line), "%s BW%uk P -- L%d             ", current().name,
                    Cc1101::BANDWIDTHS[bandwidth].khz, rfThreshold);
    } else if (strongestReady) {
      std::snprintf(line, sizeof(line), "%s BW%uk Ant%u P%.3f %4.0f  ", current().name,
                    Cc1101::BANDWIDTHS[bandwidth].khz, ANTENNAS[antenna],
                    binFrequency(current(), strongestBin), peak[strongestBin]);
    } else {
      std::snprintf(line, sizeof(line), "%s BW%uk Ant%u P --                 ", current().name,
                    Cc1101::BANDWIDTHS[bandwidth].khz, ANTENNAS[antenna]);
    }
    text(3, INFO_Y, UI_SUBTEXT, UI_BACKGROUND, line);
  }
}

void drawAxis() {
  char label[12];
  std::snprintf(label, sizeof(label), "%.1f", current().startMhz);
  text(1, AXIS_Y, UI_SUBTEXT, UI_BACKGROUND, label);
  std::snprintf(label, sizeof(label), "%.1f", (current().startMhz + current().endMhz) / 2);
  text(120 - static_cast<int>(std::strlen(label)) * 3, AXIS_Y, UI_SUBTEXT, UI_BACKGROUND, label);
  std::snprintf(label, sizeof(label), "%.1f", current().endMhz);
  text(239 - static_cast<int>(std::strlen(label)) * 6, AXIS_Y, UI_SUBTEXT, UI_BACKGROUND, label);
}

// Uma linha da cascata, juntando pontos seguidos da mesma cor num so
// retangulo (menos operacoes de desenho).
void drawWaterfallLine(size_t row, int y) {
  auto& display = M5Cardputer.Display;
  const uint8_t* values = waterfall + row * BINS;
  size_t start = 0;
  uint16_t color = values[0] ? heatColor(values[0] - 128.0) : BLACK;
  for (size_t bin = 1; bin <= BINS; ++bin) {
    const uint16_t next =
        bin < BINS ? (values[bin] ? heatColor(values[bin] - 128.0) : BLACK) : static_cast<uint16_t>(~color);
    if (bin == BINS || next != color) {
      display.fillRect(static_cast<int>(start) * 2, y, static_cast<int>(bin - start) * 2, 1, color);
      start = bin;
      color = next;
    }
  }
}

void drawWaterfall() {
  if (!waterfall) {
    text(3, PLOT_TOP + 10, UI_NEGATIVE, UI_BACKGROUND, "Sem memoria para a cascata.");
    return;
  }
  // A linha mais recente fica em cima.
  for (int i = 0; i < PLOT_HEIGHT; ++i) {
    const size_t row = (waterfallRow + PLOT_HEIGHT - 1 - i) % PLOT_HEIGHT;
    drawWaterfallLine(row, PLOT_TOP + i);
  }
  M5Cardputer.Display.fillRect(static_cast<int>(cursorBin) * 2, PLOT_TOP - 2, 2, 2, WHITE);
}

void drawTuneValues() {
  auto& display = M5Cardputer.Display;
  char line[48];
  std::snprintf(line, sizeof(line), "RSSI %6.1f dBm  passo %gk   ", tuneLevel,
                STEPS_KHZ[stepIndex]);
  text(3, 42, WHITE, UI_BACKGROUND, line);
  // Estado do Ouvir, a direita: verde com o squelch aberto.
  const char* mode = foxOn                      ? "CACA"
                     : listen == Listen::Fm     ? "NFM"
                     : listen == Listen::FmWide ? "WFM"
                     : listen == Listen::Ook    ? "OOK"
                                                : "";
  if (foxOn) {
    std::snprintf(line, sizeof(line), "+%2.0fdB", tuneLevel - noiseFloor > 0 ? tuneLevel - noiseFloor : 0);
    text(240 - 7 * 6, 34, foxInterval(tuneLevel - noiseFloor) ? UI_POSITIVE : UI_SUBTEXT, UI_BACKGROUND, line);
    return;
  }
  if (*mode) {
    std::snprintf(line, sizeof(line), "%s %s", mode, !squelchOn ? "sq-" : squelchOpen ? "))" : "  ");
  } else {
    std::snprintf(line, sizeof(line), "      ");
  }
  text(240 - 7 * 6, 34, listen != Listen::Off && (squelchOpen || !squelchOn) ? UI_POSITIVE : UI_SUBTEXT,
       UI_BACKGROUND, line);
  const int width = static_cast<int>((tuneLevel - DB_MIN) / (DB_MAX - DB_MIN) * 232);
  const int bar = width < 0 ? 0 : width > 232 ? 232 : width;
  display.fillRect(4, 52, bar, 7, barColor(tuneLevel));
  display.fillRect(4 + bar, 52, 232 - bar, 7, BLACK);
  // Historico do RSSI: 120 pontos, o mais recente a direita.
  constexpr int top = 63, bottom = 104;
  display.fillRect(0, top, 240, bottom - top, BLACK);
  const int floorY = top + static_cast<int>((DB_MAX - noiseFloor) / (DB_MAX - DB_MIN) * (bottom - top));
  display.drawLine(0, floorY, 239, floorY, GRID);
  int previousY = -1;
  for (size_t i = 0; i < BINS; ++i) {
    const float value = history[(historyHead + i) % BINS];
    double t = (value - DB_MIN) / (DB_MAX - DB_MIN);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    const int y = bottom - 1 - static_cast<int>(t * (bottom - top - 1));
    if (previousY >= 0) display.drawLine(static_cast<int>(i - 1) * 2, previousY, static_cast<int>(i) * 2, y, barColor(value));
    previousY = y;
  }
  if (audioMessage[0]) {
    std::snprintf(line, sizeof(line), "%-38.38s", audioMessage);
  } else if (listen != Listen::Off) {
    // A ouvir: volume (- =) e filtro (m) em vez das rajadas.
    std::snprintf(line, sizeof(line), "Ruido %4.0f  Vol %3u%%  m %-6s   ", noiseFloor,
                  static_cast<unsigned>(listenVolume * 100 / 255), FILTER_NAMES[filterMode]);
  } else {
    std::snprintf(line, sizeof(line), "Ruido %4.0f raj %lu Vol %u%%   ", noiseFloor,
                  static_cast<unsigned long>(bursts), static_cast<unsigned>(listenVolume * 100 / 255));
  }
  text(3, AXIS_Y, UI_SUBTEXT, UI_BACKGROUND, line);
}

void draw() {
  char scanFooter[48];
  std::snprintf(scanFooter, sizeof(scanFooter), "p pico h limpa f freq z zoom x%u k",
                static_cast<unsigned>(CURSOR_STEPS[cursorStep]));
  const char* footers[] = {scanFooter, scanFooter,
                           fromChannels ? "^v canal j modo o ouvir -/= vol"
                                        : "<> freq ^v passo j modo o ouvir",
                           inputOn ? "ENTER seguinte  DEL apagar"
                                   : "ENTER ouvir a juntar d apagar s scan",
                           "r captar s guarda l ler c slot v"};
  const char* titles[] = {"SUB-GHZ | ESPECTRO", "SUB-GHZ | CASCATA", "SUB-GHZ | SINTONIA EXP",
                          "SUB-GHZ | CANAIS", "SUB-GHZ | GRAVAR OOK"};
  const char* rfTitles[] = {"RF | ESPECTRO", "RF | CASCATA", "RF | SINTONIA EXP",
                            "RF | CANAIS", "RF | GRAVAR OOK"};
  const size_t index = static_cast<size_t>(view);
  const char* footer = footers[index];
  if (rfMode && (view == View::Spectrum || view == View::Waterfall))
    footer = "v vista f freq k raw -/= limiar";
  if (rfMode && view == View::Capture) footer = "r captar s guardar l ler c slot v";
  Ui::frame(amProbeShown ? "AM | TESTE RSSI" : rfMode ? rfTitles[index] : titles[index],
            !radioOk ? "ENTER tentar t som BACK sair"
                                   : scanInput ? "ENTER centrar  DEL apagar"
                                   : amProbeShown ? "ENTER repetir  DEL voltar"
                                   : selectingListen ? "^v escolher ENTER  DEL voltar" : footer);
  if (!radioOk) {
    text(3, 24, UI_NEGATIVE, UI_BACKGROUND, radioError);
    text(3, 40, UI_TEXT, UI_BACKGROUND, "Ligue o Cap CC1101 com o aparelho");
    text(3, 50, UI_TEXT, UI_BACKGROUND, "desligado e escolha a antena da");
    text(3, 60, UI_TEXT, UI_BACKGROUND, "banda (315, 433 ou 868/915 MHz).");
    text(3, 76, UI_SUBTEXT, UI_BACKGROUND, "ENTER tenta de novo. So rececao.");
    text(3, 96, audioMessage[0] ? UI_NEGATIVE : UI_SUBTEXT, UI_BACKGROUND,
         audioMessage[0] ? audioMessage : "t som  -/= volume");
    return;
  }
  char line[48];
  if (scanInput) {
    text(3, 25, UI_TEXT, UI_BACKGROUND, "Centrar em frequencia");
    text(3, 42, UI_SUBTEXT, UI_BACKGROUND, "MHz (ex. 439.100):");
    std::snprintf(line, sizeof(line), "> %s_", inputText);
    text(3, 57, YELLOW, UI_BACKGROUND, line);
    if (channelMessage[0]) text(3, 80, UI_NEGATIVE, UI_BACKGROUND, channelMessage);
    return;
  }
  if (amProbeShown) {
    std::snprintf(line, sizeof(line), "%.3f MHz  8kHz: %u/%u", tuneMhz,
                  amProbe.count, AM_PROBE_SAMPLES);
    text(3, 21, UI_TEXT, UI_BACKGROUND, line);
    std::snprintf(line, sizeof(line), "Tempo %lu us  atraso max %lu us",
                  static_cast<unsigned long>(amProbe.elapsedUs),
                  static_cast<unsigned long>(amProbe.maxLagUs));
    text(3, 34, UI_SUBTEXT, UI_BACKGROUND, line);
    std::snprintf(line, sizeof(line), ">25us: %u  prazo perdido: %u", amProbe.late, amProbe.missed);
    text(3, 47, amProbe.late || amProbe.missed ? YELLOW : UI_POSITIVE, UI_BACKGROUND, line);
    std::snprintf(line, sizeof(line), "RSSI %.1f a %.1f dBm", amProbe.minRssi, amProbe.maxRssi);
    text(3, 60, UI_TEXT, UI_BACKGROUND, line);
    std::snprintf(line, sizeof(line), "Modelo RMS %.1f%%", amProbe.rms * 100.0f);
    text(3, 73, UI_SUBTEXT, UI_BACKGROUND, line);
    text(3, 94, UI_SUBTEXT, UI_BACKGROUND, "Teste curto; nao prova audio AM.");
    return;
  }
  if (selectingListen) {
    const char* const names[] = {"Desligado", "NFM digital", "WFM digital",
                                 "OOK digital", "AM: teste RSSI (sem audio)"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
      std::snprintf(line, sizeof(line), "%c %s", i == listenSelection ? '>' : ' ', names[i]);
      text(3, 21 + static_cast<int>(i) * 13, i == listenSelection ? YELLOW : UI_TEXT,
           UI_BACKGROUND, line);
    }
    text(3, 92, UI_SUBTEXT, UI_BACKGROUND, "FM/OOK: dados digitais.");
    return;
  }
  if (view == View::Channels) {
    drawChannels();
    return;
  }
  if (view == View::Capture) {
    drawCapture();
    return;
  }
  if (view == View::Tune) {
    M5Cardputer.Display.setTextSize(2);
    // 4 ou 5 casas para canais como 438,2375 ou 446,00625 MHz.
    const uint32_t hz = static_cast<uint32_t>(std::llround(tuneMhz * 1e6));
    if (hz % 1000 == 0) {
      std::snprintf(line, sizeof(line), "%.3f MHz", tuneMhz);
    } else {
      char mhz[16];
      RadioChannels::formatMhz(hz, mhz, sizeof(mhz));
      std::snprintf(line, sizeof(line), "%s MHz", mhz);
    }
    text(3, 22, YELLOW, UI_BACKGROUND, line);
    M5Cardputer.Display.setTextSize(1);
    const uint16_t wanted = antennaFor(tuneMhz);
    if (wanted != ANTENNAS[antenna]) {
      std::snprintf(line, sizeof(line), "Ant %u", wanted);
      text(240 - 7 * 6, 26, YELLOW, UI_BACKGROUND, line);
    } else {
      std::snprintf(line, sizeof(line), "Ant %u", wanted);
      text(240 - 7 * 6, 26, UI_SUBTEXT, UI_BACKGROUND, line);
    }
    drawTuneValues();
    return;
  }
  drawScanInfo();
  drawCursorLine();
  if (view == View::Spectrum) {
    for (size_t bin = 0; bin < BINS; ++bin) drawColumn(bin);
  } else {
    drawWaterfall();
  }
  drawAxis();
}

void leaveZoom() {
  if (!zoomOn) return;
  const double frequency = binFrequency(zoomPreset, cursorBin);
  zoomOn = false;
  bandwidth = savedBandwidth;
  const Preset& full = PRESETS[preset];
  const double position = (frequency - full.startMhz) / (full.endMhz - full.startMhz);
  const double clamped = position < 0 ? 0 : position > 1 ? 1 : position;
  cursorBin = static_cast<size_t>(std::lround(clamped * (BINS - 1)));
}

void centerZoom(double frequency) {
  const Cc1101::Range* range = nullptr;
  for (const auto& candidate : Cc1101::CHIP_RANGES) {
    if (frequency >= candidate.startMhz && frequency <= candidate.endMhz) {
      range = &candidate;
      break;
    }
  }
  if (!range) return;
  const double span = 2 * ZOOM_HALF_MHZ;
  double start = frequency - span * (BINS / 2) / (BINS - 1);
  if (start < range->startMhz) start = range->startMhz;
  if (start + span > range->endMhz) start = range->endMhz - span;
  if (!zoomOn) savedBandwidth = bandwidth;
  zoomPreset = Preset{"zoom", start, start + span, antennaFor(frequency)};
  zoomOn = true;
  bandwidth = 0;
  cursorBin = static_cast<size_t>(std::lround((frequency - start) * (BINS - 1) / span));
}

// O zoom usa 58 kHz e repoe a largura anterior ao regressar a faixa.
void toggleZoom() {
  if (zoomOn) leaveZoom();
  else centerZoom(binFrequency(current(), cursorBin));
  if (radioOk && !applyBandwidth()) return;
  resetSweep();
  draw();
}

void startRadio() {
#ifndef CARDPUTER_OS_NO_MESH
  // Com Meshtastic: recusa se o Cap LoRa estiver ligado e para o GPS do core.
  if (!MeshtasticApp::beginExternalRadio(radioError, sizeof(radioError))) {
    radioOk = false;
    return;
  }
#endif
  radioOk = Cc1101::begin(radioError, sizeof(radioError));
  if (radioOk) applyBandwidth();
}

void setView(View next) {
  if (next != View::Tune && listen != Listen::Off && !setListen(Listen::Off)) {
    draw();
    return;
  }
  if (next != View::Tune) foxOn = false;
  if (next != View::Tune) fromChannels = false;
  if (next != View::Channels) scanning = false;
  view = next;
  if (view == View::Tune) {
    if (!retune(tuneMhz)) return;
    for (auto& value : history) value = static_cast<float>(DB_MIN);
    bursts = 0;
    aboveThreshold = false;
    tuneLevel = static_cast<float>(Cc1101::readRssi());  // ja com um valor
    history[historyHead] = tuneLevel;
    historyHead = (historyHead + 1) % BINS;
  } else {
    sweepBin = 0;
  }
  draw();
}

void stepTune(int direction) {
  double next = tuneMhz + direction * STEPS_KHZ[stepIndex] / 1000.0;
  if (!Cc1101::validFrequency(next)) {
    // Salta para a faixa seguinte/anterior do chip.
    const size_t count = sizeof(Cc1101::CHIP_RANGES) / sizeof(Cc1101::CHIP_RANGES[0]);
    for (size_t i = 0; i < count; ++i) {
      const auto& range = Cc1101::CHIP_RANGES[direction > 0 ? i : count - 1 - i];
      if (direction > 0 && range.startMhz > tuneMhz) { next = range.startMhz; break; }
      if (direction < 0 && range.endMhz < tuneMhz) { next = range.endMhz; break; }
    }
    if (!Cc1101::validFrequency(next)) return;
  }
  if (!retune(next)) return;
  tuneMhz = next;
  draw();
}

// Mede uma frequencia do varrimento.
void sweepOne() {
  if (!retune(binFrequency(current(), sweepBin))) return;
  const float value = static_cast<float>(Cc1101::readRssi());
  level[sweepBin] = value;
  if (value > peak[sweepBin]) peak[sweepBin] = value;
  if ((!rfMode || value >= rfThreshold) &&
      (!strongestReady || peak[sweepBin] > peak[strongestBin])) {
    strongestBin = sweepBin;
    strongestReady = true;
  }
  if (waterfall) {
    double stored = value + 128.0;
    stored = stored < 1 ? 1 : stored > 255 ? 255 : stored;
    waterfall[waterfallRow * BINS + sweepBin] = static_cast<uint8_t>(stored);
  }
#ifdef CPOS_CC1101_HARDWARE
  if (view == View::Spectrum) {
    drawColumn(sweepBin);
    if (sweepBin == cursorBin) drawCursorLine();
  }
#endif
  if (++sweepBin < BINS) return;
  sweepBin = 0;
  ++sweeps;
  float sorted[BINS];
  std::copy(level, level + BINS, sorted);
  std::sort(sorted, sorted + BINS);
  sweepMedian = (sorted[BINS / 2 - 1] + sorted[BINS / 2]) / 2;
  sweepMedianReady = true;
  if (waterfall) {
    const size_t finished = waterfallRow;
    waterfallRow = (waterfallRow + 1) % PLOT_HEIGHT;
    std::memset(waterfall + waterfallRow * BINS, 0, BINS);
#ifdef CPOS_CC1101_HARDWARE
    if (view == View::Waterfall) {
      // No aparelho redesenha-se a cascata inteira a cada varrimento
      // (~1000 retangulos), sem limpar o ecra: nao pisca.
      (void)finished;
      drawWaterfall();
      drawCursorLine();
    }
#else
    (void)finished;
#endif
  }
#ifdef CPOS_CC1101_HARDWARE
  drawScanInfo();
  if (view == View::Spectrum) drawCursorLine();
#endif
#ifndef CPOS_CC1101_HARDWARE
  // No emulador o ecra guarda todas as operacoes de desenho: em vez de
  // desenhar ponto a ponto, redesenha a vista no fim de cada varrimento.
  draw();
#endif
}

// ---- Canais (radioamador, PMR446 e os do utilizador) ----
constexpr int CHANNEL_ROWS = 8;

void setChannelMessage(const char* text) {
  std::snprintf(channelMessage, sizeof(channelMessage), "%s", text);
}

bool saveChannels() {
  if (!channels) return false;
  if (!SdBus::mount(true)) {
    setChannelMessage("Sem microSD: nao guardado.");
    return false;
  }
  if (!SD.exists(RadioChannels::DIR)) SD.mkdir(RadioChannels::DIR);
  File file = SD.open(RadioChannels::PATH, FILE_WRITE);
  if (!file) {
    setChannelMessage("Erro a escrever no microSD.");
    return false;
  }
  const char* header = RadioChannels::fileHeader();
  file.write(reinterpret_cast<const uint8_t*>(header), std::strlen(header));
  char line[96];
  for (size_t i = 0; i < channelCount; ++i) {
    const size_t length = RadioChannels::formatLine(channels[i], line, sizeof(line));
    if (length) file.write(reinterpret_cast<const uint8_t*>(line), length);
  }
  file.close();
  channelsFromSd = true;
  return true;
}

void loadChannels() {
  if (!channels) {
    channels = static_cast<RadioChannels::Channel*>(
        std::calloc(RadioChannels::MAX_CHANNELS, sizeof(RadioChannels::Channel)));
  }
  channelCount = 0;
  channelSel = 0;
  channelsFromSd = false;
  channelMessage[0] = '\0';
  if (!channels) return;
  if (!SdBus::mount(false)) {
    channelCount = RadioChannels::defaults(channels, RadioChannels::MAX_CHANNELS);
    setChannelMessage("Sem microSD: lista base (so leitura)");
    return;
  }
  if (SD.exists(RadioChannels::PATH)) {
    File file = SD.open(RadioChannels::PATH, FILE_READ);
    if (file) {
      char line[96];
      size_t length = 0;
      bool more = true;
      while (more && channelCount < RadioChannels::MAX_CHANNELS) {
        const int c = file.read();
        more = c >= 0;
        if (more && c != '\n') {
          if (length + 1 < sizeof(line)) line[length++] = static_cast<char>(c);
          continue;
        }
        line[length] = '\0';
        length = 0;
        if (RadioChannels::parseLine(line, channels[channelCount])) ++channelCount;
      }
      file.close();
      channelsFromSd = true;
    }
  }
  if (channelCount == 0) {
    // Primeira vez (ou ficheiro vazio): lista base, gravada no microSD.
    channelCount = RadioChannels::defaults(channels, RadioChannels::MAX_CHANNELS);
    if (saveChannels()) setChannelMessage("Lista criada em /radio/canais.tsv");
    else setChannelMessage("Sem microSD: lista base (so leitura)");
  }
}

void freeChannels() {
  std::free(channels);
  channels = nullptr;
  channelCount = 0;
}

void drawChannelInput() {
  text(3, 24, UI_TEXT, UI_BACKGROUND, "Juntar canal");
  char line[48];
  if (inputStep == 0) {
    text(3, 40, UI_SUBTEXT, UI_BACKGROUND, "Frequencia em MHz (ex. 439.425):");
  } else {
    char mhz[16];
    RadioChannels::formatMhz(inputHz, mhz, sizeof(mhz));
    std::snprintf(line, sizeof(line), "Frequencia %s MHz", mhz);
    text(3, 40, UI_SUBTEXT, UI_BACKGROUND, line);
    text(3, 52, UI_SUBTEXT, UI_BACKGROUND, "Nome (ENTER sem nome: automatico):");
  }
  std::snprintf(line, sizeof(line), "> %s_", inputText);
  text(3, inputStep == 0 ? 54 : 66, YELLOW, UI_BACKGROUND, line);
  if (channelMessage[0]) text(3, 92, UI_NEGATIVE, UI_BACKGROUND, channelMessage);
}

void drawChannels() {
  auto& display = M5Cardputer.Display;
  if (inputOn) {
    drawChannelInput();
    return;
  }
  if (!channels || channelCount == 0) {
    text(3, 30, UI_NEGATIVE, UI_BACKGROUND, "Sem memoria para a lista.");
    return;
  }
  char line[64];
  const size_t first = (channelSel / CHANNEL_ROWS) * CHANNEL_ROWS;
  for (int row = 0; row < CHANNEL_ROWS; ++row) {
    const size_t index = first + static_cast<size_t>(row);
    const int y = 21 + row * 10;
    if (index >= channelCount) break;
    const RadioChannels::Channel& c = channels[index];
    const bool selected = index == channelSel;
    if (selected) display.fillRect(0, y - 1, 240, 10, UI_TILE);
    char mhz[16];
    RadioChannels::formatMhz(c.hz, mhz, sizeof(mhz));
    char rssi[8] = "";
    if (c.rssi) std::snprintf(rssi, sizeof(rssi), "%4d", c.rssi);
    std::snprintf(line, sizeof(line), "%c%-17.17s %-9s %s", selected ? '>' : ' ', c.name, mhz, rssi);
    const uint16_t color = c.rssi && c.rssi > noiseFloor + 10 ? UI_POSITIVE : UI_TEXT;
    text(0, y, color, selected ? UI_TILE : UI_BACKGROUND, line);
  }
  // Linha de estado: nota do canal, mensagem ou progresso do varrimento.
  if (scanning) {
    std::snprintf(line, sizeof(line), "Varrimento %u/%u...", static_cast<unsigned>(scanIndex),
                  static_cast<unsigned>(channelCount));
  } else if (channelMessage[0]) {
    std::snprintf(line, sizeof(line), "%s", channelMessage);
  } else {
    const RadioChannels::Channel& c = channels[channelSel];
    std::snprintf(line, sizeof(line), "%u/%u %s", static_cast<unsigned>(channelSel + 1),
                  static_cast<unsigned>(channelCount), c.note);
  }
  text(3, 103, UI_SUBTEXT, UI_BACKGROUND, line);
}

void tuneChannel(size_t index) {
  if (!channels || index >= channelCount) return;
  channelSel = index;
  const double mhz = channels[index].hz / 1e6;
  if (!Cc1101::validFrequency(mhz)) {
    setChannelMessage("Fora das faixas do CC1101.");
    draw();
    return;
  }
  tuneMhz = mhz;
  // A antena certa para a faixa (o utilizador troca-a fisicamente).
  for (size_t i = 0; i < ANTENNA_COUNT; ++i) {
    if (ANTENNAS[i] == antennaFor(mhz)) antenna = i;
  }
  fromChannels = true;
  if (view != View::Tune) {
    setView(View::Tune);
  } else {
    if (!retune(tuneMhz)) return;
    noiseFloor = -100.0f;
  }
  if (!radioOk) return;
  if (listen != Listen::Fm && !setListen(Listen::Fm)) { draw(); return; }
  draw();
}

void stepChannel(int direction) {
  if (channelCount == 0) return;
  const size_t next = (channelSel + (direction > 0 ? 1 : channelCount - 1)) % channelCount;
  tuneChannel(next);
}

void startScan() {
  if (!channels || channelCount == 0) return;
  scanning = true;
  scanIndex = 0;
  channelMessage[0] = '\0';
  drawChannels();
}

// Um canal por volta do ciclo: sintoniza e mede o RSSI.
void scanStep() {
  if (!scanning || !channels) return;
  if (scanIndex < channelCount) {
    RadioChannels::Channel& c = channels[scanIndex];
    const double mhz = c.hz / 1e6;
    if (Cc1101::validFrequency(mhz)) {
      if (!retune(mhz)) { scanning = false; return; }
      float best = -130;
      for (int i = 0; i < 3; ++i) {
        const float value = static_cast<float>(Cc1101::readRssi());
        if (value > best) best = value;
      }
      c.rssi = static_cast<int16_t>(std::lround(best));
    }
    ++scanIndex;
    if (scanIndex % 4 == 0) drawChannels();
    return;
  }
  scanning = false;
  size_t strongest = 0;
  for (size_t i = 1; i < channelCount; ++i) {
    if (channels[i].rssi > channels[strongest].rssi) strongest = i;
  }
  std::snprintf(channelMessage, sizeof(channelMessage), "Mais forte: %.16s %d dBm",
                channels[strongest].name, channels[strongest].rssi);
  channelSel = strongest;
  if (!retune(tuneMhz)) return;
  draw();
}

void drawCapture() {
  char line[48];
  std::snprintf(line, sizeof(line), "Freq selecionada: %.6f MHz", captureMhz);
  text(3, 21, UI_TEXT, UI_BACKGROUND, line);
  std::snprintf(line, sizeof(line), "BW%uk  OOK  slot %u (c)", Cc1101::BANDWIDTHS[bandwidth].khz,
                captureSlot);
  text(3, 33, UI_SUBTEXT, UI_BACKGROUND, line);
  if (rfMode) {
    if (recording.count) {
      std::snprintf(line, sizeof(line), "Dados: %.6f MHz, %u pulsos",
                    recording.frequencyHz / 1e6, static_cast<unsigned>(recording.count));
      text(3, 44, YELLOW, UI_BACKGROUND, line);
    } else {
      text(3, 44, UI_SUBTEXT, UI_BACKGROUND, "Sem dados em memoria.");
    }
    if (capturing) {
      std::snprintf(line, sizeof(line), "RSSI %4.0f  limiar %d dBm   ", captureRssi, rfThreshold);
    } else {
      std::snprintf(line, sizeof(line), "RSSI --  limiar %d dBm        ", rfThreshold);
    }
    text(3, 55, UI_SUBTEXT, UI_BACKGROUND, line);
    auto& display = M5Cardputer.Display;
    display.fillRect(3, 66, 234, 17, UI_BACKGROUND);
    if (recording.count) {
      const size_t first = captureWavePage * WAVE_PULSES;
      const size_t last = std::min(first + WAVE_PULSES, static_cast<size_t>(recording.count));
      uint32_t total = 0;
      for (size_t i = first; i < last; ++i) total += recording.pulses[i] & 0x7fff;
      uint32_t elapsed = 0;
      int previousY = (recording.pulses[first] & 0x8000) ? 67 : 80;
      for (size_t i = first; i < last; ++i) {
        const int x0 = 3 + static_cast<int>(elapsed * 233u / total);
        elapsed += recording.pulses[i] & 0x7fff;
        const int x1 = 3 + static_cast<int>(elapsed * 233u / total);
        const int y = (recording.pulses[i] & 0x8000) ? 67 : 80;
        display.drawLine(x0, previousY, x0, y, YELLOW);
        display.drawLine(x0, y, x1, y, YELLOW);
        previousY = y;
      }
    } else {
      text(3, 69, UI_SUBTEXT, UI_BACKGROUND, "Onda: sem impulsos.");
    }
    text(3, 87, capturing ? YELLOW : UI_TEXT, UI_BACKGROUND,
         capturing ? "A captar: emita; r cancela." : captureMessage);
    if (recording.count) {
      std::snprintf(line, sizeof(line), "-/= limiar  onda %u/%u (w)",
                    static_cast<unsigned>(captureWavePage + 1),
                    static_cast<unsigned>((recording.count + WAVE_PULSES - 1) / WAVE_PULSES));
      text(3, 100, UI_SUBTEXT, UI_BACKGROUND, line);
    } else {
      text(3, 100, UI_SUBTEXT, UI_BACKGROUND, "-/= limiar  so rececao");
    }
    return;
  }
  if (recording.count) {
    std::snprintf(line, sizeof(line), "Dados: %.6f MHz, %u pulsos",
                  recording.frequencyHz / 1e6, static_cast<unsigned>(recording.count));
    text(3, 49, YELLOW, UI_BACKGROUND, line);
    text(3, 61, UI_SUBTEXT, UI_BACKGROUND, "Dados brutos; valide a origem.");
  } else {
    text(3, 49, UI_SUBTEXT, UI_BACKGROUND, "Sem dados em memoria.");
    if (capturing) {
      std::snprintf(line, sizeof(line), "RSSI %4.0f limiar %4.0f dBm", captureRssi, captureThreshold);
      text(3, 61, UI_SUBTEXT, UI_BACKGROUND, line);
    } else {
      text(3, 61, UI_SUBTEXT, UI_BACKGROUND, "r inicia ou substitui a captura.");
    }
  }
  text(3, 81, capturing ? YELLOW : UI_TEXT, UI_BACKGROUND,
       capturing ? "A captar: emita; r cancela." : captureMessage);
  text(3, 97, UI_SUBTEXT, UI_BACKGROUND, "So rececao; nao transmite.");
}

bool stopCapture() {
  if (!capturing) return true;
  if (captureReceiverActive && !OokCapture::stop()) {
    std::snprintf(captureMessage, sizeof(captureMessage), "Erro ao parar RMT: %d", OokCapture::lastError());
    return false;
  }
  captureReceiverActive = false;
  capturing = false;
  return true;
}

void startCapture() {
#if defined(ARDUINO) && !defined(CPOS_CC1101_HARDWARE)
  std::snprintf(captureMessage, sizeof(captureMessage), "Captura indisponivel no emulador.");
  draw();
  return;
#endif
  if (!rfMode && (captureMhz < 430.0 || captureMhz > 440.0 || ANTENNAS[antenna] != 433)) {
    std::snprintf(captureMessage, sizeof(captureMessage), "Selecione 430-440 e antena 433.");
    draw();
    return;
  }
  if (rfMode && (!Cc1101::validFrequency(captureMhz) || antennaFor(captureMhz) != ANTENNAS[antenna])) {
    std::snprintf(captureMessage, sizeof(captureMessage), "Escolha a antena da frequencia.");
    draw();
    return;
  }
  if (!Cc1101::setDemod(Cc1101::Demod::Ook) || !retune(captureMhz)) {
    if (radioOk) { radioFailure(); draw(); }
    return;
  }
  captureRssi = static_cast<float>(Cc1101::readRssi());
  captureThreshold = rfMode ? static_cast<float>(rfThreshold) : captureRssi + 10.0f;
  recording.count = 0;
  captureWavePage = 0;
  recording.frequencyHz = static_cast<uint32_t>(std::llround(captureMhz * 1e6));
  capturing = true;
  captureReceiverActive = false;
  captureTriggered = false;
  captureAwaitRelease = false;
  captureStarted = millis();
  captureLastDraw = captureStarted;
  captureMessage[0] = '\0';
  draw();
}

void captureStep() {
  if (!capturing) return;
  const bool timedOut = static_cast<uint32_t>(millis() - captureStarted) >= 10000;
  captureRssi = static_cast<float>(Cc1101::readRssi());
  if (captureAwaitRelease && captureRssi <= captureThreshold) captureAwaitRelease = false;
  OokCapture::Result result = OokCapture::Result::Waiting;
  if (!timedOut && !captureReceiverActive && !captureAwaitRelease && captureRssi > captureThreshold) {
    if (!OokCapture::start()) {
      std::snprintf(captureMessage, sizeof(captureMessage), "Erro ao iniciar RMT: %d", OokCapture::lastError());
      capturing = false;
      draw();
      return;
    }
    captureReceiverActive = true;
    captureTriggered = true;
    captureReceiverStarted = millis();
  }
  if (captureReceiverActive) result = OokCapture::poll(recording, true);
  if (result == OokCapture::Result::Waiting && !timedOut) {
    if (captureReceiverActive && static_cast<uint32_t>(millis() - captureReceiverStarted) >= 200) {
      if (!OokCapture::stop()) {
        std::snprintf(captureMessage, sizeof(captureMessage), "Erro ao parar RMT: %d", OokCapture::lastError());
        draw();
        return;
      }
      captureReceiverActive = false;
      captureAwaitRelease = true;
    }
    if (static_cast<uint32_t>(millis() - captureLastDraw) >= 300) {
      captureLastDraw = millis();
      drawCapture();
    }
    return;
  }
  const int error = OokCapture::lastError();
  if (!stopCapture()) { draw(); return; }
  if (result == OokCapture::Result::Captured) {
    std::snprintf(captureMessage, sizeof(captureMessage), "Captado; confirme antes de guardar.");
  } else {
    recording.count = 0;
    if (result == OokCapture::Result::Overflow)
      std::snprintf(captureMessage, sizeof(captureMessage), "Sinal demasiado longo; tente de novo.");
    else if (result == OokCapture::Result::Error)
      std::snprintf(captureMessage, sizeof(captureMessage), "Erro de captura: %d", error);
    else
      std::snprintf(captureMessage, sizeof(captureMessage), "%s",
                    captureTriggered ? "RSSI subiu; sem pulsos OOK." : "Sem disparo de sinal OOK.");
  }
  draw();
}

void beginInput(int step) {
  inputOn = true;
  inputStep = step;
  inputText[0] = '\0';
  channelMessage[0] = '\0';
  if (step == 1) inputHz = static_cast<uint32_t>(std::llround(tuneMhz * 1e6));
  if (view != View::Channels) setView(View::Channels);
  else draw();
}

void inputEnter() {
  if (inputStep == 0) {
    const uint32_t hz = RadioChannels::parseMhz(inputText);
    if (hz == 0 || !Cc1101::validFrequency(hz / 1e6)) {
      setChannelMessage("Fora de 300-348/387-464/779-928");
      draw();
      return;
    }
    inputHz = hz;
    inputStep = 1;
    inputText[0] = '\0';
    channelMessage[0] = '\0';
    draw();
    return;
  }
  if (channelCount >= RadioChannels::MAX_CHANNELS) {
    inputOn = false;
    setChannelMessage("Lista cheia (80 canais).");
    draw();
    return;
  }
  RadioChannels::Channel& c = channels[channelCount];
  if (inputText[0]) {
    std::snprintf(c.name, sizeof(c.name), "%s", inputText);
  } else {
    char mhz[16];
    RadioChannels::formatMhz(inputHz, mhz, sizeof(mhz));
    std::snprintf(c.name, sizeof(c.name), "Canal %s", mhz);
  }
  c.hz = inputHz;
  std::snprintf(c.note, sizeof(c.note), "%s", "juntado no Cardputer");
  c.rssi = 0;
  channelSel = channelCount++;
  inputOn = false;
  if (saveChannels()) setChannelMessage("Guardado em /radio/canais.tsv");
  draw();
}

void inputKey(char key) {
  const size_t length = std::strlen(inputText);
  if (key < 32 || key > 126 || key == '\t') return;
  if (inputStep == 0 && !((key >= '0' && key <= '9') || key == '.' || key == ',')) return;
  if (length + 1 >= (inputStep == 0 ? 12u : sizeof(RadioChannels::Channel::name))) return;
  if (scanInput) channelMessage[0] = '\0';
  inputText[length] = key;
  inputText[length + 1] = '\0';
  draw();
}

void deleteSelected() {
  if (!channels || channelCount == 0) return;
  if (!deleteArmed) {
    deleteArmed = true;
    std::snprintf(channelMessage, sizeof(channelMessage), "D de novo apaga %.20s",
                  channels[channelSel].name);
    drawChannels();
    return;
  }
  deleteArmed = false;
  for (size_t i = channelSel; i + 1 < channelCount; ++i) channels[i] = channels[i + 1];
  --channelCount;
  if (channelSel >= channelCount && channelSel > 0) --channelSel;
  if (saveChannels()) setChannelMessage("Apagado.");
  draw();
}

}  // namespace

void open(bool rfApp) {
  rfMode = rfApp;
  rfThreshold = -80;
  selectingListen = false;
  amProbeShown = false;
  view = View::Spectrum;
  if (!waterfall) waterfall = static_cast<uint8_t*>(std::calloc(BINS * PLOT_HEIGHT, 1));
  resetSweep();
  fromChannels = false;
  inputOn = false;
  scanInput = false;
  scanning = false;
  deleteArmed = false;
  audioMessage[0] = '\0';
  recording.count = 0;
  capturing = false;
  captureReceiverActive = false;
  captureSlot = 0;
  captureWavePage = 0;
  captureMessage[0] = '\0';
  loadChannels();  // antes do radio: o microSD partilha o barramento SPI
  startRadio();
  draw();
}

void close() {
  selectingListen = false;
  amProbeShown = false;
  if (capturing) stopCapture();
  if (testToneActive) {
    M5Cardputer.Speaker.stop(TEST_CHANNEL);
    testToneActive = false;
    M5Cardputer.Speaker.setVolume(UI_VOLUME);
  }
  if (listen != Listen::Off) setListen(Listen::Off);
  foxOn = false;
  fromChannels = false;
  inputOn = false;
  scanInput = false;
  scanning = false;
  freeChannels();
  Cc1101::end();
#ifndef CARDPUTER_OS_NO_MESH
  MeshtasticApp::endExternalRadio();
#endif
  radioOk = false;
  std::free(waterfall);
  waterfall = nullptr;
}

void update() {
  if (testToneActive && static_cast<uint32_t>(millis() - testToneStarted) >= TEST_TONE_MS + 250) {
    testToneActive = false;
    if (listen == Listen::Off) M5Cardputer.Speaker.setVolume(UI_VOLUME);
    audioMessage[0] = '\0';
    draw();
  }
  if (!radioOk) return;
  if (scanInput) return;
  if (view == View::Capture) {
    captureStep();
    return;
  }
  if (view == View::Channels) {
    scanStep();
    return;
  }
  if (view == View::Tune) {
    tuneLevel = static_cast<float>(Cc1101::readRssi());
    history[historyHead] = tuneLevel;
    historyHead = (historyHead + 1) % BINS;
    // Ruido: media lenta, so com valores perto do chao.
    if (tuneLevel < noiseFloor + 6) noiseFloor = noiseFloor * 0.95f + tuneLevel * 0.05f;
    const bool above = tuneLevel > noiseFloor + 15;
    if (above && !aboveThreshold) ++bursts;
    aboveThreshold = above;
    if (foxOn) {
      const float margin = tuneLevel - noiseFloor;
      const uint32_t interval = foxInterval(margin);
      if (interval && static_cast<uint32_t>(millis() - lastFoxBeep) >= interval) {
        lastFoxBeep = millis();
        M5Cardputer.Speaker.tone(foxTone(margin), 30);
      }
    }
    if (listen != Listen::Off) {
      squelchOpen = tuneLevel > noiseFloor + SQUELCH_DB;
#ifdef CPOS_CC1101_HARDWARE
      if (!Audio::pump(!testToneActive && (squelchOpen || !squelchOn))) {
        const bool stopped = Audio::stop();
        listen = Listen::Off;
        std::snprintf(audioMessage, sizeof(audioMessage), "%s",
                      stopped ? "Erro: reproducao audio falhou." : "Erro: coluna nao reiniciou.");
        if (!Cc1101::setDemod(Cc1101::Demod::Ook)) radioFailure();
        draw();
        return;
      }
#endif
    }
    if (!selectingListen && !amProbeShown && static_cast<uint32_t>(millis() - lastTuneDraw) >= 100) {
      lastTuneDraw = millis();
#ifdef CPOS_CC1101_HARDWARE
      drawTuneValues();
#else
      draw();  // no emulador: sem acumular operacoes de desenho
#endif
    }
    return;
  }
#ifdef CPOS_CC1101_HARDWARE
  // Varre ate ~25 ms por volta do ciclo: o teclado continua a responder.
  const uint32_t start = millis();
  do {
    sweepOne();
  } while (radioOk && static_cast<uint32_t>(millis() - start) < 25);
#else
  for (size_t i = 0; i < BINS && radioOk; ++i) sweepOne();
#endif
}

void handleDirection(Direction direction) {
  if (!radioOk) return;
  if (scanInput) return;
  if (amProbeShown) return;
  if (selectingListen) {
    if (direction == Direction::Up || direction == Direction::Down) {
      listenSelection = (listenSelection + (direction == Direction::Down ? 1 : 4)) % 5;
      draw();
    }
    return;
  }
  if (view == View::Capture) {
    if (capturing) return;
    if (direction == Direction::Up || direction == Direction::Down) {
      captureSlot = (captureSlot + (direction == Direction::Down ? 1 : OokCapture::SLOT_COUNT - 1)) %
                    OokCapture::SLOT_COUNT;
      captureMessage[0] = '\0';
      draw();
    }
    return;
  }
  if (view == View::Channels) {
    if (inputOn || channelCount == 0) return;
    deleteArmed = false;
    channelMessage[0] = '\0';
    const size_t page = CHANNEL_ROWS;
    if (direction == Direction::Up) channelSel = (channelSel + channelCount - 1) % channelCount;
    else if (direction == Direction::Down) channelSel = (channelSel + 1) % channelCount;
    else if (direction == Direction::Left) channelSel = channelSel >= page ? channelSel - page : 0;
    else channelSel = channelSel + page < channelCount ? channelSel + page : channelCount - 1;
    draw();
    return;
  }
  if (view == View::Tune && fromChannels &&
      (direction == Direction::Up || direction == Direction::Down)) {
    // Canal a canal, a ouvir.
    stepChannel(direction == Direction::Down ? 1 : -1);
    return;
  }
  if (view == View::Tune) {
    if (direction == Direction::Left) stepTune(-1);
    else if (direction == Direction::Right) stepTune(1);
    else {
      const size_t count = sizeof(STEPS_KHZ) / sizeof(STEPS_KHZ[0]);
      stepIndex = direction == Direction::Up ? (stepIndex + 1) % count : (stepIndex + count - 1) % count;
      drawTuneValues();
    }
    return;
  }
  if (direction == Direction::Left || direction == Direction::Right) {
    const size_t old = cursorBin;
    const size_t step = CURSOR_STEPS[cursorStep];
    if (direction == Direction::Left) cursorBin = cursorBin >= step ? cursorBin - step : 0;
    if (direction == Direction::Right) cursorBin = cursorBin + step < BINS ? cursorBin + step : BINS - 1;
    if (view == View::Spectrum) {
      drawColumn(old);
      drawColumn(cursorBin);
      drawCursorLine();
    } else {
      draw();
    }
    return;
  }
  // So as faixas da antena ligada.
  if (zoomOn) {
    leaveZoom();
    if (!applyBandwidth()) return;
  }
  preset = nextPreset(preset, ANTENNAS[antenna], direction == Direction::Down ? 1 : -1);
  resetSweep();
  draw();
}

void handleKey(char key) {
  if (amProbeShown) return;
  if (selectingListen) {
    if (key == 'j') {
      selectingListen = false;
      draw();
    }
    return;
  }
  if (key == 't' && !scanInput && !inputOn && (view == View::Tune || !radioOk)) {
    testSpeaker();
    return;
  }
  if (!radioOk && (key == '-' || key == '=' || key == '+')) {
    const int volume = listenVolume + (key == '-' ? -35 : 35);
    listenVolume = static_cast<uint8_t>(volume < 10 ? 10 : volume > 255 ? 255 : volume);
    std::snprintf(audioMessage, sizeof(audioMessage), "Teste som Vol %u%%",
                  static_cast<unsigned>(listenVolume * 100 / 255));
    draw();
    return;
  }
  if (!radioOk) return;
  if (scanInput) {
    inputKey(key);
    return;
  }
  if (view == View::Channels && inputOn) {
    inputKey(key);
    return;
  }
  if (view == View::Tune && key == 'j') {
    selectingListen = true;
    listenSelection = static_cast<size_t>(listen);
    draw();
    return;
  }
  if (view == View::Capture) {
    if (rfMode && !capturing && (key == '-' || key == '=' || key == '+')) {
      rfThreshold = std::max(-120, std::min(-30, rfThreshold + (key == '-' ? -5 : 5)));
      draw();
      return;
    }
    if (rfMode && !capturing && key == 'w' && recording.count) {
      const size_t pages = (recording.count + WAVE_PULSES - 1) / WAVE_PULSES;
      captureWavePage = (captureWavePage + 1) % pages;
      draw();
      return;
    }
    if (key == 'r') {
      if (capturing) {
        if (stopCapture()) std::snprintf(captureMessage, sizeof(captureMessage), "Captura cancelada.");
        draw();
      } else {
        startCapture();
      }
    } else if (!capturing && key == 's') {
      OokCapture::save(captureSlot, recording, captureMessage, sizeof(captureMessage));
      draw();
    } else if (!capturing && key == 'l') {
      if (OokCapture::load(captureSlot, recording, captureMessage, sizeof(captureMessage)))
        captureWavePage = 0;
      draw();
    } else if (!capturing && key == 'c') {
      captureSlot = (captureSlot + 1) % OokCapture::SLOT_COUNT;
      captureMessage[0] = '\0';
      draw();
    } else if (!capturing && key == 'v') {
      setView(View::Spectrum);
    }
    return;
  }
  if (rfMode && (view == View::Spectrum || view == View::Waterfall) &&
      (key == '-' || key == '=' || key == '+')) {
    rfThreshold = std::max(-120, std::min(-30, rfThreshold + (key == '-' ? -5 : 5)));
    resetSweep();
    draw();
    return;
  }
  if (key == 'k' && view != View::Channels) {
    captureMhz = view == View::Tune ? tuneMhz : binFrequency(current(), cursorBin);
    captureMessage[0] = '\0';
    setView(View::Capture);
    return;
  }
  if (key != 'd') deleteArmed = false;
  if (key == 'l') {
    setView(View::Channels);
    return;
  }
  if (view == View::Channels) {
    if (key == 'a') beginInput(0);
    else if (key == 'd') deleteSelected();
    else if (key == 's') startScan();
    else if (key == 'v') setView(View::Spectrum);
    return;
  }
  if (view == View::Tune && key == 'g') {
    beginInput(1);
    return;
  }
  switch (key) {
    case 'v':
      setView(view == View::Spectrum ? View::Waterfall : view == View::Waterfall ? View::Tune : View::Spectrum);
      break;
    case 'z':
      if (view == View::Spectrum || view == View::Waterfall) toggleZoom();
      break;
    case 'f':
      if (view == View::Spectrum || view == View::Waterfall) {
        scanInput = true;
        inputStep = 0;
        inputText[0] = '\0';
        channelMessage[0] = '\0';
        draw();
      }
      break;
    case 'x':
      if (view == View::Spectrum || view == View::Waterfall) {
        cursorStep = (cursorStep + 1) % (sizeof(CURSOR_STEPS) / sizeof(CURSOR_STEPS[0]));
        draw();
      }
      break;
    case 'b':
      bandwidth = (bandwidth + 1) % Cc1101::BANDWIDTH_COUNT;
      if (!applyBandwidth()) return;
      resetSweep();
      draw();
      break;
    case 'a':
      // Troca de antena: salta para a primeira faixa dela.
      if (zoomOn) {
        leaveZoom();
        if (!applyBandwidth()) return;
      }
      antenna = (antenna + 1) % ANTENNA_COUNT;
      if (current().antenna != ANTENNAS[antenna]) {
        preset = nextPreset(preset, ANTENNAS[antenna], 1);
      }
      if (view == View::Tune && antennaFor(tuneMhz) != ANTENNAS[antenna]) {
        tuneMhz = (PRESETS[preset].startMhz + PRESETS[preset].endMhz) / 2;
        if (!retune(tuneMhz)) return;
      }
      resetSweep();
      draw();
      break;
    case 'h':
      resetSweep();
      draw();
      break;
    case 'c':
      // Caca a raposa (so na Sintonia); desliga o Ouvir, que usa o altifalante.
      if (view != View::Tune) setView(View::Tune);
      if (!radioOk) return;
      if (listen != Listen::Off && !setListen(Listen::Off)) { draw(); return; }
      foxOn = !foxOn;
      draw();
      break;
    case 'o':
      // Ouvir: desligado -> NFM -> WFM -> OOK -> desligado.
      if (view != View::Tune) setView(View::Tune);
      if (!radioOk) return;
      foxOn = false;
      setListen(listen == Listen::Off      ? Listen::Fm
                : listen == Listen::Fm     ? Listen::FmWide
                : listen == Listen::FmWide ? Listen::Ook
                                           : Listen::Off);
      draw();
      break;
    case 'm':
      filterMode = (filterMode + 1) % 3;
      if (view == View::Tune) drawTuneValues();
      break;
    case '-':
    case '=':
    case '+': {
      int volume = listenVolume + (key == '-' ? -35 : 35);
      listenVolume = static_cast<uint8_t>(volume < 10 ? 10 : volume > 255 ? 255 : volume);
#ifdef CPOS_CC1101_HARDWARE
      if (listen != Listen::Off) M5Cardputer.Speaker.setVolume(listenVolume);
#endif
      if (view == View::Tune) drawTuneValues();
      break;
    }
    case 's':
      squelchOn = !squelchOn;
      if (view == View::Tune) draw();
      break;
    case 'p': {
      if (strongestReady) cursorBin = strongestBin;
      draw();
      break;
    }
    default: break;
  }
}

void handleEnter() {
  if (!radioOk) {
    startRadio();
    draw();
    return;
  }
  if (amProbeShown) {
    runAmProbe();
    draw();
    return;
  }
  if (selectingListen) {
    if (listenSelection == 4) {
      if (listen != Listen::Off && !setListen(Listen::Off)) { draw(); return; }
      foxOn = false;
      selectingListen = false;
      amProbeShown = true;
      runAmProbe();
      draw();
      return;
    }
    selectingListen = false;
    foxOn = false;
    setListen(static_cast<Listen>(listenSelection));
    draw();
    return;
  }
  if (scanInput) {
    const char* separator = std::strpbrk(inputText, ".,");
    const bool malformed = separator &&
        (std::strpbrk(separator + 1, ".,") || std::strlen(separator + 1) > 6);
    const uint32_t hz = malformed ? 0 : RadioChannels::parseMhz(inputText);
    const double mhz = hz / 1e6;
    if (!hz || !Cc1101::validFrequency(mhz)) {
      setChannelMessage("Frequencia invalida para CC1101.");
      draw();
      return;
    }
    size_t best = PRESET_COUNT;
    for (size_t i = 0; i < PRESET_COUNT; ++i) {
      const Preset& candidate = PRESETS[i];
      if (mhz >= candidate.startMhz && mhz <= candidate.endMhz &&
          (best == PRESET_COUNT || candidate.endMhz - candidate.startMhz <
                                       PRESETS[best].endMhz - PRESETS[best].startMhz)) best = i;
    }
    if (best == PRESET_COUNT) {
      setChannelMessage("Frequencia fora das faixas.");
      draw();
      return;
    }
    preset = best;
    centerZoom(mhz);
    if (!applyBandwidth()) return;
    scanInput = false;
    channelMessage[0] = '\0';
    resetSweep();
    draw();
    return;
  }
  if (view == View::Capture) return;
  if (view == View::Channels) {
    if (inputOn) inputEnter();
    else tuneChannel(channelSel);
    return;
  }
  if (view == View::Tune) {
    setView(fromChannels ? View::Channels : View::Spectrum);
  } else {
    tuneMhz = binFrequency(current(), cursorBin);
    setView(View::Tune);
  }
}

bool handleBack() {
  if (amProbeShown) {
    amProbeShown = false;
    draw();
    return true;
  }
  if (selectingListen) {
    selectingListen = false;
    draw();
    return true;
  }
  if (view == View::Capture) {
    if (capturing) {
      if (stopCapture()) std::snprintf(captureMessage, sizeof(captureMessage), "Captura cancelada.");
      draw();
    } else {
      setView(View::Spectrum);
    }
    return true;
  }
  if (scanInput) {
    const size_t length = std::strlen(inputText);
    if (length > 0) inputText[length - 1] = '\0';
    else { scanInput = false; channelMessage[0] = '\0'; }
    draw();
    return true;
  }
  if (view == View::Channels && inputOn) {
    const size_t length = std::strlen(inputText);
    if (length > 0) {
      inputText[length - 1] = '\0';
    } else {
      inputOn = false;
      channelMessage[0] = '\0';
    }
    draw();
    return true;
  }
  if (view == View::Tune && fromChannels) {
    setView(View::Channels);
    return true;
  }
  return false;
}

bool wantsTextInput() { return scanInput || (view == View::Channels && inputOn); }

uint16_t currentAntenna() { return ANTENNAS[antenna]; }

}  // namespace SubGhz
}  // namespace CardputerOS
