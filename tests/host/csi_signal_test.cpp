#include "../../CardputerOS/CsiSignal.h"
#include <cassert>
#include <cstdint>

int main() {
  using CardputerOS::CsiSignal::Detector;
  Detector detector;
  int8_t stable[128] = {};
  for (int bin = 2; bin < 64; ++bin) stable[bin * 2] = 20;

  assert(!detector.sample(nullptr, 128));
  assert(!detector.sample(stable, 127));
  int8_t empty[128] = {};
  assert(!detector.sample(empty, sizeof(empty)));
  assert(!detector.calibrate());
  for (int i = 0; i < 10; ++i) {
    assert(detector.sample(stable, sizeof(stable)));
  }
  assert(detector.calibrate());
  assert(!detector.calibrate());

  int8_t scaled[128] = {};
  for (int bin = 2; bin < 64; ++bin) scaled[bin * 2] = 40;
  assert(detector.sample(scaled, sizeof(scaled)));
  assert(detector.score() < detector.threshold());

  int8_t changed[128] = {};
  for (int bin = 2; bin < 64; ++bin) {
    changed[bin * 2] = bin < 15 ? 80 : 5;
  }
  assert(detector.sample(changed, sizeof(changed)));
  assert(detector.score() > detector.threshold());
  // Suavizacao: uma unica amostra diferente nao chega para "movimento";
  // duas seguidas acima do limite ligam-no, e o regresso ao normal desliga-o.
  assert(!detector.motion());
  assert(detector.sample(changed, sizeof(changed)));
  assert(detector.motion());
  for (int i = 0; i < 15; ++i) assert(detector.sample(stable, sizeof(stable)));
  assert(!detector.motion());
  assert(detector.smoothed() < detector.threshold());
  // Historico: guarda as ultimas HISTORY variacoes, a mais recente no fim.
  assert(detector.historyCount() == 10 + 2 + 1 + 15);
  for (int i = 0; i < 80; ++i) assert(detector.sample(stable, sizeof(stable)));
  assert(detector.historyCount() == Detector::HISTORY);
  assert(detector.history(Detector::HISTORY - 1) == detector.smoothed());
  assert(detector.history(Detector::HISTORY) == 0);

  // Perfis 3D: anel com as ultimas PROFILE_ROWS amostras; um perfil plano
  // fica perto de 64 (media) em todas as subportadoras.
  assert(detector.profileCount() == Detector::PROFILE_ROWS);
  const uint8_t flat = detector.profile(Detector::PROFILE_ROWS - 1, 10);
  assert(flat >= 62 && flat <= 66);
  assert(detector.profile(Detector::PROFILE_ROWS, 0) == 0);
  // Ruido na calibracao sobe o limite (media + 4 desvios), em vez de um
  // unico pico decidir tudo.
  Detector noisy;
  int8_t noise[128] = {};
  for (int i = 0; i < 30; ++i) {
    for (int bin = 2; bin < 64; ++bin) noise[bin * 2] = static_cast<int8_t>(20 + ((bin + i) % 3));
    assert(noisy.sample(noise, sizeof(noise)));
  }
  assert(noisy.calibrate());
  assert(noisy.threshold() > 0.02f);
  assert(noisy.sample(noise, sizeof(noise)));
  assert(!noisy.motion());
  detector.reset();
  assert(!detector.calibrated());
  assert(detector.samples() == 0);

  // Zonas: o RSSI que desce >= 3 dB indica o corpo na linha direta.
  using CardputerOS::CsiSignal::Zone;
  using CardputerOS::CsiSignal::classifyZone;
  assert(classifyZone(false, 10, 10) == Zone::None);
  assert(classifyZone(true, 4, 1.5f) == Zone::BetweenRouter);
  assert(classifyZone(true, 1, 5) == Zone::NearCardputer);
  assert(classifyZone(true, 1, 1.5f) == Zone::Room);
  CardputerOS::CsiSignal::RssiTracker rssi;
  for (int i = 0; i < 10; ++i) rssi.add(-50, true);
  assert(!rssi.ready());
  rssi.add(-50, false);
  assert(rssi.ready() && rssi.drop() < 0.01f);
  for (int i = 0; i < 10; ++i) rssi.add(-56, false);
  assert(rssi.drop() > 5.0f && rssi.drop() < 6.01f);
  // Janela: a zona mais frequente nas ultimas amostras, nao a primeira.
  CardputerOS::CsiSignal::ZoneWindow window;
  assert(window.current() == Zone::None);
  for (int i = 0; i < 10; ++i) window.add(Zone::BetweenRouter);
  assert(window.current() == Zone::BetweenRouter);
  for (int i = 0; i < 40; ++i) window.add(Zone::Room);
  assert(window.current() == Zone::Room);
  // Posicao: na linha aponta para o router; perto e forte fica junto ao centro.
  float angle = 0, distance = 0;
  CardputerOS::CsiSignal::estimatePosition(4.0f, 2.0f, angle, distance);
  assert(angle <= 10.0f && distance >= 0.4f && distance <= 0.6f);
  CardputerOS::CsiSignal::estimatePosition(0.0f, 8.0f, angle, distance);
  assert(angle > 70.0f && distance < 0.3f);
  CardputerOS::CsiSignal::estimatePosition(0.0f, 1.1f, angle, distance);
  assert(distance > 0.8f);
  // Quase no limite (2.9 dB) continua fora da linha, como diz o texto.
  CardputerOS::CsiSignal::estimatePosition(2.9f, 1.2f, angle, distance);
  assert(angle >= 35.0f);
}
