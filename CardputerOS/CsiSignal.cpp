#include "CsiSignal.h"
#include <cmath>

namespace CardputerOS {
namespace CsiSignal {

void Detector::reset() {
  *this = Detector{};
}

bool Detector::sample(const int8_t* data, size_t length) {
  if (!data || length < 128) return false;
  float values[BINS];
  float sum = 0;
  size_t position = 0;
  for (size_t bin = 2; bin <= 63; ++bin) {
    if (bin >= 27 && bin <= 37) continue;
    const int real = data[bin * 2];
    const int imaginary = data[bin * 2 + 1];
    const float amplitude = static_cast<float>(
      (real < 0 ? -real : real) + (imaginary < 0 ? -imaginary : imaginary));
    values[position++] = amplitude;
    sum += amplitude;
  }
  if (sum == 0) return false;

  float difference = 0;
  for (size_t i = 0; i < BINS; ++i) {
    values[i] /= sum;
    if (samples_ != 0) difference += std::fabs(values[i] - baseline_[i]);
    if (!calibrated_) {
      baseline_[i] += (values[i] - baseline_[i]) /
                      static_cast<float>(samples_ + 1);
    }
  }
  score_ = difference;
  if (!calibrated_ && samples_ >= 5 && score_ > maxCalibrationScore_) {
    maxCalibrationScore_ = score_;
  }
  ++samples_;
  return true;
}

bool Detector::calibrate() {
  if (samples_ < 10 || calibrated_) return false;
  threshold_ = maxCalibrationScore_ * 1.5f + 0.02f;
  calibrated_ = true;
  return true;
}

}
}
