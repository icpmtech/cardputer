#include "Cc1101.h"

#include <cmath>
#include <cstdio>

#include <Arduino.h>
#ifdef CPOS_CC1101_HARDWARE
#include <RadioLib.h>
#include <SPI.h>
#include "Cc1101Wake.h"
#include "SdBus.h"
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshtasticApp.h"
#endif
#endif

namespace CardputerOS {
namespace Cc1101 {

// --- Contas puras ----------------------------------------------------------

bool validFrequency(double mhz) {
  for (const auto& range : CHIP_RANGES) {
    if (mhz >= range.startMhz && mhz <= range.endMhz) return true;
  }
  return false;
}

uint32_t frequencyWord(double mhz) {
  return static_cast<uint32_t>(std::lround(mhz * 65536.0 / CRYSTAL_MHZ)) & 0xFFFFFF;
}

double frequencyFromWord(uint32_t word) { return word * CRYSTAL_MHZ / 65536.0; }

double rssiDbm(uint8_t raw) {
  const int value = raw >= 128 ? static_cast<int>(raw) - 256 : raw;
  return value / 2.0 - 74.0;
}

void antennaSwitch(double mhz, bool& sw0, bool& sw1) {
  if (mhz < 360.0) {  // 315 MHz
    sw0 = false;
    sw1 = true;
  } else if (mhz < 600.0) {  // 433 MHz
    sw0 = true;
    sw1 = false;
  } else {  // 868/915 MHz
    sw0 = true;
    sw1 = true;
  }
}

uint8_t gdo2Config(bool high) {
  constexpr uint8_t HW_TO_0 = 0x2F;
  constexpr uint8_t INVERT = 0x40;
  return high ? (HW_TO_0 | INVERT) : HW_TO_0;
}

uint8_t mdmcfg4(size_t index) {
  if (index >= BANDWIDTH_COUNT) index = BANDWIDTH_COUNT - 1;
  // Nibble baixo: expoente da taxa de dados (irrelevante para medir RSSI).
  return static_cast<uint8_t>(BANDWIDTHS[index].exponent << 6 |
                              BANDWIDTHS[index].mantissa << 4 | 0x07);
}

namespace {

bool chipReady = false;
uint8_t version = 0;
size_t bandwidth = 3;  // 325 kHz: bom para ver o espectro
double tunedMhz = 433.92;
Demod demodMode = Demod::Ook;
int16_t errorCode = 0;

#ifdef CPOS_CC1101_HARDWARE
constexpr int PIN_CS = 5;
constexpr int PIN_GDO0 = 15;
constexpr int PIN_RF_SW0 = 13;
constexpr int PIN_NFC_CS = 6;

// RadioLib (o mesmo do exemplo oficial da M5Stack), no barramento do microSD.
Module* radioModule = nullptr;
ArduinoHal* radioHal = nullptr;
CC1101* radio = nullptr;

// Com Meshtastic, o SPI e do core (microSD e radio): usa o mesmo trinco.
struct BusGuard {
#ifndef CARDPUTER_OS_NO_MESH
  BusGuard() { MeshtasticApp::lockBus(); }
  ~BusGuard() { MeshtasticApp::unlockBus(); }
#else
  BusGuard() {}  // sem Meshtastic, o barramento e so do OS
#endif
};

bool checkRadio(int16_t state) {
  errorCode = state;
  return state == RADIOLIB_ERR_NONE;
}

bool setAntenna(double mhz) {
  bool sw0 = false, sw1 = false;
  antennaSwitch(mhz, sw0, sw1);
  digitalWrite(PIN_RF_SW0, sw0 ? HIGH : LOW);
  return checkRadio(radio->setDIOMapping(2, gdo2Config(sw1)));
}
#else
bool missing = false;
bool failDemod = false;
uint32_t noiseState = 12345;

double noise() {
  noiseState = noiseState * 1103515245u + 12345u;
  return ((noiseState >> 16) & 0xFF) / 255.0;
}

// Sinais de teste do emulador: um comando a 433,92 MHz, um sensor a
// 868,35 MHz e um portao a 315 MHz que so emite parte do tempo.
double simulatedRssi(double mhz) {
  const double halfBandwidth = BANDWIDTHS[bandwidth].khz / 2000.0;
  auto peak = [&](double center, double level, double width) {
    const double distance = std::fabs(mhz - center);
    const double spread = width + halfBandwidth;
    return distance > spread * 4 ? -200.0 : level - 30.0 * (distance / spread) * (distance / spread);
  };
  double level = -102.0 + noise() * 6.0;
  level = std::fmax(level, peak(433.92, -42.0, 0.05));
  level = std::fmax(level, peak(868.35, -61.0, 0.08));
  if ((millis() / 500) % 2 == 0) level = std::fmax(level, peak(315.00, -70.0, 0.04));
  return level;
}
#endif

}  // namespace

bool begin(char* error, size_t capacity) {
  chipReady = false;
  version = 0;
  errorCode = 0;
#ifdef CPOS_CC1101_HARDWARE
  // O barramento e o do microSD (SdBus::begin no arranque). CS do CC1101 e
  // do NFC do mesmo CAP em alto, para nenhum ocupar o MISO.
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_NFC_CS, OUTPUT);
  digitalWrite(PIN_NFC_CS, HIGH);
  pinMode(PIN_RF_SW0, OUTPUT);
  {
  // O spiLock nao e recursivo: solta-o antes do tune() no fim, que o volta
  // a pedir (senao o aparelho bloqueia com o Meshtastic).
  BusGuard guard;
  // Depois de SPWD o cristal precisa de arrancar com CS baixo antes de SPI.
  if (!detail::wake(SdBus::bus())) {
    errorCode = RADIOLIB_ERR_SPI_CMD_TIMEOUT;
    std::snprintf(error, capacity, "CC1101: SPI sem resposta.");
    return false;
  }
  if (!radio) {
    radioHal = new ArduinoHal(SdBus::bus(), SPISettings(4000000, MSBFIRST, SPI_MODE0));
    radioModule = new Module(radioHal, PIN_CS, PIN_GDO0, RADIOLIB_NC, RADIOLIB_NC);
    radio = new CC1101(radioModule);
  }
  // Valores do exemplo oficial; a potencia nao interessa (nunca transmite).
  const int16_t state = radio->begin(static_cast<float>(tunedMhz), 2.4f, 25.4f,
                                     BANDWIDTHS[bandwidth].khz, 10, 16);
  errorCode = state;
  if (state != RADIOLIB_ERR_NONE) {
    if (state == RADIOLIB_ERR_CHIP_NOT_FOUND) {
      std::snprintf(error, capacity, "CAP CC1101 nao responde.");
    } else {
      std::snprintf(error, capacity, "CC1101: erro RadioLib %d.", state);
    }
    return false;
  }
  version = 0x14;
  // OOK sem pacotes: so interessa a potencia do sinal.
  if (!checkRadio(radio->setOOK(true))) {
    std::snprintf(error, capacity, "CC1101: erro RadioLib %d.", errorCode);
    return false;
  }
  }
#else
  if (missing) {
    std::snprintf(error, capacity, "CAP CC1101 nao responde.");
    return false;
  }
  version = 0x14;
#endif
  chipReady = true;
  if (!tune(tunedMhz)) {
    chipReady = false;
    std::snprintf(error, capacity, "CC1101: erro RadioLib %d.", errorCode);
    return false;
  }
  demodMode = Demod::Ook;
  return true;
}

void end() {
#ifdef CPOS_CC1101_HARDWARE
  if (chipReady && radio) {
    BusGuard guard;
    radio->standby();
    // GDO0 (G15) em alta impedancia: sem dados nem relogio no pino.
    radio->setDIOMapping(0, 0x2E);
    radio->sleep();  // ~0,2 uA ate a proxima vez
  }
  // Devolve a memoria do RadioLib (o begin() volta a criar os objetos).
  delete radio;
  radio = nullptr;
  delete radioModule;
  radioModule = nullptr;
  delete radioHal;
  radioHal = nullptr;
  pinMode(PIN_RF_SW0, INPUT);
#endif
  chipReady = false;
}

bool ready() { return chipReady; }
uint8_t chipVersion() { return version; }
int16_t lastError() { return errorCode; }

bool setBandwidth(size_t index) {
  if (index >= BANDWIDTH_COUNT) return false;
  if (!chipReady) return false;
#ifdef CPOS_CC1101_HARDWARE
  {
    BusGuard guard;
    if (!checkRadio(radio->standby()) ||
        !checkRadio(radio->setRxBandwidth(BANDWIDTHS[index].khz))) return false;
  }
#endif
  bandwidth = index;
  return tune(tunedMhz);
}

bool setDemod(Demod mode) {
  if (!chipReady) return false;
#ifdef CPOS_CC1101_HARDWARE
  {
    BusGuard guard;
    if (!checkRadio(radio->standby()) || !checkRadio(radio->setBitRate(38.4f))) return false;
    if (mode == Demod::Fm || mode == Demod::FmWide) {
      const bool wide = mode == Demod::FmWide;
      if (!checkRadio(radio->setOOK(false)) ||
          !checkRadio(radio->setFrequencyDeviation(wide ? 5.0f : 2.5f)) ||
          !checkRadio(radio->setRxBandwidth(wide ? 102.0f : 58.0f))) return false;
    } else {
      if (!checkRadio(radio->setOOK(true)) ||
          !checkRadio(radio->setRxBandwidth(static_cast<float>(BANDWIDTHS[bandwidth].khz)))) return false;
    }
  }
#else
  if (failDemod) { errorCode = -16; return false; }
#endif
  if (!tune(tunedMhz)) return false;
  demodMode = mode;
  return true;
}

Demod demod() { return demodMode; }

bool tune(double mhz) {
  if (!validFrequency(mhz)) return false;
  if (!chipReady) return false;
#ifdef CPOS_CC1101_HARDWARE
  BusGuard guard;
  if (!checkRadio(radio->setFrequency(static_cast<float>(mhz))) || !setAntenna(mhz)) return false;
  // Modo direto: o CC1101 fica em RX e o registo RSSI e lido a pedido. A
  // calibracao IDLE->RX demora ~0,8 ms e o RSSI precisa de mais um pouco.
  // Assincrono: so mexe no GDO0. O sincrono reescreve o IOCFG2, que e o GDO2
  // do comutador de antena (RF_SW1).
  if (!checkRadio(radio->receiveDirectAsync())) return false;
  delayMicroseconds(1100);
#endif
  tunedMhz = mhz;
  return true;
}

double readRssi() {
  if (!chipReady) return -120.0;
#ifdef CPOS_CC1101_HARDWARE
  BusGuard guard;
  // RadioLib 7.6.0 trunca meios dB em modo direto; preserva o valor bruto.
  return rssiDbm(radioModule->SPIreadRegister(RADIOLIB_CC1101_REG_RSSI |
                                              RADIOLIB_CC1101_CMD_ACCESS_STATUS_REG));
#else
  return simulatedRssi(tunedMhz);
#endif
}

#ifndef CPOS_CC1101_HARDWARE
void simulateMissing(bool value) { missing = value; }
void simulateDemodFailure(bool value) { failDemod = value; }
#endif

}  // namespace Cc1101
}  // namespace CardputerOS
