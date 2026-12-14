#include "SubGhz.h"

#include "Cc1101.h"
#include "RadioChannels.h"
#include "SdBus.h"
#include "Ui.h"
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshtasticApp.h"
#endif

#include <M5Cardputer.h>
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

enum class View : uint8_t { Spectrum, Waterfall, Tune, Channels };

View view = View::Spectrum;
size_t preset = 0;
size_t cursorBin = BINS / 2;
size_t bandwidth = 3;
size_t antenna = 0;  // indice em ANTENNAS: comeca na de 868 MHz
bool radioOk = false;
char radioError[48] = {};

float level[BINS];
float peak[BINS];
size_t sweepBin = 0;
uint32_t sweeps = 0;

// Cascata: um byte por ponto (dBm + 128), PLOT_HEIGHT linhas, so enquanto a
// app esta aberta (~8 KB do heap).
uint8_t* waterfall = nullptr;
size_t waterfallRow = 0;  // proxima linha a escrever

// Sintonia.
double tuneMhz = 433.92;
// 12,5 e 25 kHz: os canais LPD433 (433,075 + n x 25 kHz).
const double STEPS_KHZ[] = {10, 12.5, 25, 100, 1000, 10000};
size_t stepIndex = 3;

// Ouvir (so na Sintonia): o desmodulador do CC1101 sai no GDO0 e toca no
// altifalante. Squelch: cala o chiado quando o RSSI esta perto do ruido.
// Modos de audio: FM estreito (12,5 kHz), FM largo (25 kHz) e AM.
enum class Listen : uint8_t { Off, Fm, FmWide, Am };
// Filtro do audio (passa-baixo): suave corta mais chiado, cru e o bit puro.
constexpr int FILTER_DIVISORS[] = {8, 4, 1};
const char* const FILTER_NAMES[] = {"suave", "normal", "cru"};
int filterMode = 1;
uint8_t listenVolume = 220;
Listen listen = Listen::Off;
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
int inputStep = 0;
char inputText[24] = {};
uint32_t inputHz = 0;
char channelMessage[40] = {};
void drawChannels();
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
// Volume ao ouvir (o da interface, Sound.cpp, e 72): mais alto na coluna.
constexpr uint8_t UI_VOLUME = 72;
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

void start() {
  if (timer) return;
  ring = static_cast<volatile uint8_t*>(std::calloc(RING, 1));
  out = static_cast<int8_t*>(std::calloc(3 * CHUNK, 1));
  if (!ring || !out) {
    std::free(const_cast<uint8_t*>(ring));
    std::free(out);
    ring = nullptr;
    out = nullptr;
    return;
  }
  head = 0;
  tail = 0;
  smooth = 0;
  timer = timerBegin(3, 80, true);  // 80 MHz / 80 = 1 us por tique
  timerAttachInterrupt(timer, &sample, false);
  timerAlarmWrite(timer, 1000000 / RATE, true);
  timerAlarmEnable(timer);
  M5Cardputer.Speaker.setVolume(listenVolume);
}

void stop() {
  if (!timer) return;
  timerAlarmDisable(timer);
  timerDetachInterrupt(timer);
  timerEnd(timer);
  timer = nullptr;
  M5Cardputer.Speaker.stop(CHANNEL);
  M5Cardputer.Speaker.setVolume(UI_VOLUME);
  std::free(const_cast<uint8_t*>(ring));
  std::free(out);
  ring = nullptr;
  out = nullptr;
}

void pump(bool open) {
  if (!timer) return;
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
    M5Cardputer.Speaker.playRaw(buffer, CHUNK, RATE, false, 1, CHANNEL);
  }
}
}  // namespace Audio
#endif

void setListen(Listen next) {
  listen = next;
  squelchOpen = false;
#ifdef CPOS_CC1101_HARDWARE
  if (next == Listen::Off) Audio::stop();
#endif
  Cc1101::setDemod(next == Listen::Fm       ? Cc1101::Demod::Fm
                   : next == Listen::FmWide ? Cc1101::Demod::FmWide
                                            : Cc1101::Demod::Ook);
#ifdef CPOS_CC1101_HARDWARE
  if (next != Listen::Off) Audio::start();
#endif
}
float history[BINS];
size_t historyHead = 0;
float noiseFloor = -100.0f;
bool aboveThreshold = false;
uint32_t bursts = 0;
uint32_t lastTuneDraw = 0;
float tuneLevel = -120.0f;

const Preset& current() { return PRESETS[preset]; }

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
    peak[i] = static_cast<float>(DB_MIN);
  }
  sweepBin = 0;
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
  std::snprintf(line, sizeof(line), "> %.3f MHz %4.0f dBm pico %4.0f    ", mhz,
                level[cursorBin], peak[cursorBin]);
  text(3, CURSOR_Y, WHITE, UI_BACKGROUND, line);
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
                     : listen == Listen::Am     ? "AM"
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
  if (listen != Listen::Off) {
    // A ouvir: volume (- =) e filtro (m) em vez das rajadas.
    std::snprintf(line, sizeof(line), "Ruido %4.0f  Vol %3u%%  m %-6s   ", noiseFloor,
                  static_cast<unsigned>(listenVolume * 100 / 255), FILTER_NAMES[filterMode]);
  } else {
    std::snprintf(line, sizeof(line), "Ruido %4.0f dBm  Rajadas %lu  BW%uk   ", noiseFloor,
                  static_cast<unsigned long>(bursts), Cc1101::BANDWIDTHS[bandwidth].khz);
  }
  text(3, AXIS_Y, UI_SUBTEXT, UI_BACKGROUND, line);
}

void draw() {
  const char* footers[] = {"^v banda a antena v vista p pico",
                           "^v banda a antena v vista p pico",
                           fromChannels ? "^v canal <> freq g guardar s sq"
                                        : "<> freq ^v passo o ouvir c caca",
                           inputOn ? "ENTER seguinte  DEL apagar"
                                   : "ENTER ouvir a juntar d apagar s scan"};
  const char* titles[] = {"SUB-GHZ | ESPECTRO", "SUB-GHZ | CASCATA", "SUB-GHZ | SINTONIA",
                          "SUB-GHZ | CANAIS"};
  const size_t index = static_cast<size_t>(view);
  Ui::frame(titles[index], footers[index]);
  if (!radioOk) {
    text(3, 24, UI_NEGATIVE, UI_BACKGROUND, radioError);
    text(3, 40, UI_TEXT, UI_BACKGROUND, "Ligue o Cap CC1101 com o aparelho");
    text(3, 50, UI_TEXT, UI_BACKGROUND, "desligado e escolha a antena da");
    text(3, 60, UI_TEXT, UI_BACKGROUND, "banda (315, 433 ou 868/915 MHz).");
    text(3, 76, UI_SUBTEXT, UI_BACKGROUND, "ENTER tenta de novo. So rececao.");
    return;
  }
  char line[48];
  if (view == View::Channels) {
    drawChannels();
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
  if (current().antenna != ANTENNAS[antenna]) {
    std::snprintf(line, sizeof(line), "%s: use a antena de %u MHz (a)", current().name,
                  current().antenna);
    text(3, INFO_Y, YELLOW, UI_BACKGROUND, line);
  } else {
    std::snprintf(line, sizeof(line), "%s %.1f-%.1f BW%uk Ant%u", current().name,
                  current().startMhz, current().endMhz, Cc1101::BANDWIDTHS[bandwidth].khz,
                  ANTENNAS[antenna]);
    text(3, INFO_Y, UI_SUBTEXT, UI_BACKGROUND, line);
  }
  drawCursorLine();
  if (view == View::Spectrum) {
    for (size_t bin = 0; bin < BINS; ++bin) drawColumn(bin);
  } else {
    drawWaterfall();
  }
  drawAxis();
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
  if (radioOk) Cc1101::setBandwidth(bandwidth);
}

void setView(View next) {
  if (next != View::Tune && listen != Listen::Off) setListen(Listen::Off);
  if (next != View::Tune) foxOn = false;
  if (next != View::Tune) fromChannels = false;
  if (next != View::Channels) scanning = false;
  view = next;
  if (view == View::Tune) {
    Cc1101::tune(tuneMhz);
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
  tuneMhz = std::round(next * 1000.0) / 1000.0;
  Cc1101::tune(tuneMhz);
  draw();
}

// Mede uma frequencia do varrimento.
void sweepOne() {
  Cc1101::tune(binFrequency(current(), sweepBin));
  const float value = static_cast<float>(Cc1101::readRssi());
  level[sweepBin] = value;
  if (value > peak[sweepBin]) peak[sweepBin] = value;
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
  if (SdBus::mount(false) && SD.exists(RadioChannels::PATH)) {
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
    Cc1101::tune(tuneMhz);
    noiseFloor = -100.0f;
  }
  if (listen != Listen::Fm) setListen(Listen::Fm);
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
    if (Cc1101::validFrequency(mhz) && Cc1101::tune(mhz)) {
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
  Cc1101::tune(tuneMhz);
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

void open() {
  view = View::Spectrum;
  if (!waterfall) waterfall = static_cast<uint8_t*>(std::calloc(BINS * PLOT_HEIGHT, 1));
  resetSweep();
  fromChannels = false;
  inputOn = false;
  scanning = false;
  deleteArmed = false;
  loadChannels();  // antes do radio: o microSD partilha o barramento SPI
  startRadio();
  draw();
}

void close() {
  if (listen != Listen::Off) setListen(Listen::Off);
  foxOn = false;
  fromChannels = false;
  inputOn = false;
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
  if (!radioOk) return;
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
      Audio::pump(squelchOpen || !squelchOn);
#endif
    }
    if (static_cast<uint32_t>(millis() - lastTuneDraw) >= 100) {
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
  } while (static_cast<uint32_t>(millis() - start) < 25);
#else
  for (size_t i = 0; i < BINS; ++i) sweepOne();
#endif
}

void handleDirection(Direction direction) {
  if (!radioOk) return;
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
    if (direction == Direction::Left && cursorBin > 0) --cursorBin;
    if (direction == Direction::Right && cursorBin + 1 < BINS) ++cursorBin;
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
  preset = nextPreset(preset, ANTENNAS[antenna], direction == Direction::Down ? 1 : -1);
  resetSweep();
  draw();
}

void handleKey(char key) {
  if (!radioOk) return;
  if (view == View::Channels && inputOn) {
    inputKey(key);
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
    case 'b':
      bandwidth = (bandwidth + 1) % Cc1101::BANDWIDTH_COUNT;
      Cc1101::setBandwidth(bandwidth);
      resetSweep();
      draw();
      break;
    case 'a':
      // Troca de antena: salta para a primeira faixa dela.
      antenna = (antenna + 1) % ANTENNA_COUNT;
      if (current().antenna != ANTENNAS[antenna]) {
        preset = nextPreset(preset, ANTENNAS[antenna], 1);
      }
      if (view == View::Tune && antennaFor(tuneMhz) != ANTENNAS[antenna]) {
        tuneMhz = (PRESETS[preset].startMhz + PRESETS[preset].endMhz) / 2;
        Cc1101::tune(tuneMhz);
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
      if (listen != Listen::Off) setListen(Listen::Off);
      foxOn = !foxOn;
      draw();
      break;
    case 'o':
      // Ouvir: desligado -> FM -> AM -> desligado (so na Sintonia).
      if (view != View::Tune) setView(View::Tune);
      foxOn = false;
      setListen(listen == Listen::Off      ? Listen::Fm
                : listen == Listen::Fm     ? Listen::FmWide
                : listen == Listen::FmWide ? Listen::Am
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
      size_t best = 0;
      for (size_t i = 1; i < BINS; ++i) if (peak[i] > peak[best]) best = i;
      cursorBin = best;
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
  if (view == View::Channels) {
    if (inputOn) inputEnter();
    else tuneChannel(channelSel);
    return;
  }
  if (view == View::Tune) {
    setView(fromChannels ? View::Channels : View::Spectrum);
  } else {
    tuneMhz = std::round(binFrequency(current(), cursorBin) * 1000.0) / 1000.0;
    setView(View::Tune);
  }
}

bool handleBack() {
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

bool wantsTextInput() { return view == View::Channels && inputOn; }

uint16_t currentAntenna() { return ANTENNAS[antenna]; }

}  // namespace SubGhz
}  // namespace CardputerOS
