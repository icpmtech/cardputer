#include <cassert>
#include <Arduino.h>
#include "../../CardputerOS/SdBus.h"

int main() {
  using namespace CardputerOS;
  SdBus::begin();
  assert(&SdBus::bus() != &SPI);
  // O microSD tem de usar o FSPI (SPI2): o HSPI (SPI3) e o do ecra.
  assert(SdBus::bus().host == FSPI);
  assert(SdBus::bus().host != HSPI);
  assert(SdBus::bus().sck == 40 && SdBus::bus().miso == 39);
  assert(SdBus::bus().mosi == 14 && SdBus::bus().cs == 12);
  assert(testPinModes[5] == OUTPUT && testPinValues[5] == HIGH);
  assert(testPinModes[3] == OUTPUT && testPinValues[3] == HIGH);
}
