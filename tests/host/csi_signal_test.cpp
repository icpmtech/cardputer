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
  detector.reset();
  assert(!detector.calibrated());
  assert(detector.samples() == 0);
}
