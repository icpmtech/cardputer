// Testa as contas do controlador CC1101 (registos, RSSI, comutador de
// antena) e a app Sub-GHz com o CAP simulado: varrimento, pico, vistas e a
// mensagem quando o CAP nao responde.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../CardputerOS/Cc1101.h"
#include "../../CardputerOS/SubGhz.h"
#include "M5Cardputer.h"

using namespace CardputerOS;

namespace {
bool screenHas(const char* fragment) {
  for (const auto& op : M5Cardputer.Display.ops) {
    if (op.kind == TestDisplay::DrawOp::Text && op.text.find(fragment) != std::string::npos) return true;
  }
  return false;
}
}  // namespace

int main() {
  // Palavras FREQ2..0 com cristal de 26 MHz (valores de referencia do CC1101).
  assert(Cc1101::frequencyWord(433.92) == 0x10B071);
  assert(Cc1101::frequencyWord(315.0) == 0x0C1D8A);
  assert(Cc1101::frequencyWord(868.35) == 0x2165E8);
  assert(Cc1101::frequencyWord(915.0) == 0x23313B);
  for (double mhz : {300.0, 433.92, 868.35, 928.0}) {
    assert(std::fabs(Cc1101::frequencyFromWord(Cc1101::frequencyWord(mhz)) - mhz) < 0.0004);
  }
  assert(Cc1101::validFrequency(433.92) && Cc1101::validFrequency(300.0) &&
         Cc1101::validFrequency(928.0));
  assert(!Cc1101::validFrequency(350.0) && !Cc1101::validFrequency(500.0) &&
         !Cc1101::validFrequency(950.0));

  // RSSI: complemento para dois, 0,5 dB, desvio de 74 dB (datasheet 17.3).
  assert(Cc1101::rssiDbm(0x00) == -74.0);
  assert(Cc1101::rssiDbm(0x80) == -138.0);
  assert(Cc1101::rssiDbm(0xD0) == -98.0);
  assert(Cc1101::rssiDbm(0x40) == -42.0);

  // Comutador de antena: tabela oficial do Cap CC1101.
  bool sw0 = false, sw1 = false;
  Cc1101::antennaSwitch(315.0, sw0, sw1);
  assert(!sw0 && sw1);
  Cc1101::antennaSwitch(433.92, sw0, sw1);
  assert(sw0 && !sw1);
  Cc1101::antennaSwitch(868.35, sw0, sw1);
  assert(sw0 && sw1);
  Cc1101::antennaSwitch(915.0, sw0, sw1);
  assert(sw0 && sw1);
  assert(Cc1101::gdo2Config(false) == 0x2F && Cc1101::gdo2Config(true) == 0x6F);

  // Larguras de banda: BW = 26 MHz / (8 * (4 + M) * 2^E).
  for (const auto& bw : Cc1101::BANDWIDTHS) {
    const double khz = 26000.0 / (8.0 * (4 + bw.mantissa) * (1 << bw.exponent));
    assert(std::fabs(khz - bw.khz) < 1.0);
  }
  assert(Cc1101::mdmcfg4(3) == 0x57);  // 325 kHz: E=1 M=1

  // Pontos do varrimento e cores da cascata.
  assert(SubGhz::binFrequency(SubGhz::PRESETS[0], 0) == 863.0);
  assert(SubGhz::binFrequency(SubGhz::PRESETS[0], SubGhz::BINS - 1) == 870.0);
  for (const auto& preset : SubGhz::PRESETS) {
    assert(Cc1101::validFrequency(preset.startMhz) && Cc1101::validFrequency(preset.endMhz));
    // Cada faixa cabe inteira numa so antena do kit.
    assert(SubGhz::antennaFor(preset.startMhz) == preset.antenna);
    assert(SubGhz::antennaFor(preset.endMhz) == preset.antenna);
  }
  // Antenas: 868 (e 915), 433 e 315; cima/baixo so percorre as da antena ligada.
  assert(SubGhz::antennaFor(915.0) == 868 && SubGhz::antennaFor(433.92) == 433 &&
         SubGhz::antennaFor(315.0) == 315);
  size_t index = 0;
  for (int i = 0; i < 10; ++i) {
    index = SubGhz::nextPreset(index, 433, 1);
    assert(SubGhz::PRESETS[index].antenna == 433);
  }
  assert(SubGhz::PRESETS[SubGhz::nextPreset(0, 315, -1)].antenna == 315);
  assert(SubGhz::heatColor(-120) != SubGhz::heatColor(-30));
  assert((SubGhz::heatColor(-30) >> 11) == 31);   // forte: vermelho
  assert((SubGhz::heatColor(-110) & 0x1F) > 0);   // fraco: azul

  // App com o CAP simulado: o pico de 433,92 MHz aparece.
  SubGhz::open();
  SubGhz::update();
  SubGhz::handleKey('p');
  assert(screenHas("SUB-GHZ | ESPECTRO"));
  assert(screenHas("Ant868"));
  assert(screenHas("> 868.3"));  // sensor simulado a 868,35 MHz
  // Antena de 433: a app salta para a faixa de 433 e encontra o comando.
  SubGhz::handleKey('a');
  SubGhz::update();
  SubGhz::handleKey('p');
  assert(screenHas("Ant433"));
  assert(screenHas("> 433.9"));
  SubGhz::handleKey('v');
  assert(screenHas("SUB-GHZ | CASCATA"));
  SubGhz::handleKey('v');
  assert(screenHas("SUB-GHZ | SINTONIA"));
  assert(screenHas("433.9"));
  assert(!screenHas("RSSI -120"));  // ja mediu ao abrir
  assert(screenHas("passo 100k"));
  // Ouvir: FM -> AM -> desligado; o desmodulador do CC1101 acompanha.
  SubGhz::handleKey('o');
  assert(Cc1101::demod() == Cc1101::Demod::Fm);
  assert(screenHas("FM"));
  SubGhz::update();
  SubGhz::handleKey('s');  // squelch desligado
  assert(screenHas("FM sq-"));
  SubGhz::handleKey('s');
  SubGhz::handleKey('o');
  assert(Cc1101::demod() == Cc1101::Demod::Ook);
  assert(screenHas("AM"));
  SubGhz::handleKey('o');
  assert(!screenHas("AM ") && !screenHas("FM "));
  // Passos LPD433: 25 e 12,5 kHz.
  SubGhz::handleDirection(Direction::Down);
  assert(screenHas("passo 25k"));
  SubGhz::handleDirection(Direction::Down);
  assert(screenHas("passo 12.5k"));
  SubGhz::handleDirection(Direction::Up);
  SubGhz::handleDirection(Direction::Up);
  // Caca a raposa: sem bip perto do ruido; mais rapido e agudo com sinal.
  assert(SubGhz::foxInterval(0.0f) == 0 && SubGhz::foxTone(2.0f) == 0);
  assert(SubGhz::foxInterval(3.5f) > 900);
  assert(SubGhz::foxInterval(20.0f) < SubGhz::foxInterval(10.0f));
  assert(SubGhz::foxInterval(60.0f) == 60);
  assert(SubGhz::foxTone(40.0f) == 2000 && SubGhz::foxTone(3.5f) < 700);
  SubGhz::handleKey('c');
  assert(screenHas("dB"));
  const int tonesBefore = M5Cardputer.Speaker.tones;
  for (int i = 0; i < 40; ++i) SubGhz::update();
  (void)tonesBefore;
  SubGhz::handleKey('c');
  // Sair da Sintonia com o Ouvir ligado desliga-o.
  SubGhz::handleKey('o');
  SubGhz::handleKey('v');
  assert(Cc1101::demod() == Cc1101::Demod::Ook);
  SubGhz::handleKey('v');
  SubGhz::handleKey('v');
  SubGhz::close();

  // Sem CAP: explica e nao rebenta.
  Cc1101::simulateMissing(true);
  SubGhz::open();
  assert(screenHas("CAP CC1101 nao responde."));
  SubGhz::update();
  SubGhz::handleKey('v');
  SubGhz::close();
  Cc1101::simulateMissing(false);

  std::puts("PASS: Sub-GHz (CC1101: registos, RSSI, antena, larguras; espectro, cascata, sintonia, ouvir FM/AM, sem CAP)");
  return 0;
}
