#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace CardputerOS {
namespace BleObservations {

constexpr size_t CAPACITY = 24;
constexpr uint32_t WINDOW_MS = 30000;
struct Device {
  uint8_t address[6];
  uint8_t addressType;
  char name[20];
  int rssi;
  uint32_t seenAt;
};

class Table {
 public:
  void clear() {
    for (Device& device : devices_) device = {};
    count_ = 0;
    overflow_ = false;
  }

  void expire(uint32_t now) {
    for (size_t i = 0; i < count_;) {
      if (static_cast<uint32_t>(now - devices_[i].seenAt) >= WINDOW_MS) {
        const size_t last = --count_;
        if (i != last) devices_[i] = devices_[last];
        devices_[last] = {};
      } else {
        ++i;
      }
    }
    if (overflow_ && static_cast<uint32_t>(now - overflowAt_) >= WINDOW_MS)
      overflow_ = false;
  }

  void observe(const uint8_t* address, uint8_t addressType, const char* name,
               int rssi, uint32_t now) {
    expire(now);
    size_t i = 0;
    for (; i < count_; ++i) {
      if (devices_[i].addressType == addressType &&
          std::memcmp(devices_[i].address, address, 6) == 0) break;
    }
    if (i == count_) {
      if (count_ == CAPACITY) {
        overflow_ = true;
        overflowAt_ = now;
        return;
      }
      devices_[i] = {};
      std::memcpy(devices_[i].address, address, 6);
      devices_[i].addressType = addressType;
      ++count_;
    }
    Device& device = devices_[i];
    if (name && *name) {
      size_t n = 0;
      while (name[n] && n < sizeof(device.name) - 1) {
        const unsigned char c = static_cast<unsigned char>(name[n]);
        device.name[n++] = c >= 32 && c <= 126 ? static_cast<char>(c) : '?';
      }
      device.name[n] = '\0';
    }
    device.rssi = rssi;
    device.seenAt = now;
  }

  size_t count() const { return count_; }
  bool overflow() const { return overflow_; }
  const Device& at(size_t index) const { return devices_[index]; }

 private:
  Device devices_[CAPACITY] = {};
  size_t count_ = 0;
  bool overflow_ = false;
  uint32_t overflowAt_ = 0;
};

// Uncalibrated free-space model; -59 dBm at one metre is only an assumption.
inline float estimatedMetres(int rssi) {
  return std::pow(10.0f, (-59.0f - static_cast<float>(rssi)) / 20.0f);
}

}
}
