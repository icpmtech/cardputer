#include "Gps.h"
#include "BoardPins.h"
#include "Ui.h"
#include <M5Cardputer.h>

#ifdef ARDUINO
#include <TinyGPSPlus.h>
#endif

namespace CardputerOS {
namespace Gps {
namespace {
constexpr uint32_t MAX_FIX_AGE_MS = 5000;
#ifdef ARDUINO
TinyGPSPlus gps;
uint32_t started = 0;
uint32_t lastDraw = 0;
bool receivedBytes = false;
#endif
}

bool freshPosition(bool valid, uint32_t age) {
  return valid && age <= MAX_FIX_AGE_MS;
}

void draw() {
  Ui::frame("GPS | CAP LORA-1262", "BACKSPACE: menu");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 25);
#ifdef ARDUINO
  if (!receivedBytes && static_cast<uint32_t>(millis() - started) >= 5000) {
    display.print("Sem dados GPS. Verifique o CAP.");
  } else if (!freshPosition(gps.location.isValid(), gps.location.age())) {
    display.print(receivedBytes ? "A aguardar posicao GPS..." : "A iniciar GPS...");
  } else {
    display.print("Posicao GPS atual:");
    display.setCursor(3, 41);
    display.printf("Lat: %.6f", gps.location.lat());
    display.setCursor(3, 55);
    display.printf("Lon: %.6f", gps.location.lng());
    display.setCursor(3, 69);
    if (gps.satellites.isValid() && gps.satellites.age() <= MAX_FIX_AGE_MS)
      display.printf("Satelites: %lu", static_cast<unsigned long>(gps.satellites.value()));
    else
      display.print("Satelites: indisponivel");
  }
#else
  display.print("GPS requer o CAP no Cardputer.");
#endif
  display.setCursor(3, 96);
  display.print("Mapa e rotas nao disponiveis.");
}

void open() {
#ifdef ARDUINO
  gps = TinyGPSPlus();
  receivedBytes = false;
  started = lastDraw = millis();
  Serial1.begin(115200, SERIAL_8N1, BoardPins::GPS_RX, -1);
#endif
  draw();
}

void close() {
#ifdef ARDUINO
  Serial1.end();
#endif
}

void update() {
#ifdef ARDUINO
  for (int count = 0; count < 256 && Serial1.available(); ++count) {
    receivedBytes = true;
    gps.encode(static_cast<char>(Serial1.read()));
  }
  if (static_cast<uint32_t>(millis() - lastDraw) >= 1000) {
    lastDraw = millis();
    draw();
  }
#endif
}
}
}
