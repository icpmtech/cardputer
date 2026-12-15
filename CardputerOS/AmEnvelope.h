#pragma once

#include <cmath>

namespace CardputerOS {
namespace AmEnvelope {

// Modelo para amostras RSSI em dBm uniformemente espacadas a 8 kHz.
// Nao configura o CC1101 nem garante que o RSSI real preserve audio.
class Detector {
 public:
  void reset() { mean = 0.0f; }

  float process(float dbm) {
    const float amplitude = std::pow(10.0f, (dbm + 74.0f) / 20.0f);
    if (mean == 0.0f) mean = amplitude;
    const float signal = (amplitude - mean) / mean;
    mean += (amplitude - mean) / 512.0f;
    return signal < -1.0f ? -1.0f : signal > 1.0f ? 1.0f : signal;
  }

 private:
  float mean = 0.0f;
};

}  // namespace AmEnvelope
}  // namespace CardputerOS
