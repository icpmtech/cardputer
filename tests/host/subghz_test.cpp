// Testa as contas do controlador CC1101 (registos, RSSI, comutador de
// antena) e a app Sub-GHz com o CAP simulado: varrimento, pico, vistas e a
// mensagem quando o CAP nao responde.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../../CardputerOS/AmEnvelope.h"
#include "../../CardputerOS/Cc1101.h"
#include "../../CardputerOS/Cc1101Wake.h"
#include "../../CardputerOS/OokCapture.h"
#include "../../CardputerOS/RadioChannels.h"
#include "../../CardputerOS/SdBus.h"
#include "../../CardputerOS/SubGhz.h"
#include "SD.h"
#include "M5Cardputer.h"

using namespace CardputerOS;

namespace {
uint32_t wakeReadyAt;
int wakeRead(int pin) {
  assert(pin == BoardPins::SD_MISO);
  assert(testPinValues[BoardPins::LORA_CS] == LOW);
  assert(testPinValues[BoardPins::SD_CS] == HIGH);
  assert(SPI.inTransaction);
  return testMicrosNow >= wakeReadyAt ? LOW : HIGH;
}

bool screenHas(const char* fragment) {
  for (const auto& op : M5Cardputer.Display.ops) {
    if (op.kind == TestDisplay::DrawOp::Text && op.text.find(fragment) != std::string::npos) return true;
  }
  return false;
}
}  // namespace

int main() {
  // Detector de envelope: RSSI sintetico quantizado em passos de 0,5 dB.
  constexpr double sampleRate = 8000.0;
  constexpr double pi = 3.14159265358979323846;
  for (const double levelDbm : {-120.0, -80.0, -40.0}) {
    for (const double depth : {0.2, 0.6, 0.9}) {
      for (const double tone : {300.0, 1000.0, 3000.0}) {
        AmEnvelope::Detector detector;
        double cross = 0.0, expectedEnergy = 0.0, recoveredEnergy = 0.0;
        for (int i = 0; i < 16000; ++i) {
          const double signal = depth * std::sin(2.0 * pi * tone * i / sampleRate);
          const double dbm = std::round(2.0 * (levelDbm + 20.0 * std::log10(1.0 + signal))) / 2.0;
          const double recovered = detector.process(static_cast<float>(dbm));
          if (i >= 4000) {
            cross += signal * recovered;
            expectedEnergy += signal * signal;
            recoveredEnergy += recovered * recovered;
          }
        }
        assert(cross / std::sqrt(expectedEnergy * recoveredEnergy) > 0.98);
        assert(cross / expectedEnergy > 0.92 && cross / expectedEnergy < 1.08);
        detector.reset();
        assert(std::fabs(detector.process(static_cast<float>(levelDbm))) < 0.0001f);
        assert(std::fabs(detector.process(static_cast<float>(levelDbm))) < 0.0001f);
      }
    }
  }
  testPinValues[BoardPins::LORA_CS] = HIGH;
  SPI.transferHook = [](int value) {
    assert(SPI.inTransaction && value == 0xFF);
    assert(testPinValues[BoardPins::SD_CS] == HIGH);
    assert(testPinValues[BoardPins::LORA_CS] == HIGH);
  };
  const unsigned beforeWake = SPI.transferCount;
  testDigitalReadHook = wakeRead;
  testMicrosNow = 0;
  wakeReadyAt = 150;
  assert(Cc1101::detail::wake(SPI));
  assert(SPI.transferCount == beforeWake + 1);
  assert(testMicrosNow >= wakeReadyAt);
  assert(testPinValues[BoardPins::LORA_CS] == HIGH && !SPI.inTransaction);
  wakeReadyAt = testMicrosNow + 20000;
  assert(!Cc1101::detail::wake(SPI));
  assert(testPinValues[BoardPins::LORA_CS] == HIGH && !SPI.inTransaction);
  wakeReadyAt = testMicrosNow;
  assert(Cc1101::detail::wake(SPI));
  SPI.transferHook = nullptr;
  testDigitalReadHook = nullptr;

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
  assert(Cc1101::rssiDbm(0x01) == -73.5);
  assert(Cc1101::rssiDbm(0xFF) == -74.5);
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
  const int mountsBefore = SD.beginCalls;
  SubGhz::open();
  assert(SD.beginCalls == mountsBefore + 1);
  assert(screenHas("N --"));
  SubGhz::update();
  assert(!screenHas("N --"));
  assert(screenHas("P433.9"));
  SubGhz::handleKey('h');
  assert(screenHas("P --"));
  SubGhz::update();
  assert(screenHas("P433.9"));
  SubGhz::handleKey('p');
  assert(screenHas("SUB-GHZ | ESPECTRO"));
  // Antena de 433 por defeito: a faixa de 433 encontra o comando.
  assert(screenHas("Ant433"));
  assert(screenHas("> 433.9"));
  // Antena de 868 (433 -> 315 -> 868): a app salta para a faixa de 868.
  SubGhz::handleKey('a');
  SubGhz::handleKey('a');
  SubGhz::update();
  SubGhz::handleKey('p');
  assert(screenHas("Ant868"));
  assert(screenHas("> 868.3"));  // sensor simulado a 868,35 MHz
  // Volta a antena de 433.
  SubGhz::handleKey('a');
  SubGhz::update();
  SubGhz::handleKey('p');
  assert(screenHas("Ant433"));
  assert(screenHas("> 433.9"));
  // Zoom (z): janela de +-1 MHz e filtro de 58 kHz; outra vez volta a faixa.
  SubGhz::handleKey('z');
  SubGhz::update();
  assert(screenHas("zoom"));
  assert(screenHas("BW58k"));
  SubGhz::handleKey('z');
  SubGhz::update();
  assert(screenHas("BW325k"));
  SubGhz::handleKey('v');
  assert(screenHas("SUB-GHZ | CASCATA"));
  SubGhz::handleKey('v');
  assert(screenHas("SUB-GHZ | SINTONIA"));
  assert(screenHas("433.9"));
  assert(!screenHas("RSSI -120"));  // ja mediu ao abrir
  assert(screenHas("passo 100k"));
  const int tonesAtStart = M5Cardputer.Speaker.tones;
  SubGhz::handleKey('t');
  assert(M5Cardputer.Speaker.tones == tonesAtStart + 1);
  assert(M5Cardputer.Speaker.lastFrequency == 1000);
  assert(screenHas("Teste 1000Hz Vol 86%"));
  SubGhz::handleKey('-');
  SubGhz::handleKey('t');
  assert(M5Cardputer.Speaker.volume == 185);
  assert(screenHas("Teste 1000Hz Vol 72%"));
  M5Cardputer.Speaker.toneResult = false;
  SubGhz::handleKey('t');
  assert(screenHas("Erro: teste de som falhou."));
  M5Cardputer.Speaker.toneResult = true;
  SubGhz::handleKey('=');
  // Ouvir: NFM -> WFM -> OOK -> desligado.
  SubGhz::handleKey('o');
  assert(Cc1101::demod() == Cc1101::Demod::Fm);
  assert(screenHas("FM"));
  SubGhz::update();
  assert(screenHas("FM sq-"));  // squelch desligado por omissao: ouve-se logo
  SubGhz::handleKey('s');
  SubGhz::update();
  assert(!screenHas("FM sq-"));
  SubGhz::handleKey('s');
  // Modos de audio: filtro (m) e volume (- =) aparecem na linha de baixo.
  assert(screenHas("Vol  86%") && screenHas("m normal"));
  SubGhz::handleKey('m');
  assert(screenHas("m cru"));
  SubGhz::handleKey('m');
  assert(screenHas("m suave"));
  SubGhz::handleKey('-');
  assert(screenHas("Vol  72%"));
  SubGhz::handleKey('=');
  SubGhz::handleKey('o');  // FM largo (25 kHz)
  assert(Cc1101::demod() == Cc1101::Demod::FmWide);
  assert(screenHas("WFM"));
  SubGhz::handleKey('o');
  assert(Cc1101::demod() == Cc1101::Demod::Ook);
  assert(screenHas("OOK"));
  SubGhz::handleKey('o');
  assert(!screenHas("OOK ") && !screenHas("FM "));
  SubGhz::handleKey('j');
  assert(screenHas("> Desligado"));
  SubGhz::handleDirection(Direction::Up);
  assert(screenHas("> AM: teste RSSI (sem audio)"));
  SubGhz::handleEnter();
  assert(screenHas("AM | TESTE RSSI"));
  assert(screenHas("8kHz: 128/128"));
  assert(screenHas("Teste curto; nao prova audio AM."));
  assert(Cc1101::demod() == Cc1101::Demod::Ook);
  SubGhz::handleEnter();
  assert(screenHas("8kHz: 128/128"));
  assert(SubGhz::handleBack());
  SubGhz::handleKey('j');
  SubGhz::handleDirection(Direction::Down);
  assert(screenHas("> NFM digital"));
  SubGhz::handleEnter();
  assert(Cc1101::demod() == Cc1101::Demod::Fm);
  SubGhz::handleKey('j');
  assert(screenHas("> NFM digital"));
  assert(SubGhz::handleBack());
  SubGhz::handleKey('j');
  SubGhz::handleDirection(Direction::Up);
  SubGhz::handleEnter();
  assert(Cc1101::demod() == Cc1101::Demod::Ook);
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

  // Uma configuracao de radio falhada nunca aparece como escuta ativa.
  SubGhz::open();
  SubGhz::handleKey('v');
  SubGhz::handleKey('v');
  Cc1101::simulateDemodFailure(true);
  SubGhz::handleKey('o');
  assert(screenHas("CC1101: erro RadioLib -16."));
  assert(Cc1101::demod() == Cc1101::Demod::Ook);
  Cc1101::simulateDemodFailure(false);
  SubGhz::handleEnter();
  SubGhz::handleKey('o');
  assert(screenHas("NFM"));
  SubGhz::close();

  // Introducao de frequencia na cascata, passo do cursor e limites do radio.
  SubGhz::open();
  SubGhz::handleKey('v');
  SubGhz::handleKey('f');
  assert(SubGhz::wantsTextInput());
  for (char k : std::string("439.100")) SubGhz::handleKey(k);
  SubGhz::update();
  assert(screenHas("> 439.100_"));
  SubGhz::handleEnter();
  assert(!SubGhz::wantsTextInput());
  assert(screenHas("SUB-GHZ | CASCATA"));
  assert(screenHas("> 439.100 MHz"));
  assert(screenHas("BW58k"));
  SubGhz::handleKey('x');
  assert(screenHas("zoom x5"));
  SubGhz::handleDirection(Direction::Right);
  assert(screenHas("> 439.184 MHz"));
  SubGhz::handleDirection(Direction::Left);
  assert(screenHas("> 439.100 MHz"));
  SubGhz::handleEnter();
  assert(screenHas("439.100 MHz"));
  SubGhz::handleKey('v');
  SubGhz::handleKey('z');
  assert(screenHas("BW325k"));
  assert(screenHas("> 439.076 MHz"));

  SubGhz::handleKey('f');
  for (char k : std::string("439.1.1")) SubGhz::handleKey(k);
  SubGhz::handleEnter();
  assert(SubGhz::wantsTextInput());
  assert(screenHas("Frequencia invalida"));
  while (SubGhz::wantsTextInput()) assert(SubGhz::handleBack());
  SubGhz::handleKey('f');
  for (char k : std::string("928")) SubGhz::handleKey(k);
  SubGhz::handleEnter();
  assert(screenHas("> 928.000 MHz"));
  assert(screenHas("use a antena de 868 MHz"));
  SubGhz::handleDirection(Direction::Down);
  assert(screenHas("Ant433"));
  assert(screenHas("BW325k"));
  SubGhz::close();

  // Canais: texto, frequencias e lista base.
  {
    RadioChannels::Channel c{};
    assert(RadioChannels::parseMhz("439.425") == 439425000u);
    assert(RadioChannels::parseMhz("438,2375") == 438237500u);
    assert(RadioChannels::parseMhz("446.00625") == 446006250u);
    assert(RadioChannels::parseMhz("88") == 0 && RadioChannels::parseMhz("x") == 0);
    char mhz[16];
    RadioChannels::formatMhz(438237500u, mhz, sizeof(mhz));
    assert(std::strcmp(mhz, "438.2375") == 0);
    RadioChannels::formatMhz(446006250u, mhz, sizeof(mhz));
    assert(std::strcmp(mhz, "446.00625") == 0);
    assert(!RadioChannels::parseLine("# comentario", c));
    assert(!RadioChannels::parseLine("sem frequencia", c));
    assert(RadioChannels::parseLine("CQ0UPRT Gaia\t439.4250\tT123.0\r", c));
    assert(std::strcmp(c.name, "CQ0UPRT Gaia") == 0 && c.hz == 439425000u &&
           std::strcmp(c.note, "T123.0") == 0);
    char line[96];
    assert(RadioChannels::formatLine(c, line, sizeof(line)) > 0);
    assert(std::strcmp(line, "CQ0UPRT Gaia\t439.4250\tT123.0\n") == 0);
    RadioChannels::Channel list[RadioChannels::MAX_CHANNELS];
    const size_t count = RadioChannels::defaults(list, RadioChannels::MAX_CHANNELS);
    assert(count == 41);
    assert(std::strstr(list[0].name, "Gaia") && list[0].hz == 439425000u);
    assert(std::strstr(list[1].name, "Porto"));
    assert(list[count - 1].hz == 446193750u);  // PMR446 canal 16
    for (size_t i = 0; i < count; ++i) assert(Cc1101::validFrequency(list[i].hz / 1e6));
  }
  // Vista Canais: cria /radio/canais.tsv, varre, ouve canal a canal, junta e apaga.
  SD.present = true;
  if (!SD.files.count("/")) SD.add("/", true);
  testMillis += SdBus::SD_RETRY_BACKOFF_MS;
  SubGhz::open();
  SubGhz::handleKey('l');
  assert(screenHas("SUB-GHZ | CANAIS"));
  assert(screenHas("CQ0UPRT Gaia") && screenHas("439.4250"));
  assert(SD.exists(RadioChannels::PATH));
  SubGhz::handleKey('s');
  for (int i = 0; i < 60; ++i) SubGhz::update();
  assert(screenHas("Mais forte:"));
  SubGhz::handleDirection(Direction::Up);  // volta ao fim da lista? nao: anterior
  SubGhz::handleDirection(Direction::Left);
  SubGhz::handleDirection(Direction::Left);
  SubGhz::handleDirection(Direction::Left);
  SubGhz::handleDirection(Direction::Left);
  SubGhz::handleDirection(Direction::Left);
  SubGhz::handleDirection(Direction::Left);
  assert(screenHas(">CQ0UPRT Gaia"));
  SubGhz::handleEnter();  // ouvir
  assert(screenHas("SUB-GHZ | SINTONIA"));
  assert(screenHas("439.425 MHz"));
  assert(Cc1101::demod() == Cc1101::Demod::Fm);
  SubGhz::handleDirection(Direction::Down);  // canal seguinte
  assert(screenHas("438.700 MHz"));
  SubGhz::handleDirection(Direction::Up);
  assert(screenHas("439.425 MHz"));
  assert(SubGhz::handleBack());  // volta a lista e cala o altifalante
  assert(screenHas("SUB-GHZ | CANAIS"));
  assert(Cc1101::demod() == Cc1101::Demod::Ook);
  // Juntar 433,500 MHz com nome.
  SubGhz::handleKey('a');
  assert(SubGhz::wantsTextInput());
  for (char k : std::string("433.5")) SubGhz::handleKey(k);
  SubGhz::handleEnter();
  assert(screenHas("Frequencia 433.5000 MHz"));
  for (char k : std::string("simplex")) SubGhz::handleKey(k);
  assert(SubGhz::handleBack());  // apaga um caracter
  SubGhz::handleKey('x');
  SubGhz::handleEnter();
  assert(!SubGhz::wantsTextInput());
  assert(screenHas("Guardado em /radio/canais.tsv"));
  {
    File file = SD.open(RadioChannels::PATH, FILE_READ);
    std::string content;
    int ch;
    while ((ch = file.read()) >= 0) content += static_cast<char>(ch);
    assert(content.find("simplex\t433.5000\tjuntado") != std::string::npos);
    assert(content.find("PMR446 16\t446.19375") != std::string::npos);
  }
  // Frequencia fora do CC1101 (FM comercial): recusada.
  SubGhz::handleKey('a');
  for (char k : std::string("98.5")) SubGhz::handleKey(k);
  SubGhz::handleEnter();
  assert(screenHas("Fora de 300-348/387-464/779-928"));
  while (SubGhz::wantsTextInput()) SubGhz::handleBack();
  // Apagar pede confirmacao.
  SubGhz::handleKey('d');
  assert(screenHas("D de novo apaga simplex"));
  SubGhz::handleKey('d');
  assert(screenHas("Apagado."));
  SubGhz::close();
  // Ao reabrir le o ficheiro (41 canais).
  SubGhz::open();
  SubGhz::handleKey('l');
  SubGhz::handleDirection(Direction::Up);
  assert(screenHas("41/41 uso livre"));
  assert(!SubGhz::handleBack());  // na lista: BACKSPACE sai da app
  SubGhz::close();

  // Captura OOK bruta: rejeita ruido abaixo do limiar e preserva os niveis.
  const uint16_t pulses[] = {0x8000 | 310, 620, 0x8000 | 600, 300,
                             0x8000 | 320, 610, 0x8000 | 580, 320};
  OokCapture::Recording captured{};
  captured.frequencyHz = 433920000;
  assert(OokCapture::start());
  OokCapture::simulate(pulses, 8);
  assert(OokCapture::poll(captured, false) == OokCapture::Result::Waiting);
  assert(OokCapture::poll(captured, true) == OokCapture::Result::Waiting);
  OokCapture::simulate(pulses, 8);
  assert(OokCapture::poll(captured, true) == OokCapture::Result::Captured);
  assert(OokCapture::stop());
  assert(captured.count == 8 && std::memcmp(captured.pulses, pulses, sizeof(pulses)) == 0);
  char captureStatus[64];
  assert(OokCapture::save(0, captured, captureStatus, sizeof(captureStatus)));
  assert(SD.exists("/radio/ook0.bin"));
  const std::string original = SD.files["/radio/ook0.bin"]->content;
  assert(!OokCapture::save(0, captured, captureStatus, sizeof(captureStatus)));
  assert(SD.files["/radio/ook0.bin"]->content == original);
  OokCapture::Recording restored{};
  assert(OokCapture::load(0, restored, captureStatus, sizeof(captureStatus)));
  assert(restored.frequencyHz == captured.frequencyHz && restored.count == captured.count &&
         std::memcmp(restored.pulses, pulses, sizeof(pulses)) == 0);
  SD.files["/radio/ook0.bin"]->content[12] ^= 1;
  assert(!OokCapture::load(0, restored, captureStatus, sizeof(captureStatus)));
  assert(restored.frequencyHz == captured.frequencyHz && restored.count == captured.count);
  SD.files["/radio/ook0.bin"]->content = original;
  assert(!OokCapture::load(1, restored, captureStatus, sizeof(captureStatus)));
  OokCapture::Recording longest{};
  longest.frequencyHz = captured.frequencyHz;
  longest.count = OokCapture::MAX_PULSES;
  for (size_t i = 0; i < longest.count; ++i)
    longest.pulses[i] = static_cast<uint16_t>((i % 2 ? 0 : 0x8000) | 300);
  assert(OokCapture::save(2, longest, captureStatus, sizeof(captureStatus)));
  assert(OokCapture::load(2, restored, captureStatus, sizeof(captureStatus)));
  assert(restored.count == OokCapture::MAX_PULSES);
  OokCapture::Recording otherBand = captured;
  otherBand.frequencyHz = 315000000;
  assert(OokCapture::save(4, otherBand, captureStatus, sizeof(captureStatus)));
  assert(OokCapture::load(4, restored, captureStatus, sizeof(captureStatus)));
  assert(restored.frequencyHz == 315000000);
  otherBand.frequencyHz = 868350000;
  assert(OokCapture::save(5, otherBand, captureStatus, sizeof(captureStatus)));
  assert(OokCapture::load(5, restored, captureStatus, sizeof(captureStatus)));
  assert(restored.frequencyHz == 868350000);
  otherBand.frequencyHz = 350000000;
  assert(!OokCapture::save(6, otherBand, captureStatus, sizeof(captureStatus)));
  SD.writeLimit = 5;
  assert(!OokCapture::save(3, captured, captureStatus, sizeof(captureStatus)));
  assert(!SD.exists("/radio/ook3.bin"));
  SD.writeLimit = static_cast<size_t>(-1);
  SD.failRootOpen = true;
  assert(!OokCapture::load(0, restored, captureStatus, sizeof(captureStatus)));
  assert(std::strstr(captureStatus, "raiz do microSD"));
  SD.failRootOpen = false;

  // A pagina nao sai nem muda de modo enquanto a captura estiver armada.
  SubGhz::open();
  SubGhz::handleKey('f');
  for (char k : std::string("433.920")) SubGhz::handleKey(k);
  SubGhz::handleEnter();
  SubGhz::handleKey('k');
  assert(screenHas("SUB-GHZ | GRAVAR OOK"));
  assert(screenHas("Freq selecionada: 433.920000 MHz"));
  SubGhz::handleKey('r');
  assert(screenHas("A captar: emita; r cancela."));
  SubGhz::update();
  assert(OokCapture::start());  // o recetor RMT ainda nao arrancou sem disparo
  assert(OokCapture::stop());
  SubGhz::handleEnter();
  assert(screenHas("SUB-GHZ | GRAVAR OOK"));
  testMillis += 10001;
  SubGhz::update();
  assert(screenHas("Sem disparo de sinal OOK."));
  SubGhz::handleKey('l');
  assert(screenHas("Dados: 433.920000 MHz, 8 pulsos"));
  SubGhz::handleKey('c');
  assert(screenHas("slot 1 (c)"));
  SubGhz::handleKey('s');
  assert(screenHas("Guardado: ook1.bin"));
  SubGhz::close();

  // RF: limiar absoluto filtra o pico e a onda paginada mostra os dados lidos.
  SubGhz::open(true);
  assert(screenHas("RF | ESPECTRO"));
  for (int i = 0; i < 10; ++i) SubGhz::handleKey('=');
  SubGhz::update();
  assert(screenHas("P -- L-30"));
  for (int i = 0; i < 10; ++i) SubGhz::handleKey('-');
  SubGhz::update();
  assert(screenHas("L-80"));
  assert(!screenHas("P -- L-80"));
  SubGhz::handleKey('f');
  for (char k : std::string("433.920")) SubGhz::handleKey(k);
  SubGhz::handleEnter();
  SubGhz::handleKey('k');
  assert(screenHas("RF | GRAVAR OOK"));
  assert(screenHas("limiar -80 dBm"));
  SubGhz::handleKey('=');
  assert(screenHas("limiar -75 dBm"));
  SubGhz::handleKey('c');
  SubGhz::handleKey('c');
  SubGhz::handleKey('l');
  assert(screenHas("382 pulsos"));
  assert(screenHas("onda 1/12 (w)"));
  assert(M5Cardputer.Display.linesDrawn >= 64);
  SubGhz::handleKey('w');
  assert(screenHas("onda 2/12 (w)"));
  SubGhz::close();

  SubGhz::open(true);
  while (SubGhz::currentAntenna() != 433) SubGhz::handleKey('a');
  SubGhz::handleKey('f');
  for (char k : std::string("315.0")) SubGhz::handleKey(k);
  SubGhz::handleEnter();
  SubGhz::handleKey('k');
  SubGhz::handleKey('r');
  assert(screenHas("Escolha a antena da frequencia."));
  SubGhz::handleKey('v');
  while (SubGhz::currentAntenna() != 315) SubGhz::handleKey('a');
  SubGhz::handleKey('f');
  for (char k : std::string("315.0")) SubGhz::handleKey(k);
  SubGhz::handleEnter();
  SubGhz::handleKey('k');
  SubGhz::handleKey('r');
  assert(screenHas("A captar: emita; r cancela."));
  SubGhz::handleKey('r');
  SubGhz::close();

  SD.present = false;
  assert(!OokCapture::save(2, captured, captureStatus, sizeof(captureStatus)));
  assert(std::strstr(captureStatus, "Sem microSD"));

  // Sem CAP: explica e nao rebenta.
  Cc1101::simulateMissing(true);
  SubGhz::open();
  assert(screenHas("CAP CC1101 nao responde."));
  assert(screenHas("ENTER tentar t som BACK sair"));
  M5Cardputer.Speaker.enabled = false;
  SubGhz::handleKey('t');
  assert(screenHas("Erro: coluna indisponivel."));
  M5Cardputer.Speaker.enabled = true;
  SubGhz::update();
  SubGhz::handleKey('v');
  SubGhz::close();
  Cc1101::simulateMissing(false);

  std::puts("PASS: Sub-GHz (CC1101: registos, RSSI, antena, larguras; espectro, cascata, sintonia, ouvir FM/AM, sem CAP)");
  return 0;
}
