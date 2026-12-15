#pragma once

#include <Arduino.h>
#include <SPI.h>

#include "BoardPins.h"

namespace CardputerOS {
namespace Cc1101 {
namespace detail {

inline bool wake(SPIClass& bus) {
  digitalWrite(BoardPins::SD_CS, HIGH);
  pinMode(BoardPins::SD_CS, OUTPUT);
  bus.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  // Alguns cartoes so libertam MISO apos relogio com o seu CS em alto.
  bus.transfer(0xFF);
  digitalWrite(BoardPins::LORA_CS, LOW);
  const uint32_t started = micros();
  while (digitalRead(BoardPins::SD_MISO) != LOW) {
    if (static_cast<uint32_t>(micros() - started) >= 10000) {
      digitalWrite(BoardPins::LORA_CS, HIGH);
      bus.endTransaction();
      return false;
    }
    delayMicroseconds(10);
  }
  digitalWrite(BoardPins::LORA_CS, HIGH);
  bus.endTransaction();
  return true;
}

}
}
}
