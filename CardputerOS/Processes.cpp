#include "Processes.h"

#include "MemoryManager.h"
#include "MicroKernel.h"
#include "Navigation.h"
#include "Ui.h"
#include <M5Cardputer.h>
#include <cstdio>

namespace CardputerOS {
namespace Processes {
namespace {

void drawRow(int y, const char* text) {
  auto& display = M5Cardputer.Display;
  display.setCursor(3, y);
  display.print(text);
}

}  // namespace

void draw() {
  Ui::frame("PROCESSOS", "W wifi  R atualizar  BACK menu");
  const MemoryManager::Stats memory = MemoryManager::stats();
  char line[48];
  std::snprintf(line, sizeof(line), "Heap %u KB  maior %u KB  wifi %s",
                static_cast<unsigned>(memory.freeHeap / 1024),
                static_cast<unsigned>(memory.largestBlock / 1024),
                memory.wifiOn ? "on" : "off");
  drawRow(22, line);
  for (uint8_t index = 0; index < static_cast<uint8_t>(MicroKernel::Proc::Count); ++index) {
    const MicroKernel::Proc process = static_cast<MicroKernel::Proc>(index);
    const MicroKernel::Usage usage = MicroKernel::usage(process);
    std::snprintf(line, sizeof(line), "%-8s %5u B  pico %5u  orc %u KB",
                  MicroKernel::name(process), static_cast<unsigned>(usage.bytes),
                  static_cast<unsigned>(usage.peak),
                  static_cast<unsigned>(usage.budget / 1024));
    drawRow(38 + index * 14, line);
  }
}

void open() { draw(); }

void processKeys(const Keyboard_Class::KeysState& keys) {
  for (char key : keys.word) {
    if (key == 'w' || key == 'W') {
      const uint32_t freed = MemoryManager::releaseAll();
      Ui::frame("PROCESSOS", freed ? "Wi-Fi libertado" : "Wi-Fi ja estava desligado");
      draw();
      return;
    }
    if (key == 'r' || key == 'R') {
      draw();
      return;
    }
  }
}

}  // namespace Processes
}  // namespace CardputerOS
