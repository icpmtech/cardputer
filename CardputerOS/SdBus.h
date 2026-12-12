#pragma once
#include "BoardPins.h"
#include <Arduino.h>
#include <SPI.h>

namespace CardputerOS {
namespace SdBus {

inline SPIClass& bus() {
#if defined(ARDUINO) && defined(CARDPUTER_OS_NO_MESH)
  static SPIClass sdSpi(HSPI);
  return sdSpi;
#else
  return SPI;
#endif
}

inline void begin() {
#if defined(ARDUINO) && defined(CARDPUTER_OS_NO_MESH)
  pinMode(BoardPins::LORA_CS, OUTPUT);
  digitalWrite(BoardPins::LORA_CS, HIGH);
  pinMode(BoardPins::LORA_RESET, OUTPUT);
  digitalWrite(BoardPins::LORA_RESET, HIGH);
#endif
  bus().begin(BoardPins::SD_SCK, BoardPins::SD_MISO,
              BoardPins::SD_MOSI, BoardPins::SD_CS);
}

}
}
