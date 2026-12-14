#include "CsiSignal.h"
#include <cmath>

namespace CardputerOS {
namespace CsiSignal {

void Detector::reset() {
  *this = Detector{};
}

float Detector::history(size_t index) const {
  if (index >= historyCount_) return 0;
  return history_[(historyStart_ + index) % HISTORY];
}

uint8_t Detector::profile(size_t row, size_t bin) const {
  if (row >= profileCount_ || bin >= BINS) return 0;
  return profiles_[(profileStart_ + row) % PROFILE_ROWS][bin];
}

bool Detector::sample(const int8_t* data, size_t length) {
  if (!data || length < 128) return false;
  float values[BINS];
  float sum = 0;
  size_t position = 0;
  // Subportadoras 2..63 do LLTF, sem as do centro/guarda (27..37).
  for (size_t bin = 2; bin <= 63; ++bin) {
    if (bin >= 27 && bin <= 37) continue;
    const float real = data[bin * 2];
    const float imaginary = data[bin * 2 + 1];
    const float amplitude = std::sqrt(real * real + imaginary * imaginary);
    values[position++] = amplitude;
    sum += amplitude;
  }
  if (sum == 0) return false;

  // Normalizar pela soma torna a medida independente do ganho do recetor
  // (afastar o aparelho do router muda a escala, nao a forma).
  float difference = 0;
  for (size_t i = 0; i < BINS; ++i) {
    values[i] /= sum;
    if (samples_ != 0) difference += std::fabs(values[i] - baseline_[i]);
    if (!calibrated_) {
      baseline_[i] += (values[i] - baseline_[i]) /
                      static_cast<float>(samples_ + 1);
    }
  }
  for (size_t i = 0; i < BINS; ++i) current_[i] = values[i];
  score_ = difference;
  // Anel: enquanto enche, escreve a seguir; depois substitui o mais antigo.
  uint8_t* row;
  if (profileCount_ < PROFILE_ROWS) {
    row = profiles_[profileCount_++];
  } else {
    row = profiles_[profileStart_];
    profileStart_ = (profileStart_ + 1) % PROFILE_ROWS;
  }
  for (size_t i = 0; i < BINS; ++i) {
    const float scaled = values[i] * static_cast<float>(BINS) * 64.0f;
    row[i] = static_cast<uint8_t>(scaled > 255.0f ? 255.0f : scaled);
  }
  smoothed_ = samples_ <= 1 ? difference
                            : smoothed_ + SMOOTHING * (difference - smoothed_);
  if (!calibrated_ && samples_ >= 5) {
    ++calibrationCount_;
    const float delta = smoothed_ - calibrationMean_;
    calibrationMean_ += delta / static_cast<float>(calibrationCount_);
    calibrationM2_ += delta * (smoothed_ - calibrationMean_);
  }
  if (calibrated_) {
    if (smoothed_ > threshold_) {
      if (above_ < 1000) ++above_;
      if (above_ >= 2) motion_ = true;
    } else {
      above_ = 0;
      if (smoothed_ < threshold_ * 0.7f) motion_ = false;
    }
  }
  if (historyCount_ < HISTORY) {
    history_[(historyStart_ + historyCount_++) % HISTORY] = smoothed_;
  } else {
    history_[historyStart_] = smoothed_;
    historyStart_ = (historyStart_ + 1) % HISTORY;
  }
  ++samples_;
  return true;
}

bool Detector::calibrate() {
  if (samples_ < 10 || calibrated_) return false;
  const float variance = calibrationCount_ > 1
    ? calibrationM2_ / static_cast<float>(calibrationCount_ - 1) : 0;
  // Media + 4 desvios-padrao do ruido parado, com um minimo para canais
  // muito estaveis (onde o desvio e quase zero).
  threshold_ = calibrationMean_ + 4.0f * std::sqrt(variance) + 0.02f;
  calibrated_ = true;
  above_ = 0;
  motion_ = false;
  return true;
}

}
}
