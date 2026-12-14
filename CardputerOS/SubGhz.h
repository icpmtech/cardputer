#pragma once
#include <cstddef>
#include <cstdint>
#include "Navigation.h"

// App "Sub-GHz": analisador de espectro com o Cap CC1101 (so rececao).
// Vistas: Espectro (varrimento com pico), Cascata (historico em cores) e
// Sintonia (RSSI numa frequencia, ruido e rajadas).
namespace CardputerOS {
namespace SubGhz {

// As tres antenas do kit (RP-SMA): 868 (serve tambem 915), 433 e 315 MHz.
constexpr uint16_t ANTENNAS[] = {868, 433, 315};
constexpr size_t ANTENNA_COUNT = sizeof(ANTENNAS) / sizeof(ANTENNAS[0]);

struct Preset {
  const char* name;
  double startMhz;
  double endMhz;
  uint16_t antenna;  // antena do kit indicada para esta faixa
};
constexpr Preset PRESETS[] = {
  {"868", 863.0, 870.0, 868},     {"915", 902.0, 928.0, 868},
  {"779-928", 779.0, 928.0, 868}, {"433", 430.0, 440.0, 433},
  {"387-464", 387.0, 464.0, 433}, {"315", 310.0, 320.0, 315},
  {"300-348", 300.0, 348.0, 315},
};
constexpr size_t PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);
constexpr size_t BINS = 120;  // 2 px por ponto no ecra de 240 px

// Contas puras (testadas no PC).
double binFrequency(const Preset& preset, size_t bin);
// Cor RGB565 da cascata para um nivel em dBm (-110 azul ... -30 vermelho).
uint16_t heatColor(double dbm);
// Antena indicada para uma frequencia (868, 433 ou 315).
uint16_t antennaFor(double mhz);
// Proxima/anterior faixa que serve a antena ligada (dir +1/-1).
size_t nextPreset(size_t current, uint16_t antenna, int direction);

void open();
void close();
void update();
void handleDirection(Direction direction);
void handleKey(char key);
void handleEnter();
// BACKSPACE: apaga no campo de texto ou volta da Sintonia a lista de
// canais. false = sair da app.
bool handleBack();
// A juntar um canal: ; , . / sao texto (frequencia com ponto).
bool wantsTextInput();
// Antena que o utilizador indicou (tecla a): 868, 433 ou 315.
uint16_t currentAntenna();
// Caca a raposa: intervalo (ms) e tom (Hz) do bip para uma margem em dB
// acima do ruido. Margem <= 3 dB: 0 (sem bip).
uint32_t foxInterval(float marginDb);
uint16_t foxTone(float marginDb);

}  // namespace SubGhz
}  // namespace CardputerOS
