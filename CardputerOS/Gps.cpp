#include "Gps.h"
#include "BoardPins.h"
#include "Ui.h"
#include "SdBus.h"
#include <M5Cardputer.h>
#include <SD.h>
#include <cmath>
#include <cstring>
#include <type_traits>

#if defined(MESHTASTIC_OS_INTEGRATION) && !defined(CARDPUTER_OS_NO_MESH)
// Com Meshtastic, o core ja le o GPS do Cap LoRa-1262 (UART em G15/G13): a
// app mostra a posicao do core em vez de abrir a mesma UART.
#include "MeshtasticApp.h"
#define CPOS_GPS_FROM_MESH 1
#elif defined(ARDUINO)
#include <TinyGPSPlus.h>
#include "AppTask.h"
#include "DebugLog.h"
#endif

namespace CardputerOS {
namespace Gps {
namespace {
constexpr uint32_t MAX_FIX_AGE_MS = 5000;
#if defined(ARDUINO) && !defined(CPOS_GPS_FROM_MESH)
uint32_t started = 0;
uint32_t lastDraw = 0;
#elif defined(CPOS_GPS_FROM_MESH)
uint32_t lastDraw = 0;
#endif
}

bool freshPosition(bool valid, uint32_t age) {
  return valid && age <= MAX_FIX_AGE_MS;
}

#if defined(ARDUINO) && !defined(CPOS_GPS_FROM_MESH)
namespace {
// Tarefa propria do GPS (svc-gps): so ela le a UART (Serial1) e alimenta o TinyGPS.
// Publica uma copia do estado; a UI copia-a e desenha. Sem pedidos (so leitura).
struct GpsSnapshot {
  bool received;      // chegou algum byte desde que a tarefa arrancou
  bool fresh;         // posicao valida e com menos de 5 s
  double lat;
  double lon;
  bool satFresh;      // numero de satelites valido e recente
  uint32_t satellites;
};
AppTask::Task gpsTask;
AppTask::SharedValue<GpsSnapshot> gpsShared;
GpsSnapshot gpsShown{};  // copia que a UI usa (so a UI escreve aqui)

void gpsEntry(AppTask::Task& self, void*) {
  TinyGPSPlus parser;
  bool received = false;
  while (!self.stopRequested()) {
    for (int count = 0; count < 256 && Serial1.available(); ++count) {
      received = true;
      parser.encode(static_cast<char>(Serial1.read()));
    }
    GpsSnapshot snap{};
    snap.received = received;
    snap.fresh = freshPosition(parser.location.isValid(), parser.location.age());
    snap.lat = parser.location.lat();
    snap.lon = parser.location.lng();
    snap.satFresh = parser.satellites.isValid() && parser.satellites.age() <= MAX_FIX_AGE_MS;
    snap.satellites = parser.satellites.value();
    gpsShared.set(snap);
    AppTask::sleepMs(20);
  }
  self.markDone();
}

void startGpsTask() {
  gpsShared.set(GpsSnapshot{false, false, 0, 0, false, 0});
  gpsShown = GpsSnapshot{false, false, 0, 0, false, 0};
  if (!gpsTask.start("gps-uart", 4096, 1, &gpsEntry, nullptr)) {
    CPOS_LOGE("gps", "tarefa do GPS nao arrancou");
  }
}

void stopGpsTask() {
  if (!gpsTask.stop(300)) CPOS_LOGW("gps", "tarefa do GPS ainda nao terminou (300 ms)");
}

void syncGps() { gpsShown = gpsShared.get(); }
}  // namespace
#endif

// Mapa de Portugal: ficheiro /mapa-portugal.bin no microSD (formato MAP1, ver
// tools/mapa-portugal/gerar_mapa.py). A posicao GPS aparece como um ponto no centro.
namespace {
constexpr char MAPA_PORTUGAL[] = "/mapa-portugal.bin";  // MAP1: linhas do OSM (fronteira e costa)
constexpr int MAPA_TOP = 20;      // area do mapa: abaixo da barra de titulo
constexpr int MAPA_ALTURA = 98;   // ate ao rodape
constexpr uint16_t MAPA_LINHA = 0x07E0;
constexpr uint16_t MAPA_POSICAO = 0xFFE0;
bool mapaAtivo = false;
float mapaZoom = 18.0f;  // pixels por grau de latitude (18 mostra Portugal inteiro)

// Posicao atual (a do core Meshtastic ou a do TinyGPS), se houver fix recente.
bool posicaoAtual(double& lat, double& lon) {
#ifdef CPOS_GPS_FROM_MESH
  MeshtasticApp::Position position{};
  if (!MeshtasticApp::getOwnPosition(position)) return false;
  lat = position.latitude;
  lon = position.longitude;
  return true;
#elif defined(ARDUINO)
  if (!gpsShown.fresh) return false;  // copia publicada pela tarefa do GPS
  lat = gpsShown.lat;
  lon = gpsShown.lon;
  return true;
#else
  (void)lat;
  (void)lon;
  return false;
#endif
}

uint32_t le32Mapa(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

// Vista do mapa: centro (lat0, lon0) e escala em pixels por grau de latitude.
struct VistaMapa {
  double lat0;
  double lon0;
  double cosLat;
  double zoom;
  int cx;
  int cy;
  std::remove_reference<decltype(M5Cardputer.Display)>::type* d;
};

void desenharSegmento(const VistaMapa& v, double la1, double lo1, double la2, double lo2) {
  const int x1 = v.cx + static_cast<int>((lo1 - v.lon0) * v.zoom * v.cosLat);
  const int y1 = v.cy - static_cast<int>((la1 - v.lat0) * v.zoom);
  const int x2 = v.cx + static_cast<int>((lo2 - v.lon0) * v.zoom * v.cosLat);
  const int y2 = v.cy - static_cast<int>((la2 - v.lat0) * v.zoom);
  v.d->drawLine(x1, y1, x2, y2, MAPA_LINHA);
}

void desenharMapa() {
  Ui::frame("GPS | MAPA DE PORTUGAL", "M: GPS  +/-: zoom  BACKSPACE: menu");
  auto& d = M5Cardputer.Display;
  d.fillRect(0, MAPA_TOP, 240, MAPA_ALTURA, 0x0000);
  double lat0 = 39.6;  // centro de Portugal quando nao ha posicao
  double lon0 = -8.0;
  double lat = 0.0;
  double lon = 0.0;
  const bool tem = posicaoAtual(lat, lon);
  if (tem) {
    lat0 = lat;
    lon0 = lon;
  }
  const VistaMapa vista{lat0, lon0, std::cos(lat0 * 3.14159265358979 / 180.0), mapaZoom,
                        120, MAPA_TOP + MAPA_ALTURA / 2, &d};
  d.setClipRect(0, MAPA_TOP, 240, MAPA_ALTURA);
  bool lido = false;
  File f = SD.open(MAPA_PORTUGAL, FILE_READ);
  if (f) {
    uint8_t cabecalho[12];
    if (f.read(cabecalho, sizeof(cabecalho)) == sizeof(cabecalho) &&
        std::memcmp(cabecalho, "MAP1", 4) == 0) {
      lido = true;
      const uint32_t linhas = le32Mapa(cabecalho + 4);
      for (uint32_t i = 0; i < linhas && f.available(); ++i) {
        uint8_t contagem[2];
        if (f.read(contagem, 2) != 2) break;
        const uint16_t n = static_cast<uint16_t>(contagem[0] | (contagem[1] << 8));
        double pla = 0.0;
        double plo = 0.0;
        bool anterior = false;
        for (uint16_t k = 0; k < n; ++k) {
          uint8_t par[8];
          if (f.read(par, sizeof(par)) != sizeof(par)) break;
          const double la = static_cast<int32_t>(le32Mapa(par)) / 1e5;
          const double lo = static_cast<int32_t>(le32Mapa(par + 4)) / 1e5;
          if (anterior) desenharSegmento(vista, pla, plo, la, lo);
          pla = la;
          plo = lo;
          anterior = true;
        }
      }
    }
    f.close();
  }
  d.clearClipRect();
  d.setTextColor(0xFFFF, 0x0000);
  if (!lido) {
    d.setCursor(3, MAPA_TOP + 6);
    d.print("Sem /mapa-portugal.bin no cartao.");
  } else {
    d.setCursor(3, MAPA_TOP + MAPA_ALTURA - 10);
    d.print("(c) OpenStreetMap contributors");
  }
  if (tem) {
    d.fillCircle(vista.cx, vista.cy, 3, MAPA_POSICAO);
  } else {
    d.setCursor(150, MAPA_TOP + 6);
    d.print("Sem GPS");
  }
}
}  // namespace

void draw() {
#if defined(ARDUINO) && !defined(CPOS_GPS_FROM_MESH)
  syncGps();  // a UI le sempre a copia mais recente publicada pela tarefa
#endif
  if (mapaAtivo) {
    desenharMapa();
    return;
  }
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
  if (!gpsShown.received && static_cast<uint32_t>(millis() - started) >= 5000) {
    display.print("Sem dados GPS. Verifique o CAP.");
  } else if (!gpsShown.fresh) {
    display.print(gpsShown.received ? "A aguardar posicao GPS..." : "A iniciar GPS...");
  } else {
    display.print("Posicao GPS atual:");
    display.setCursor(3, 41);
    display.printf("Lat: %.6f", gpsShown.lat);
    display.setCursor(3, 55);
    display.printf("Lon: %.6f", gpsShown.lon);
    display.setCursor(3, 69);
    if (gpsShown.satFresh)
      display.printf("Satelites: %lu", static_cast<unsigned long>(gpsShown.satellites));
    else
      display.print("Satelites: indisponivel");
  }
#else
  display.print("GPS requer o CAP no Cardputer.");
#endif
  display.setCursor(3, 96);
  display.print("M: mapa de Portugal.");
}

void processKeys(const Keyboard_Class::KeysState& keys) {
  for (char tecla : keys.word) {
    if (tecla == 'm' || tecla == 'M') {
      mapaAtivo = !mapaAtivo;
      if (mapaAtivo) SdBus::mount(true);  // o mapa vem do microSD
      draw();
    } else if (mapaAtivo && (tecla == '+' || tecla == '=')) {
      mapaZoom *= 1.5f;
      if (mapaZoom > 400.0f) mapaZoom = 400.0f;
      draw();
    } else if (mapaAtivo && tecla == '-') {
      mapaZoom /= 1.5f;
      if (mapaZoom < 4.0f) mapaZoom = 4.0f;
      draw();
    }
  }
}

void open() {
#ifdef CPOS_GPS_FROM_MESH
  lastDraw = millis();
#elif defined(ARDUINO)
  started = lastDraw = millis();
  Serial1.begin(115200, SERIAL_8N1, BoardPins::GPS_RX, -1);
  startGpsTask();
#endif
  draw();
}

void close() {
#if defined(ARDUINO) && !defined(CPOS_GPS_FROM_MESH)
  stopGpsTask();  // primeiro a tarefa (le a UART), depois a UART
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
  if (static_cast<uint32_t>(millis() - lastDraw) >= 1000) {
    lastDraw = millis();
    draw();
  }
#endif
}
}
}
