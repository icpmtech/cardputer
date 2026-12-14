#pragma once
#include <cstddef>
#include <cstdint>

// Controlador minimo do CC1101 do Cap CC1101 (M5Stack), so para RECEBER:
// mede a potencia do sinal (RSSI) numa frequencia. Nunca transmite.
//
// Ligacoes no Cardputer ADV (docs.m5stack.com/en/cap/Cap_CC1101):
//   SPI SCK G40, MOSI G14, MISO G39 (o mesmo barramento do microSD)
//   CS G5, GDO0 G15, RF_SW0 G13; RF_SW1 vem do pino GDO2 do proprio CC1101.
//   O chip NFC (ST25R3916) do mesmo CAP usa CS G6: fica em HIGH.
// Comutador de antena (tabela oficial):
//   315 MHz: SW0=0 SW1=1   433 MHz: SW0=1 SW1=0   868/915 MHz: SW0=1 SW1=1
// Hardware real so no ESP32 (o emulador tambem define ARDUINO).
#if defined(ARDUINO) && defined(ESP_PLATFORM)
#define CPOS_CC1101_HARDWARE 1
#endif

namespace CardputerOS {
namespace Cc1101 {

constexpr double CRYSTAL_MHZ = 26.0;  // o RadioLib do exemplo oficial assume 26 MHz

struct Range {
  const char* name;
  double startMhz;
  double endMhz;
};

// Faixas de frequencia que o CC1101 consegue sintetizar.
constexpr Range CHIP_RANGES[] = {
  {"300-348", 300.0, 348.0},
  {"387-464", 387.0, 464.0},
  {"779-928", 779.0, 928.0},
};

// Larguras de banda de rececao (MDMCFG4): BW = 26 MHz / (8 * (4 + M) * 2^E).
struct Bandwidth {
  uint16_t khz;
  uint8_t exponent;
  uint8_t mantissa;
};
constexpr Bandwidth BANDWIDTHS[] = {
  {58, 3, 3}, {102, 3, 0}, {203, 2, 0}, {325, 1, 1}, {812, 0, 0},
};
constexpr size_t BANDWIDTH_COUNT = sizeof(BANDWIDTHS) / sizeof(BANDWIDTHS[0]);

// --- Contas puras (testadas no PC) -----------------------------------------
bool validFrequency(double mhz);
// Palavra de 24 bits dos registos FREQ2..FREQ0: f * 2^16 / 26 MHz.
uint32_t frequencyWord(double mhz);
double frequencyFromWord(uint32_t word);
// Registo RSSI (complemento para dois, 0,5 dB por passo, desvio 74 dB).
double rssiDbm(uint8_t raw);
// Estado dos dois comutadores de antena para a frequencia.
void antennaSwitch(double mhz, bool& sw0, bool& sw1);
// Valor do IOCFG2 que poe GDO2 (RF_SW1) fixo em 0 ou 1.
uint8_t gdo2Config(bool high);
uint8_t mdmcfg4(size_t bandwidthIndex);

// --- Aparelho ----------------------------------------------------------------
// Deteta o chip (PARTNUM 0, VERSION 0x14/0x04) e configura rececao OOK.
// false + mensagem se o CAP nao responder.
bool begin(char* error, size_t errorCapacity);
void end();
bool ready();
uint8_t chipVersion();
bool setBandwidth(size_t index);
// Sintoniza e entra em rececao (calibra o sintetizador). false fora das faixas.
bool tune(double mhz);
// Potencia atual em dBm na frequencia sintonizada.
double readRssi();

// Desmodulador cujo sinal sai no GDO0 (G15), para ouvir: OOK/AM (comandos,
// sensores) ou FM estreito +-2,5 kHz com filtro de 58 kHz (walkie-talkies
// LPD433). So muda a rececao; o CC1101 nunca transmite.
// Fm: FM estreito (canais de 12,5 kHz: repetidores, PMR446);
// FmWide: FM largo (canais de 25 kHz); Ook: AM/OOK.
enum class Demod : uint8_t { Ook, Fm, FmWide };
bool setDemod(Demod mode);
Demod demod();

#ifndef CPOS_CC1101_HARDWARE
// So no PC: simula o CAP ausente.
void simulateMissing(bool missing);
#endif

}  // namespace Cc1101
}  // namespace CardputerOS
