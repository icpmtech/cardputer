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

  SD.present = true;
  SD.add("/", true);
  assert(SdBus::mount(true));
  const int initialEnds = SD.endCalls;
  const int initialBegins = SD.beginCalls;
  SdBus::markRadioUsed();
  assert(SdBus::mount(false));
  assert(SD.endCalls == initialEnds + 1);
  assert(SD.beginCalls == initialBegins + 1);
  assert(SdBus::mount(true));
  assert(SD.endCalls == initialEnds + 1);
  SdBus::markRadioUsed();
  SD.failBegins = 1;
  const int beforeRetry = SD.beginCalls;
  assert(SdBus::mount(false));
  assert(SD.beginCalls == beforeRetry + 2);
  SD.present = false;
  SdBus::markRadioUsed();
  assert(!SdBus::mount(true));
  assert(SdBus::mountState().failed);
  SD.present = true;
  assert(SdBus::mount(true));
}
