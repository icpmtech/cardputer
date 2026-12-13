#include "Ui.h"
#include <cstring>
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
  // Barra inferior: o texto (8 px) fica centrado na vertical e na
  // horizontal dentro da barra arredondada (15 px), sem passar das bordas.
  const int barX = 4;
  const int barY = display.height() - 18;
  const int barWidth = display.width() - 8;
  const int barHeight = 15;
  display.fillRoundRect(barX, barY, barWidth, barHeight, 7, UI_TASKBAR);
  display.setTextColor(UI_TEXT, UI_TASKBAR);
  const int textWidth = static_cast<int>(std::strlen(footer)) * 6;
  const int textX = textWidth < barWidth - 12 ? barX + (barWidth - textWidth) / 2 : barX + 6;
  display.setCursor(textX, barY + (barHeight - 8) / 2);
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
