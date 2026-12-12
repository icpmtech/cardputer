#include "Ui.h"
#include <M5Cardputer.h>

namespace CardputerOS {
namespace Ui {
void frame(const char* title, const char* footer) {
  auto& display = M5Cardputer.Display;
  display.fillScreen(UI_BACKGROUND);
  display.fillRect(0, 0, display.width(), 16, UI_SURFACE);
  display.fillRect(0, 16, display.width(), 2, UI_ACCENT);
  display.setTextColor(UI_TEXT, UI_SURFACE);
  display.setCursor(3, 3);
  display.print(title);
  display.fillRoundRect(4, display.height() - 18, display.width() - 8, 15, 7,
                        UI_TASKBAR);
  display.setTextColor(UI_TEXT, UI_TASKBAR);
  display.setCursor(3, display.height() - 9);
  display.print(footer);
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
}

String displayName(const String& name, size_t maxLength) {
  String result;
  for (size_t i = 0; i < name.length() && result.length() < maxLength; ++i) {
    unsigned char c = static_cast<unsigned char>(name[i]);
    if ((c & 0xC0) == 0x80) continue;
    result += (c >= 32 && c < 127) ? static_cast<char>(c) : '?';
  }
  return result;
}
}
}
