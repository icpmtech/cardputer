#pragma once

struct TestSPI {
  explicit TestSPI(int host = 0) : host(host) {}
  int host;
  int sck = -1, miso = -1, mosi = -1, cs = -1;
  void begin(int clock, int input, int output, int select) {
    sck = clock; miso = input; mosi = output; cs = select;
  }
};
using SPIClass = TestSPI;
constexpr int HSPI = 3;
inline TestSPI SPI;
