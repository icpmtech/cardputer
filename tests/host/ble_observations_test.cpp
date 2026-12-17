#include "../../CardputerOS/BleObservations.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

int main() {
  using namespace CardputerOS::BleObservations;
  Table table;
  uint8_t address[6] = {};
  table.observe(address, 0, "sensor", -59, 100);
  table.observe(address, 0, "", -79, 200);
  assert(table.count() == 1);
  assert(std::strcmp(table.at(0).name, "sensor") == 0);
  assert(table.at(0).rssi == -79);
  assert(std::fabs(estimatedMetres(-59) - 1.0f) < 0.001f);
  assert(std::fabs(estimatedMetres(-79) - 10.0f) < 0.001f);
  table.observe(address, 1, nullptr, -70, 200);
  assert(table.count() == 2);
  table.expire(30100);
  assert(table.count() == 2);
  table.expire(30200);
  assert(table.count() == 0);

  table.clear();
  for (size_t i = 0; i < CAPACITY; ++i) {
    address[0] = static_cast<uint8_t>(i);
    table.observe(address, 0, "name\nbad", -60, 0xfffffff0u);
  }
  address[0] = 99;
  table.observe(address, 0, "", -60, 0xfffffff1u);
  assert(table.count() == CAPACITY && table.overflow());
  assert(std::strcmp(table.at(0).name, "name?bad") == 0);
  table.expire(0xfffffff1u + WINDOW_MS);
  assert(table.count() == 0 && !table.overflow());

  SignalHistory history;
  table.clear();
  for (int i = 0; i < 4; ++i) {
    address[0] = static_cast<uint8_t>(i);
    table.observe(address, 0, "", -50 - i * 15, 0);
  }
  history.sample(table);
  for (size_t band = 0; band < SignalHistory::BANDS; ++band)
    assert(history.at(0, band) == 1);
  table.clear();
  for (size_t i = 0; i < SignalHistory::SAMPLES; ++i) history.sample(table);
  assert(history.count() == SignalHistory::SAMPLES);
  assert(history.at(0, 0) == 0);
  history.clear();
  assert(history.count() == 0);
  std::puts("PASS: BLE observations, expiration, capacity and estimates");
}
