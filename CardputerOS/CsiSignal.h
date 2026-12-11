#pragma once

#include <cstddef>
#include <cstdint>

namespace CardputerOS {
namespace CsiSignal {

class Detector {
 public:
  void reset();
  bool sample(const int8_t* data, size_t length);
  bool calibrate();
  bool calibrated() const { return calibrated_; }
  unsigned samples() const { return samples_; }
  float score() const { return score_; }
  float threshold() const { return threshold_; }

 private:
  static constexpr size_t BINS = 51;
  float baseline_[BINS] = {};
  float maxCalibrationScore_ = 0;
  float score_ = 0;
  float threshold_ = 0;
  unsigned samples_ = 0;
  bool calibrated_ = false;
};

}
}
