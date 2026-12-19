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

// Mapa de Portugal: ficheiro /mapa-portugal.bin no microSD (formato MAP1, ver
// tools/mapa-portugal/gerar_mapa.py). A posicao GPS aparece como um ponto no centro.
namespace {
constexpr char MAPA_EUROPA[] = "/mapa-europa.bin";    // MAP2: tiles de 10 graus (OSM)
constexpr char MAPA_PORTUGAL[] = "/mapa-portugal.bin";  // MAP1: formato antigo (reserva)
constexpr int MAPA_TOP = 20;      // area do mapa: abaixo da barra de titulo
constexpr int MAPA_ALTURA = 98;   // ate ao rodape
constexpr uint16_t MAPA_LINHA = 0x07E0;
constexpr uint16_t MAPA_POSICAO = 0xFFE0;
bool mapaAtivo = false;
float mapaZoom = 4.0f;  // pixels por grau de latitude (4 mostra a Europa; + aproxima)

// Posicao atual (a do core Meshtastic ou a do TinyGPS), se houver fix recente.
bool posicaoAtual(double& lat, double& lon) {
#ifdef CPOS_GPS_FROM_MESH
  MeshtasticApp::Position position{};
  if (!MeshtasticApp::getOwnPosition(position)) return false;
  lat = position.latitude;
  lon = position.longitude;
  return true;
#elif defined(ARDUINO)
  if (!freshPosition(gps.location.isValid(), gps.location.age())) return false;
  lat = gps.location.lat();
  lon = gps.location.lng();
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

// Formato MAP2 (tiles): cabecalho "MAP2", uint32 n; n entradas de 24 bytes
// (int32 lat_min, lon_min, lat_max, lon_max x1e5; uint32 offset; uint32 segmentos);
// cada segmento sao 16 bytes (int32 lat1, lon1, lat2, lon2 x1e5).
// So se leem os tiles que tocam a vista; le-se em blocos pequenos (pouca RAM).
void desenharMap2(File& f, const VistaMapa& v, uint32_t tiles) {
  // Caixa visivel em graus (com margem de meio grau).
  const double meiaLon = (120.0 / (v.zoom * v.cosLat)) + 0.5;
  const double meiaLat = ((MAPA_ALTURA / 2.0) / v.zoom) + 0.5;
  const double vLatMin = v.lat0 - meiaLat;
  const double vLatMax = v.lat0 + meiaLat;
  const double vLonMin = v.lon0 - meiaLon;
  const double vLonMax = v.lon0 + meiaLon;
  for (uint32_t i = 0; i < tiles; ++i) {
    uint8_t entrada[24];
    if (f.read(entrada, sizeof(entrada)) != sizeof(entrada)) break;
    const double tLatMin = static_cast<int32_t>(le32Mapa(entrada)) / 1e5;
    const double tLonMin = static_cast<int32_t>(le32Mapa(entrada + 4)) / 1e5;
    const double tLatMax = static_cast<int32_t>(le32Mapa(entrada + 8)) / 1e5;
    const double tLonMax = static_cast<int32_t>(le32Mapa(entrada + 12)) / 1e5;
    const uint32_t offset = le32Mapa(entrada + 16);
    const uint32_t segmentos = le32Mapa(entrada + 20);
    if (tLatMax < vLatMin || tLatMin > vLatMax || tLonMax < vLonMin || tLonMin > vLonMax) continue;
    const uint32_t depois = f.position();
    f.seek(offset);
    uint8_t bloco[16 * 16];  // 16 segmentos de cada vez
    uint32_t restantes = segmentos;
    while (restantes > 0) {
      const uint32_t k = restantes < 16 ? restantes : 16;
      const size_t bytes = k * 16;
      if (f.read(bloco, bytes) != bytes) break;
      for (uint32_t s = 0; s < k; ++s) {
        const uint8_t* p = bloco + s * 16;
        desenharSegmento(v, static_cast<int32_t>(le32Mapa(p)) / 1e5,
                         static_cast<int32_t>(le32Mapa(p + 4)) / 1e5,
                         static_cast<int32_t>(le32Mapa(p + 8)) / 1e5,
                         static_cast<int32_t>(le32Mapa(p + 12)) / 1e5);
      }
      restantes -= k;
    }
    f.seek(depois);
  }
}

void desenharMapa() {
  Ui::frame("GPS | MAPA", "M: GPS  +/-: zoom  BACKSPACE: menu");
  auto& d = M5Cardputer.Display;
  d.fillRect(0, MAPA_TOP, 240, MAPA_ALTURA, 0x0000);
  double lat0 = 45.0;  // centro da Europa quando nao ha posicao
  double lon0 = 12.0;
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
  bool europa = false;
  File f = SD.open(MAPA_EUROPA, FILE_READ);
  if (!f) f = SD.open(MAPA_PORTUGAL, FILE_READ);
  if (f) {
    uint8_t cabecalho[8];
    if (f.read(cabecalho, sizeof(cabecalho)) == sizeof(cabecalho)) {
      if (std::memcmp(cabecalho, "MAP2", 4) == 0) {
        lido = true;
        europa = true;
        desenharMap2(f, vista, le32Mapa(cabecalho + 4));
      } else if (std::memcmp(cabecalho, "MAP1", 4) == 0) {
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
    }
    f.close();
  }
  d.clearClipRect();
  d.setTextColor(0xFFFF, 0x0000);
  if (!lido) {
    d.setCursor(3, MAPA_TOP + 6);
    d.print("Sem mapa no cartao (/mapa-europa.bin).");
  } else if (europa) {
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
      if (mapaZoom < 1.5f) mapaZoom = 1.5f;
      draw();
    }
  }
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
