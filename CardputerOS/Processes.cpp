#include "Processes.h"

#include "MemoryManager.h"
#include "MicroKernel.h"
#include "Navigation.h"
#include "Sabemos.h"
#include "Ui.h"
#include <M5Cardputer.h>
#include <cstdio>

namespace CardputerOS {
namespace Processes {
namespace {

using namespace Ui;

constexpr uint8_t PROCESS_COUNT = static_cast<uint8_t>(MicroKernel::Proc::Count);
constexpr uint32_t SAMPLE_MS = 1000;

uint8_t selected = 0;
uint64_t lastCpuUs[PROCESS_COUNT] = {};
uint8_t cpuPercent[PROCESS_COUNT] = {};
uint32_t lastSampleMs = 0;
char status[48] = {};

// Processos que usam Wi-Fi: libertar o Wi-Fi tambem liberta a ligacao deles.
bool usesNetwork(MicroKernel::Proc process) {
  return process == MicroKernel::Proc::Sabemos || process == MicroKernel::Proc::Tempo ||
         process == MicroKernel::Proc::Market || process == MicroKernel::Proc::Net;
}

// Os processos do sistema (Os, Debug, Mesh) nao se param a partir daqui.
bool killable(MicroKernel::Proc process) {
  return process == MicroKernel::Proc::Sabemos || process == MicroKernel::Proc::Tempo ||
         process == MicroKernel::Proc::Market || process == MicroKernel::Proc::Net;
}

// CPU em %: tempo do ciclo principal atribuido ao processo, na janela desde a ultima amostra.
void sample() {
  const uint32_t now = millis();
  const uint32_t wallMs = now - lastSampleMs;
  const bool first = lastSampleMs == 0;
  for (uint8_t index = 0; index < PROCESS_COUNT; ++index) {
    const uint64_t cpu = MicroKernel::usage(static_cast<MicroKernel::Proc>(index)).cpuUs;
    if (!first && wallMs) {
      const uint64_t percent = (cpu - lastCpuUs[index]) / (static_cast<uint64_t>(wallMs) * 10ULL);
      cpuPercent[index] = percent > 100 ? 100 : static_cast<uint8_t>(percent);
    }
    lastCpuUs[index] = cpu;
  }
  lastSampleMs = now;
}

void drawRow(int y, const char* text, bool highlight) {
  auto& display = M5Cardputer.Display;
  display.setTextColor(highlight ? UI_ACCENT : UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, y);
  display.print(text);
}

void killSelected() {
  const MicroKernel::Proc process = static_cast<MicroKernel::Proc>(selected);
  if (!killable(process)) {
    std::snprintf(status, sizeof(status), "%s nao se pode parar", MicroKernel::name(process));
    return;
  }
  const uint32_t before = MemoryManager::stats().freeHeap;
  if (process == MicroKernel::Proc::Sabemos) Sabemos::releaseMemory();
  if (usesNetwork(process)) MemoryManager::releaseWifi();
  const uint32_t after = MemoryManager::stats().freeHeap;
  const uint32_t gained = after > before ? after - before : 0;
  std::snprintf(status, sizeof(status), "%s: libertou %u KB", MicroKernel::name(process),
                static_cast<unsigned>(gained / 1024));
}

}  // namespace

void draw() {
  Ui::frame("PROCESSOS", "; . escolher  K parar  W wifi  BACK");
  const MemoryManager::Stats memory = MemoryManager::stats();
  char line[48];
  std::snprintf(line, sizeof(line), "Heap %u KB  maior %u KB  wifi %s",
                static_cast<unsigned>(memory.freeHeap / 1024),
                static_cast<unsigned>(memory.largestBlock / 1024),
                memory.wifiOn ? "on" : "off");
  drawRow(22, line, false);
  for (uint8_t index = 0; index < PROCESS_COUNT; ++index) {
    const MicroKernel::Proc process = static_cast<MicroKernel::Proc>(index);
    const MicroKernel::Usage usage = MicroKernel::usage(process);
    std::snprintf(line, sizeof(line), "%c %-7s %6u B  pico %4u KB  cpu %3u%%",
                  index == selected ? '>' : ' ', MicroKernel::name(process),
                  static_cast<unsigned>(usage.bytes), static_cast<unsigned>(usage.peak / 1024),
                  static_cast<unsigned>(cpuPercent[index]));
    drawRow(34 + index * 11, line, index == selected);
  }
  // Linha de estado; sem bytes por processo, explica a origem dos zeros.
  if (status[0]) {
    drawRow(114, status, false);
  } else {
    bool anyBytes = false;
    for (uint8_t index = 0; index < PROCESS_COUNT; ++index) {
      if (MicroKernel::usage(static_cast<MicroKernel::Proc>(index)).bytes) anyBytes = true;
    }
    drawRow(114, anyBytes ? "" : "bytes: so o que usa alloc() do kernel", false);
  }
}

void open() {
  status[0] = '\0';
  selected = 0;
  lastSampleMs = 0;
  sample();
  draw();
}

void update() {
  if (millis() - lastSampleMs < SAMPLE_MS) return;
  sample();
  draw();
}

void processKeys(const Keyboard_Class::KeysState& keys) {
  for (char key : keys.word) {
    if (key == ';') {
      selected = selected == 0 ? PROCESS_COUNT - 1 : selected - 1;
      status[0] = '\0';
      draw();
      return;
    }
    if (key == '.') {
      selected = selected + 1 >= PROCESS_COUNT ? 0 : selected + 1;
      status[0] = '\0';
      draw();
      return;
    }
    if (key == 'w' || key == 'W') {
      const uint32_t freed = MemoryManager::releaseAll();
      std::snprintf(status, sizeof(status), freed ? "Wi-Fi libertado" : "Wi-Fi ja estava desligado");
      draw();
      return;
    }
    if (key == 'k' || key == 'K') {
      killSelected();
      draw();
      return;
    }
    if (key == 'r' || key == 'R') {
      sample();
      draw();
      return;
    }
  }
}

}  // namespace Processes
}  // namespace CardputerOS
