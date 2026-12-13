#pragma once

#include <Arduino.h>

namespace CardputerOS {
namespace Ui {
constexpr int TEXT_Y = 19;
constexpr int LINE_HEIGHT = 8;
constexpr uint16_t UI_BACKGROUND = 0x0863;
constexpr uint16_t UI_SURFACE = 0x1947;
constexpr uint16_t UI_TILE = 0x29A9;
constexpr uint16_t UI_TASKBAR = 0x10A3;
constexpr uint16_t UI_ACCENT = 0x3C1E;
constexpr uint16_t UI_TEXT = 0xFFFF;
constexpr uint16_t UI_SUBTEXT = 0xCE79;
constexpr uint16_t UI_POSITIVE = 0x3E4B;
constexpr uint16_t UI_NEGATIVE = 0xE2CB;

void frame(const char* title, const char* footer);
String displayName(const String& name, size_t maxLength);
}
}
