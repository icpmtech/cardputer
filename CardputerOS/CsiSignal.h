#pragma once

#include <cstddef>
#include <cstdint>

namespace CardputerOS {
namespace CsiSignal {

// Detetor de alteracoes no canal Wi-Fi a partir do CSI (amplitude por
// subportadora). Compara cada amostra com a media do periodo de calibracao;
// nao identifica objetos nem posicoes, so que "algo mudou" no ambiente.
class Detector {
 public:
  static constexpr size_t HISTORY = 60;
  static constexpr size_t BINS = 51;
  static constexpr size_t PROFILE_ROWS = 16;

  void reset();
  bool sample(const int8_t* data, size_t length);
  bool calibrate();
  bool calibrated() const { return calibrated_; }
  unsigned samples() const { return samples_; }
  // Variacao da ultima amostra (bruta) e suavizada (media exponencial).
  float score() const { return score_; }
  float smoothed() const { return smoothed_; }
  float threshold() const { return threshold_; }
  // Movimento com histerese: liga com 2 amostras seguidas acima do limite e
  // desliga abaixo de 70% do limite, para o estado nao piscar.
  bool motion() const { return motion_; }
  // Historico da variacao suavizada (0 = mais antiga).
  size_t historyCount() const { return historyCount_; }
  float history(size_t index) const;
  // Perfis de amplitude por subportadora (0..255, 64 = media) das ultimas
  // PROFILE_ROWS amostras, para a vista 3D (0 = mais antigo).
  size_t profileCount() const { return profileCount_; }
  uint8_t profile(size_t row, size_t bin) const;

 private:
  static constexpr float SMOOTHING = 0.3f;
  float baseline_[BINS] = {};
  // Estatistica da variacao suavizada durante a calibracao (Welford).
  unsigned calibrationCount_ = 0;
  float calibrationMean_ = 0;
  float calibrationM2_ = 0;
  float score_ = 0;
  float smoothed_ = 0;
  float threshold_ = 0;
  unsigned samples_ = 0;
  unsigned above_ = 0;
  bool calibrated_ = false;
  bool motion_ = false;
  float history_[HISTORY] = {};
  size_t historyStart_ = 0;
  size_t historyCount_ = 0;
  uint8_t profiles_[PROFILE_ROWS][BINS] = {};
  size_t profileStart_ = 0;
  size_t profileCount_ = 0;
};

}
}
