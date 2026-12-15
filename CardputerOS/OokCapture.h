#pragma once

#include <cstddef>
#include <cstdint>
#include "Cc1101.h"

namespace CardputerOS {
namespace OokCapture {

constexpr size_t MAX_PULSES = 382;
constexpr unsigned SLOT_COUNT = 10;

struct Recording {
  uint32_t frequencyHz = 0;
  uint16_t count = 0;
  // Bit 15: nivel; bits 0..14: duracao em microssegundos.
  uint16_t pulses[MAX_PULSES] = {};
};

enum class Result : uint8_t { Waiting, Captured, Overflow, Error };

bool start();
Result poll(Recording& recording, bool signalPresent);
bool stop();
int lastError();
bool save(unsigned slot, const Recording& recording, char* message, size_t capacity);
bool load(unsigned slot, Recording& recording, char* message, size_t capacity);
void path(unsigned slot, char* output, size_t capacity);

#ifndef CPOS_CC1101_HARDWARE
void simulate(const uint16_t* pulses, size_t count);
#endif

}  // namespace OokCapture
}  // namespace CardputerOS
