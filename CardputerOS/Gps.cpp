#include "Gps.h"
#include "BoardPins.h"
#include "Ui.h"
#include <M5Cardputer.h>

#if defined(MESHTASTIC_OS_INTEGRATION) && !defined(CARDPUTER_OS_NO_MESH)
// Com Meshtastic, o core ja le o GPS do Cap LoRa-1262 (UART em G15/G13): a
// app mostra a posicao do core em vez de abrir a mesma UART.
#include "MeshtasticApp.h"
#define CPOS_GPS_FROM_MESH 1
#elif defined(ARDUINO)
#include <TinyGPSPlus.h>
#endif

namespace CardputerOS {
namespace Gps {
namespace {
constexpr uint32_t MAX_FIX_AGE_MS = 5000;
#if defined(ARDUINO) && !defined(CPOS_GPS_FROM_MESH)
TinyGPSPlus gps;
uint32_t started = 0;
uint32_t lastDraw = 0;
bool receivedBytes = false;
#elif defined(CPOS_GPS_FROM_MESH)
uint32_t lastDraw = 0;
#endif
}

bool freshPosition(bool valid, uint32_t age) {
  return valid && age <= MAX_FIX_AGE_MS;
}

void draw() {
  Ui::frame("GPS | CAP LORA-1262", "BACKSPACE: menu");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 25);
#ifdef CPOS_GPS_FROM_MESH
  MeshtasticApp::Position position{};
  MeshtasticApp::Status status{};
  const bool meshUp = MeshtasticApp::getStatus(status) && status.initialized;
  if (!meshUp) {
    display.print("Meshtastic parado: sem GPS.");
  } else if (!MeshtasticApp::getOwnPosition(position)) {
    display.print(status.radioReady ? "A aguardar posicao GPS..." : "Sem Cap LoRa-1262: sem GPS.");
    display.setCursor(3, 41);
    display.printf("Satelites em vista: %lu", static_cast<unsigned long>(position.satellites));
  } else {
    display.print("Posicao (GPS do Meshtastic):");
    display.setCursor(3, 41);
    display.printf("Lat: %.6f", position.latitude);
    display.setCursor(3, 55);
    display.printf("Lon: %.6f", position.longitude);
    display.setCursor(3, 69);
    display.printf("Alt: %ld m  Satelites: %lu", static_cast<long>(position.altitude),
                   static_cast<unsigned long>(position.satellites));
  }
  display.setCursor(3, 96);
  display.print("Mapa: Meshtastic > Mapa.");
  return;
#elif defined(ARDUINO)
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
#ifdef CPOS_GPS_FROM_MESH
  lastDraw = millis();
#elif defined(ARDUINO)
  gps = TinyGPSPlus();
  receivedBytes = false;
  started = lastDraw = millis();
  Serial1.begin(115200, SERIAL_8N1, BoardPins::GPS_RX, -1);
#endif
  draw();
}

void close() {
#if defined(ARDUINO) && !defined(CPOS_GPS_FROM_MESH)
  Serial1.end();
#endif
}

void update() {
#ifdef CPOS_GPS_FROM_MESH
  if (static_cast<uint32_t>(millis() - lastDraw) >= 1000) {
    lastDraw = millis();
    draw();
  }
#elif defined(ARDUINO)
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
