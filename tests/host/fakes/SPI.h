#pragma once

struct SPISettings {
  SPISettings(unsigned long, int, int) {}
};
constexpr int MSBFIRST = 1;
constexpr int SPI_MODE0 = 0;

struct TestSPI {
  explicit TestSPI(int host = 0) : host(host) {}
  int host;
  int sck = -1, miso = -1, mosi = -1, cs = -1;
  void begin(int clock, int input, int output, int select) {
    sck = clock; miso = input; mosi = output; cs = select;
  }
  bool inTransaction = false;
  unsigned transferCount = 0;
  void (*transferHook)(int) = nullptr;
  void beginTransaction(const SPISettings&) { inTransaction = true; }
  unsigned char transfer(unsigned char value) {
    ++transferCount;
    if (transferHook) transferHook(value);
    return 0xFF;
  }
  void endTransaction() { inTransaction = false; }
};
using SPIClass = TestSPI;
// Numeracao dos controladores do ESP32-S3: FSPI = SPI2, HSPI = SPI3 (o do
// ecra do Cardputer ADV no M5GFX).
constexpr int FSPI = 2;
constexpr int HSPI = 3;
inline TestSPI SPI;
