// App Meshtastic do Cardputer OS. A organizacao segue o firmware oficial do
// Cardputer Mesh Kit (docs.m5stack.com/en/guide/cardputer_mesh_kit/meshtastic):
// fundo preto, barra amarela no topo, paginas lado a lado, ENTER abre um
// menu de acoes ("> Back <"), qualquer tecla comeca uma mensagem e TAB
// escolhe o destino (canal "#nome" ou no "@nome").
#include "MeshUi.h"
#include "AppTask.h"
#include "AudioLab.h"
#include "AudioLabWifi.h"
#include "MeshtasticApp.h"
#include "MeshSounds.h"
#include "Speech.h"
#include "Navigation.h"
#include "Sabemos.h"
#include "Sound.h"
#include "Ui.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace CardputerOS {
namespace MeshUi {
namespace {

using MeshtasticApp::BROADCAST;

constexpr uint16_t BLACK = 0x0000;
constexpr uint16_t WHITE = 0xFFFF;
constexpr uint16_t YELLOW = 0xFFE0;
constexpr uint16_t DIM = 0x8410;
constexpr uint16_t CYAN = 0x07FF;
constexpr uint16_t GREEN = 0x07E0;
constexpr uint16_t RED = 0xF800;
constexpr uint16_t ORANGE = 0xFD20;
constexpr uint16_t DARK_GREEN = 0x0320;

constexpr int HEADER_HEIGHT = 12;
constexpr int TOP = 15;
constexpr int LINE = 10;
constexpr int BOTTOM = 125;
constexpr size_t COLUMNS = 40;

enum class Page : uint8_t {
  Home, Messages, Nodes, Radar, Map, Lora, Packets, Channels, Memory, Count
};
const char* const PAGE_NAMES[] = {"Inicio", "Mensagens", "Nos",     "Radar",
                                  "Mapa",   "LoRa",      "Pacotes", "Canais",
                                  "Memoria"};
constexpr size_t PAGE_COUNT = static_cast<size_t>(Page::Count);

enum class Mode : uint8_t { Pages, Menu, Input, NodeDetails, WifiView, AudioView };

enum class Tag : uint8_t {
  Back, Action, Region, Preset, Hops, DestChannel, DestNode
};
enum Action : uint8_t {
  ActRegion, ActPreset, ActTx, ActHops, ActLongName, ActShortName,
  ActNewMessage, ActReply, ActDirect, ActUseChannel, ActNewChannel,
  ActDeleteChannel, ActChannels, ActCenterMe, ActNextNode, ActZoomIn, ActZoomOut,
  ActDownloadTiles, ActRadarAuto, ActOpenMap, ActClearMessages, ActResetNodesAsk,
  ActResetNodes, ActNodeDetails, ActNearbyWifi, ActAudioLab
};

enum class Input : uint8_t { Message, LongName, ShortName, ChannelName, AudioHost, AudioToken };

struct MenuItem {
  char label[26];
  Tag tag;
  uint32_t value;
};
constexpr size_t MAX_MENU = 26;
constexpr size_t MENU_ROWS = 7;

Page page = Page::Home;
Mode mode = Mode::Pages;
bool audioFromLauncher = false;
bool audioWifiNotice = false;
char audioHost[16] = {};
char audioToken[33] = {};
size_t cursor[PAGE_COUNT] = {};

char menuTitle[24] = {};
MenuItem menu[MAX_MENU] = {};
size_t menuCount = 0;
size_t menuCursor = 0;
Mode menuReturn = Mode::Pages;  // para onde volta o DEL no menu

Input inputKind = Input::Message;
char input[MeshtasticApp::TEXT_CAPACITY + 1] = {};
size_t inputLength = 0;
uint8_t destChannel = 0;
uint32_t destNode = BROADCAST;

char notice[44] = {};
uint32_t noticeUntil = 0;
uint32_t lastDraw = 0;
uint32_t lastSignature = 0;
size_t lastUnread = 0;
uint32_t lastMemoryCheck = 0;
uint32_t detailNode = 0;
size_t wifiSelected = 0;
Sabemos::NearbyScan lastWifiState = Sabemos::NearbyScan::Idle;

// Radar: 0 = alcance automatico; os outros sao metros.
const double RADAR_RANGES[] = {0, 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000};
constexpr size_t RADAR_RANGE_COUNT = sizeof(RADAR_RANGES) / sizeof(RADAR_RANGES[0]);
size_t radarRange = 0;
size_t radarAutoIndex = 1;

// Mapa (Web Mercator, mosaicos OSM de 256 px).
constexpr int MAP_TOP = HEADER_HEIGHT;
constexpr int MAP_HEIGHT = BOTTOM - HEADER_HEIGHT - 1;
constexpr int MAP_MIN_ZOOM = 3;
constexpr int MAP_MAX_ZOOM = 17;
int mapZoom = 13;
double mapLat = 0;
double mapLon = 0;
bool mapCentered = false;
size_t mapNodeCursor = 0;

struct TileRef {
  int zoom;
  int x;
  int y;
};
constexpr size_t MAX_DOWNLOADS = 6;
TileRef downloadQueue[MAX_DOWNLOADS] = {};
size_t downloadCount = 0;
size_t downloadNext = 0;
size_t downloadOk = 0;
bool downloading = false;
uint32_t downloadWaitStart = 0;

void setNotice(const char* text, uint32_t ms = 3000) {
  std::snprintf(notice, sizeof(notice), "%s", text);
  noticeUntil = millis() + ms;
}

void formatAge(uint32_t seconds, char* out, size_t capacity) {
  if (seconds == 0) std::snprintf(out, capacity, "-");
  else if (seconds < 60) std::snprintf(out, capacity, "%lus", static_cast<unsigned long>(seconds));
  else if (seconds < 3600) std::snprintf(out, capacity, "%lum", static_cast<unsigned long>(seconds / 60));
  else if (seconds < 86400) std::snprintf(out, capacity, "%luh", static_cast<unsigned long>(seconds / 3600));
  else std::snprintf(out, capacity, "%lud", static_cast<unsigned long>(seconds / 86400));
}

void destinationName(uint8_t channel, uint32_t node, char* out, size_t capacity) {
  if (node != BROADCAST) {
    MeshtasticApp::Node info = {};
    for (size_t i = 0; MeshtasticApp::getNode(i, info); ++i) {
      if (info.number == node) {
        std::snprintf(out, capacity, "@%s", info.shortName);
        return;
      }
    }
    std::snprintf(out, capacity, "@!%04lx", static_cast<unsigned long>(node & 0xFFFF));
    return;
  }
  MeshtasticApp::Channel info = {};
  if (MeshtasticApp::getChannel(channel, info)) {
    std::snprintf(out, capacity, "#%s", info.name);
  } else {
    std::snprintf(out, capacity, "#%u", static_cast<unsigned>(channel));
  }
}

// --- Geografia -------------------------------------------------------------

constexpr double PI_D = 3.14159265358979323846;
constexpr double EARTH_RADIUS = 6371000.0;

double toRad(double degrees) { return degrees * PI_D / 180.0; }

double distanceMeters(double lat1, double lon1, double lat2, double lon2) {
  const double dLat = toRad(lat2 - lat1);
  const double dLon = toRad(lon2 - lon1);
  const double a = std::sin(dLat / 2) * std::sin(dLat / 2) +
                   std::cos(toRad(lat1)) * std::cos(toRad(lat2)) *
                   std::sin(dLon / 2) * std::sin(dLon / 2);
  return 2 * EARTH_RADIUS * std::atan2(std::sqrt(a), std::sqrt(1 - a));
}

// Rumo inicial, em graus a partir do norte (0..359).
double bearingDegrees(double lat1, double lon1, double lat2, double lon2) {
  const double dLon = toRad(lon2 - lon1);
  const double y = std::sin(dLon) * std::cos(toRad(lat2));
  const double x = std::cos(toRad(lat1)) * std::sin(toRad(lat2)) -
                   std::sin(toRad(lat1)) * std::cos(toRad(lat2)) * std::cos(dLon);
  const double degrees = std::atan2(y, x) * 180.0 / PI_D;
  return std::fmod(degrees + 360.0, 360.0);
}

void formatDistance(double meters, char* out, size_t capacity) {
  if (meters < 1000) std::snprintf(out, capacity, "%.0fm", meters);
  else if (meters < 10000) std::snprintf(out, capacity, "%.1fk", meters / 1000);
  else std::snprintf(out, capacity, "%.0fk", meters / 1000);
}

uint16_t hopColor(uint8_t hops) {
  switch (hops) {
    case 0: return GREEN;
    case 1: return CYAN;
    case 2: return YELLOW;
    case 0xFF: return DIM;
    default: return ORANGE;
  }
}

// Nos com posicao, ordenados pela distancia ao proprio aparelho.
struct Placed {
  uint32_t number;
  uint8_t hops;
  double latitude;
  double longitude;
  double distance;
  double bearing;
  char shortName[6];
};
constexpr size_t MAX_PLACED = 40;
Placed placed[MAX_PLACED];

size_t collectPlaced(const MeshtasticApp::Position& me, size_t& withoutPosition) {
  size_t count = 0;
  withoutPosition = 0;
  MeshtasticApp::Node node = {};
  for (size_t i = 0; MeshtasticApp::getNode(i, node); ++i) {
    if (node.self) continue;
    if (!node.hasPosition) {
      ++withoutPosition;
      continue;
    }
    if (count >= MAX_PLACED) continue;
    Placed entry = {};
    entry.number = node.number;
    entry.hops = node.hopsAway;
    entry.latitude = node.latitude;
    entry.longitude = node.longitude;
    entry.distance = distanceMeters(me.latitude, me.longitude, node.latitude, node.longitude);
    entry.bearing = bearingDegrees(me.latitude, me.longitude, node.latitude, node.longitude);
    std::snprintf(entry.shortName, sizeof(entry.shortName), "%s", node.shortName);
    size_t slot = count++;
    while (slot > 0 && placed[slot - 1].distance > entry.distance) {
      placed[slot] = placed[slot - 1];
      --slot;
    }
    placed[slot] = entry;
  }
  return count;
}

double worldX(double longitude, int zoom) {
  return (longitude + 180.0) / 360.0 * 256.0 * static_cast<double>(1L << zoom);
}

double worldY(double latitude, int zoom) {
  if (latitude > 85.05112878) latitude = 85.05112878;
  if (latitude < -85.05112878) latitude = -85.05112878;
  const double s = std::sin(toRad(latitude));
  return (0.5 - std::log((1 + s) / (1 - s)) / (4 * PI_D)) * 256.0 *
         static_cast<double>(1L << zoom);
}

// --- Desenho ---------------------------------------------------------------

void text(int x, int y, uint16_t color, const char* value) {
  auto& display = M5Cardputer.Display;
  display.setTextColor(color, BLACK);
  display.setCursor(x, y);
  display.print(value);
}

void header(const char* title) {
  auto& display = M5Cardputer.Display;
  display.fillScreen(BLACK);
  display.fillRect(0, 0, display.width(), HEADER_HEIGHT, YELLOW);
  display.setTextColor(BLACK, YELLOW);
  char left[8];
  const int batteryPercent = [] {
    AppTask::BusGuard bus;  // I2C partilhado com o teclado e o IMU
    return static_cast<int>(M5.Power.getBatteryLevel());
  }();
  std::snprintf(left, sizeof(left), "%d%%", batteryPercent);
  display.setCursor(2, 2);
  display.print(left);
  const int titleX = (display.width() - static_cast<int>(std::strlen(title)) * 6) / 2;
  display.setCursor(titleX, 2);
  display.print(title);
  char age[12];
  // Em minutos: mudar o ecra todos os segundos so por causa do relogio
  // obrigava a redesenhar tudo (e o LCD pisca).
  const uint32_t minutes = millis() / 60000;
  if (minutes == 0) std::snprintf(age, sizeof(age), "0m");
  else formatAge(minutes * 60, age, sizeof(age));
  char up[16];
  std::snprintf(up, sizeof(up), "Up:%s", age);
  display.setCursor(display.width() - 2 - static_cast<int>(std::strlen(up)) * 6, 2);
  display.print(up);
}

void footer(const char* hint) {
  if (notice[0] && static_cast<int32_t>(millis() - noticeUntil) >= 0) notice[0] = '\0';
  if (notice[0]) text(2, BOTTOM, YELLOW, notice);
  else text(2, BOTTOM, DIM, hint);
}

void pageDots() {
  if (notice[0]) return;
  auto& display = M5Cardputer.Display;
  const int startX = display.width() - 4 - static_cast<int>(PAGE_COUNT) * 6;
  for (size_t i = 0; i < PAGE_COUNT; ++i) {
    const int x = startX + static_cast<int>(i) * 6;
    if (i == static_cast<size_t>(page)) display.fillRect(x, BOTTOM + 2, 4, 4, YELLOW);
    else display.drawRect(x, BOTTOM + 2, 4, 4, DIM);
  }
}

void drawHome(const MeshtasticApp::Status& status) {
  char line[COLUMNS + 8];
  size_t online = 0;
  MeshtasticApp::Node node = {};
  for (size_t i = 0; MeshtasticApp::getNode(i, node); ++i) {
    if (!node.self && node.lastHeard && node.lastHeard < 2 * 3600) ++online;
  }
  std::snprintf(line, sizeof(line), "%u online  Nos: %u  BLE: %s",
                static_cast<unsigned>(online), static_cast<unsigned>(status.nodeCount),
                status.bluetoothEnabled ? "ativo" : "inativo");
  text(2, TOP, WHITE, line);
  std::snprintf(line, sizeof(line), "Regiao: %s  %s", status.region,
                status.regionSet ? status.preset : "");
  text(2, TOP + LINE, status.regionSet ? WHITE : YELLOW, line);
  std::snprintf(line, sizeof(line), "Radio: %s  TX: %s",
                status.radioReady ? "pronto" : "indisponivel",
                status.txEnabled ? "ativa" : "inativa");
  text(2, TOP + 2 * LINE, status.radioReady ? WHITE : RED, line);

  // ChUtil com barra, como na pagina inicial oficial.
  auto& display = M5Cardputer.Display;
  text(2, TOP + 3 * LINE, WHITE, "ChUtil:");
  const int barX = 50, barW = 120;
  display.drawRect(barX, TOP + 3 * LINE, barW, 8, WHITE);
  float util = status.channelUtil;
  if (util > 100) util = 100;
  const int fill = static_cast<int>((barW - 2) * util / 100.0f);
  if (fill > 0) display.fillRect(barX + 1, TOP + 3 * LINE + 1, fill, 6, util > 25 ? RED : GREEN);
  std::snprintf(line, sizeof(line), "%.0f%%", status.channelUtil);
  text(barX + barW + 6, TOP + 3 * LINE, WHITE, line);

  MeshtasticApp::Settings settings = {};
  if (MeshtasticApp::getSettings(settings)) {
    std::snprintf(line, sizeof(line), "%.26s (%s)", settings.longName, settings.shortName);
    text((240 - static_cast<int>(std::strlen(line)) * 6) / 2, TOP + 4 * LINE + 2, WHITE, line);
  }

  if (status.rebootPending) {
    text(2, TOP + 6 * LINE, YELLOW, "A reiniciar para aplicar o radio...");
  } else if (!status.regionSet) {
    text(2, TOP + 6 * LINE, YELLOW, "Defina a regiao LoRa: ENTER >");
    text(2, TOP + 7 * LINE, YELLOW, "Regiao LoRa. Instale a antena antes.");
  } else if (!status.radioReady) {
    text(2, TOP + 6 * LINE, RED, "CAP LoRa indisponivel; confira");
    text(2, TOP + 7 * LINE, RED, "a ligacao e a antena.");
  } else {
    MeshtasticApp::Message message = {};
    if (MeshtasticApp::getLatestMessage(message)) {
      std::snprintf(line, sizeof(line), "%s: %.34s", message.senderName, message.text);
      text(2, TOP + 6 * LINE, CYAN, line);
    } else {
      text(2, TOP + 6 * LINE, DIM, "Sem mensagens recebidas.");
    }
    if (status.unread) {
      std::snprintf(line, sizeof(line), "%u nova(s): pagina Mensagens",
                    static_cast<unsigned>(status.unread));
      text(2, TOP + 7 * LINE, YELLOW, line);
    }
  }
  footer("</> pag ENTER menu tecla=msg");
}

void drawMessages() {
  const size_t count = MeshtasticApp::messageCount();
  size_t& selected = cursor[static_cast<size_t>(Page::Messages)];
  if (count == 0) {
    selected = 0;
    text(2, TOP, DIM, "Sem mensagens.");
    text(2, TOP + LINE, DIM, "Escreva para enviar ao canal 0;");
    text(2, TOP + 2 * LINE, DIM, "TAB escolhe canal ou no.");
    footer("tecla=nova mensagem");
    return;
  }
  if (selected >= count) selected = count - 1;
  constexpr size_t rows = 5;
  const size_t first = selected >= rows ? selected - (rows - 1) : 0;
  auto& display = M5Cardputer.Display;
  for (size_t row = 0; row < rows && first + row < count; ++row) {
    MeshtasticApp::Message message = {};
    if (!MeshtasticApp::getMessage(first + row, message)) continue;
    const int y = TOP + static_cast<int>(row) * 2 * LINE;
    char to[16], age[8], line[COLUMNS + 8];
    if (message.direct && !message.outgoing) std::snprintf(to, sizeof(to), "@eu");
    else destinationName(message.channel, message.direct ? message.to : BROADCAST, to, sizeof(to));
    if (message.ageSeconds == MeshtasticApp::AGE_UNKNOWN) std::snprintf(age, sizeof(age), "antes");
    else formatAge(message.ageSeconds ? message.ageSeconds : 1, age, sizeof(age));
    std::snprintf(line, sizeof(line), "%s > %s  %s",
                  message.outgoing ? "eu" : message.senderName, to, age);
    text(6, y, message.outgoing ? CYAN : YELLOW, line);
    std::snprintf(line, sizeof(line), "%.38s", message.text);
    text(6, y + LINE - 1, WHITE, line);
    if (first + row == selected) display.fillRect(1, y, 3, 2 * LINE - 2, YELLOW);
  }
  footer("ENTER responder tecla=nova");
}

void drawNodes(const MeshtasticApp::Status& status) {
  size_t& selected = cursor[static_cast<size_t>(Page::Nodes)];
  if (status.nodeCount && selected >= status.nodeCount) selected = status.nodeCount - 1;
  text(2, TOP, DIM, "  Nome  Nome longo     SNR  Ouvido");
  constexpr size_t rows = 9;
  const size_t first = selected >= rows ? selected - (rows - 1) : 0;
  for (size_t row = 0; row < rows && first + row < status.nodeCount; ++row) {
    MeshtasticApp::Node node = {};
    if (!MeshtasticApp::getNode(first + row, node)) continue;
    char line[COLUMNS + 8], age[8], snr[10];
    formatAge(node.lastHeard, age, sizeof(age));
    if (node.self) std::snprintf(snr, sizeof(snr), " (eu)");
    else std::snprintf(snr, sizeof(snr), "%5.1f", node.snr);
    std::snprintf(line, sizeof(line), "%c %-5s %-12.12s %s %s",
                  first + row == selected ? '>' : ' ', node.shortName,
                  node.longName, snr, node.self ? "" : age);
    text(2, TOP + static_cast<int>(row + 1) * LINE,
         first + row == selected ? YELLOW : WHITE, line);
  }
  footer("ENTER acoes do no");
}

bool getDetailNode(MeshtasticApp::Node& node) {
  for (size_t i = 0; MeshtasticApp::getNode(i, node); ++i) {
    if (node.number == detailNode) return true;
  }
  return false;
}

void drawNodeDetails() {
  MeshtasticApp::Node node = {};
  if (!getDetailNode(node)) {
    header("Detalhes do no");
    text(2, TOP, YELLOW, "No ja nao disponivel.");
    footer("DEL voltar");
    return;
  }
  char line[COLUMNS + 8], age[12];
  std::snprintf(line, sizeof(line), "No %s", node.shortName);
  header(line);
  std::snprintf(line, sizeof(line), "%.22s !%08lx", node.longName,
                static_cast<unsigned long>(node.number));
  text(2, TOP, WHITE, line);
  formatAge(node.lastHeard, age, sizeof(age));
  if (node.self) std::snprintf(line, sizeof(line), "Este aparelho");
  else if (!node.hasSignal) std::snprintf(line, sizeof(line), "SNR: desconhecido");
  else if (node.hopsAway == 0xFF)
    std::snprintf(line, sizeof(line), "SNR: %.1f dB  saltos: ?", node.snr);
  else
    std::snprintf(line, sizeof(line), "SNR: %.1f dB  saltos: %u", node.snr,
                  static_cast<unsigned>(node.hopsAway));
  text(2, TOP + LINE, WHITE, line);
  std::snprintf(line, sizeof(line), "Ouvido: %s", node.self ? "proprio" : age);
  text(2, TOP + 2 * LINE, WHITE, line);
  if (!node.hasBattery) std::snprintf(line, sizeof(line), "Bateria: desconhecida");
  else if (node.batteryLevel > 100) std::snprintf(line, sizeof(line), "Bateria: alimentacao externa");
  else std::snprintf(line, sizeof(line), "Bateria: %lu%%", static_cast<unsigned long>(node.batteryLevel));
  text(2, TOP + 3 * LINE, WHITE, line);
  if (node.hasVoltage) std::snprintf(line, sizeof(line), "Tensao: %.2f V", node.voltage);
  else std::snprintf(line, sizeof(line), "Tensao: desconhecida");
  text(2, TOP + 4 * LINE, WHITE, line);
  if (node.hasPosition) {
    std::snprintf(line, sizeof(line), "%.5f, %.5f", node.latitude, node.longitude);
    text(2, TOP + 5 * LINE, WHITE, line);
    MeshtasticApp::Position me = {};
    if (!node.self && MeshtasticApp::getOwnPosition(me)) {
      char distance[12];
      formatDistance(distanceMeters(me.latitude, me.longitude, node.latitude, node.longitude),
                     distance, sizeof(distance));
      std::snprintf(line, sizeof(line), "Dist: %s  Rumo: %.0f graus", distance,
                    bearingDegrees(me.latitude, me.longitude, node.latitude, node.longitude));
    } else {
      std::snprintf(line, sizeof(line), "Altitude: %ld m", static_cast<long>(node.altitude));
    }
  } else {
    text(2, TOP + 5 * LINE, DIM, "Posicao nao partilhada.");
    std::snprintf(line, sizeof(line), "Distancia: desconhecida");
  }
  text(2, TOP + 6 * LINE, WHITE, line);
  bool found = false;
  MeshtasticApp::Message message = {};
  for (size_t i = 0; MeshtasticApp::getMessage(i, message); ++i) {
    if ((!message.outgoing && message.sender == node.number) ||
        (message.outgoing && message.direct && message.to == node.number)) {
      std::snprintf(line, sizeof(line), "Canal %u: %.28s",
                    static_cast<unsigned>(message.channel), message.text);
      found = true;
      break;
    }
  }
  if (!found) std::snprintf(line, sizeof(line), "Sem mensagens deste no em RAM.");
  text(2, TOP + 8 * LINE, found ? CYAN : DIM, line);
  footer(node.hasPosition ? "ENTER mapa  DEL voltar" : "DEL voltar");
}

void drawWifiView() {
  header("Wi-Fi local");
  text(2, TOP, DIM, "Pontos de acesso, sem localizacao.");
  const Sabemos::NearbyScan state = Sabemos::nearbyScanState();
  lastWifiState = state;
  if (state == Sabemos::NearbyScan::Scanning) {
    text(2, TOP + 2 * LINE, YELLOW, "A procurar redes...");
  } else if (state == Sabemos::NearbyScan::Error) {
    text(2, TOP + 2 * LINE, RED, Sabemos::nearbyScanError());
  } else if (state == Sabemos::NearbyScan::Ready) {
    Sabemos::NearbyWifi network = {};
    size_t count = 0;
    while (Sabemos::getNearbyWifi(count, network)) ++count;
    if (!count) text(2, TOP + 2 * LINE, DIM, "Nenhuma rede visivel.");
    if (count && wifiSelected >= count) wifiSelected = count - 1;
    const size_t first = wifiSelected >= 7 ? wifiSelected - 6 : 0;
    for (size_t row = 0; row < 7 && Sabemos::getNearbyWifi(first + row, network); ++row) {
      char line[COLUMNS + 8];
      std::snprintf(line, sizeof(line), "%c %.19s %d dBm C%d %s",
                    first + row == wifiSelected ? '>' : ' ', network.ssid, network.rssi,
                    network.channel, network.open ? "aberta" : "prot");
      text(2, TOP + static_cast<int>(row + 2) * LINE,
           first + row == wifiSelected ? YELLOW : WHITE, line);
    }
  } else {
    text(2, TOP + 2 * LINE, WHITE, "ENTER procura redes locais.");
    text(2, TOP + 3 * LINE, YELLOW, "Pode desligar BLE ate reiniciar.");
  }
  footer("ENTER procurar  DEL voltar");
}

void drawAudioView() {
  header("Audio Lab experimental");
  text(2, TOP, WHITE, audioWifiNotice ? AudioLabWifi::message() : AudioLab::message());
  char line[COLUMNS + 8];
  if (AudioLabWifi::state() == AudioLabWifi::State::Sending) {
    std::snprintf(line, sizeof(line), "Envio: %u%%", AudioLabWifi::progress());
    text(2, TOP + LINE, CYAN, line);
  } else if (AudioLab::state() == AudioLab::State::Recording ||
      AudioLab::state() == AudioLab::State::Playing) {
    std::snprintf(line, sizeof(line), "Progresso: %u%%", AudioLab::progress());
    text(2, TOP + LINE, CYAN, line);
  } else if (AudioLab::filename()[0]) {
    text(2, TOP + LINE, WHITE, AudioLab::filename());
  }
  std::snprintf(line, sizeof(line), "IP: %s  chave: %s", audioHost[0] ? audioHost : "-",
                audioToken[0] ? "sim" : "nao");
  text(2, TOP + 2 * LINE, DIM, line);
  text(2, TOP + 3 * LINE, CYAN, "I IP  K chave  S enviar Wi-Fi");
  text(2, TOP + 4 * LINE, YELLOW, "HTTP sem cifra; use rede segura.");
  text(2, TOP + 5 * LINE, DIM, "LoRa audio e BLE indisponiveis.");
  footer("ENTER gravar  P ouvir  DEL voltar");
}

void drawLora(const MeshtasticApp::Status& status) {
  MeshtasticApp::Settings settings = {};
  MeshtasticApp::getSettings(settings);
  char line[COLUMNS + 8];
  std::snprintf(line, sizeof(line), "Regiao: %s", status.region);
  text(2, TOP, status.regionSet ? WHITE : YELLOW, line);
  MeshtasticApp::RegionOption region = {};
  for (size_t i = 0; MeshtasticApp::getRegion(i, region); ++i) {
    if (region.code != settings.region) continue;
    std::snprintf(line, sizeof(line), "Faixa: %.3f-%.3f MHz", region.freqStart, region.freqEnd);
    text(2, TOP + LINE, WHITE, line);
    std::snprintf(line, sizeof(line), "Ciclo de emissao: %.0f%%", region.dutyCycle);
    text(2, TOP + 2 * LINE, WHITE, line);
  }
  std::snprintf(line, sizeof(line), "Pre-definicao: %s", status.preset);
  text(2, TOP + 3 * LINE, WHITE, line);
  std::snprintf(line, sizeof(line), "TX: %s  Saltos: %u", status.txEnabled ? "ativa" : "inativa",
                static_cast<unsigned>(settings.hopLimit));
  text(2, TOP + 4 * LINE, WHITE, line);
  std::snprintf(line, sizeof(line), "ChUtil: %.1f%%  AirUtilTX: %.1f%%",
                status.channelUtil, status.airUtilTx);
  text(2, TOP + 5 * LINE, WHITE, line);
  std::snprintf(line, sizeof(line), "No: !%08lx", static_cast<unsigned long>(settings.nodeNumber));
  text(2, TOP + 6 * LINE, WHITE, line);
  footer("ENTER definicoes");
}

// Nome curto do porto da aplicacao (campo "portnum" do pacote).
const char* portLabel(uint8_t portnum) {
  switch (portnum) {
    case 0: return "cifr";
    case 1: return "txt";
    case 3: return "pos";
    case 4: return "info";
    case 5: return "rota";
    case 67: return "tel";
    case 70: return "trace";
    case 71: return "vizin";
    case 73: return "mapa";
    default: return "outro";
  }
}

// Vista de pacotes LoRa: os recebidos mais recentes, com origem, destino, porto, saltos e sinal.
void drawPackets() {
  text(2, TOP, DIM, "De   Para Porto Sal   dB  SNR  ha");
  const size_t count = MeshtasticApp::packetCount();
  if (count == 0) {
    text(2, TOP + LINE, WHITE, "Ainda sem pacotes LoRa.");
    footer("chegam pela radio");
    return;
  }
  constexpr size_t ROWS = 9;
  for (size_t i = 0; i < count && i < ROWS; ++i) {
    MeshtasticApp::Packet packet = {};
    if (!MeshtasticApp::getPacket(i, packet)) continue;
    char line[COLUMNS + 8];
    const unsigned long ago = static_cast<unsigned long>((millis() - packet.atMs) / 1000);
    std::snprintf(line, sizeof(line), "%04lx %04lx %-5s %u %4d %+5.1f %lus",
                  static_cast<unsigned long>(packet.from & 0xFFFF),
                  static_cast<unsigned long>(packet.to & 0xFFFF), portLabel(packet.portnum),
                  static_cast<unsigned>(packet.hopsUsed), static_cast<int>(packet.rssi),
                  static_cast<double>(packet.snr), ago);
    text(2, TOP + static_cast<int>(i + 1) * LINE, i == 0 ? YELLOW : WHITE, line);
  }
  footer("ultimos pacotes recebidos");
}

void drawChannels() {
  size_t& selected = cursor[static_cast<size_t>(Page::Channels)];
  if (selected >= MeshtasticApp::MAX_CHANNELS) selected = MeshtasticApp::MAX_CHANNELS - 1;
  for (size_t i = 0; i < MeshtasticApp::MAX_CHANNELS; ++i) {
    MeshtasticApp::Channel channel = {};
    char line[COLUMNS + 8];
    if (!MeshtasticApp::getChannel(i, channel) ||
        channel.role == MeshtasticApp::ChannelRole::Disabled) {
      std::snprintf(line, sizeof(line), "%c %u   (livre)", i == selected ? '>' : ' ',
                    static_cast<unsigned>(i));
      text(2, TOP + static_cast<int>(i) * LINE, i == selected ? YELLOW : DIM, line);
      continue;
    }
    const char* key = !channel.encrypted ? "sem cifra"
                      : channel.defaultKey ? "chave padrao"
                                           : "chave propria";
    std::snprintf(line, sizeof(line), "%c %u %c #%-11s %s", i == selected ? '>' : ' ',
                  static_cast<unsigned>(i),
                  channel.role == MeshtasticApp::ChannelRole::Primary ? 'P' : 'S',
                  channel.name, key);
    text(2, TOP + static_cast<int>(i) * LINE, i == selected ? YELLOW : WHITE, line);
  }
  footer("ENTER acoes do canal");
}

void drawNoPosition(const MeshtasticApp::Position& me) {
  char line[COLUMNS + 8];
  text(2, TOP, YELLOW, "Sem posicao propria.");
  text(2, TOP + LINE, WHITE, "O Cap LoRa-1262 tem GNSS: va para o");
  text(2, TOP + 2 * LINE, WHITE, "exterior e espere pelo primeiro fix.");
  std::snprintf(line, sizeof(line), "Satelites em vista: %u", static_cast<unsigned>(me.satellites));
  text(2, TOP + 4 * LINE, DIM, line);
}

void drawRadar() {
  auto& display = M5Cardputer.Display;
  MeshtasticApp::Position me = {};
  if (!MeshtasticApp::getOwnPosition(me)) {
    drawNoPosition(me);
    footer("o radar precisa de GPS");
    return;
  }
  size_t withoutPosition = 0;
  const size_t count = collectPlaced(me, withoutPosition);

  // Alcance: automatico (o no mais distante cabe) ou escolhido com cima/baixo.
  double farthest = 0;
  for (size_t i = 0; i < count; ++i) farthest = std::fmax(farthest, placed[i].distance);
  radarAutoIndex = RADAR_RANGE_COUNT - 1;
  for (size_t i = 1; i < RADAR_RANGE_COUNT; ++i) {
    if (RADAR_RANGES[i] >= farthest * 1.1) {
      radarAutoIndex = i;
      break;
    }
  }
  const double range = RADAR_RANGES[radarRange ? radarRange : radarAutoIndex];

  constexpr int CX = 66, CY = 70, R = 52;
  display.drawCircle(CX, CY, R, DIM);
  display.drawCircle(CX, CY, R / 2, DIM);
  display.drawLine(CX - R, CY, CX + R, CY, DIM);
  display.drawLine(CX, CY - R, CX, CY + R, DIM);
  text(CX + 3, TOP + 1, WHITE, "N");

  // Area de alcance direto: o vizinho a 0 saltos mais distante.
  double reach = 0;
  for (size_t i = 0; i < count; ++i) {
    if (placed[i].hops == 0) reach = std::fmax(reach, placed[i].distance);
  }
  if (reach > 0) {
    const int radius = static_cast<int>(std::sqrt(std::fmin(reach / range, 1.0)) * R);
    if (radius > 2) display.drawCircle(CX, CY, radius, DARK_GREEN);
  }

  int px[MAX_PLACED], py[MAX_PLACED];
  for (size_t i = 0; i < count; ++i) {
    // Escala em raiz quadrada: os vizinhos proximos nao se amontoam no centro
    // (o anel interior fica a 1/4 do alcance).
    const double scaled = std::sqrt(std::fmin(placed[i].distance / range, 1.0)) * R;
    const double angle = toRad(placed[i].bearing);
    px[i] = CX + static_cast<int>(std::lround(scaled * std::sin(angle)));
    py[i] = CY - static_cast<int>(std::lround(scaled * std::cos(angle)));
  }
  // Rede: ligacoes diretas a mim e, para os outros, ao no mais proximo com
  // menos um salto (a rota provavel).
  for (size_t i = 0; i < count; ++i) {
    const uint8_t hops = placed[i].hops;
    if (hops == 0) {
      display.drawLine(CX, CY, px[i], py[i], DARK_GREEN);
      continue;
    }
    if (hops == 0xFF) continue;
    size_t best = MAX_PLACED;
    double bestDistance = 0;
    for (size_t j = 0; j < count; ++j) {
      if (placed[j].hops != hops - 1) continue;
      const double d = distanceMeters(placed[i].latitude, placed[i].longitude,
                                      placed[j].latitude, placed[j].longitude);
      if (best == MAX_PLACED || d < bestDistance) {
        best = j;
        bestDistance = d;
      }
    }
    if (best != MAX_PLACED) display.drawLine(px[i], py[i], px[best], py[best], DIM);
  }
  display.fillRect(CX - 2, CY - 2, 5, 5, WHITE);
  // Etiquetas so onde nao tapam outra (a lista a direita tem todos).
  int labelX[MAX_PLACED], labelY[MAX_PLACED], labelW[MAX_PLACED];
  size_t labels = 0;
  for (size_t i = 0; i < count; ++i) {
    const uint16_t color = hopColor(placed[i].hops);
    display.fillRect(px[i] - 1, py[i] - 1, 3, 3, color);
    const int w = static_cast<int>(std::strlen(placed[i].shortName)) * 6;
    int x = px[i] + 3;
    if (x + w > CX + R + 6) x = px[i] - 3 - w;
    const int y = py[i] - 8;
    bool free = !(x < CX + 4 && x + w > CX - 4 && y < CY + 4 && y + 8 > CY - 4);
    for (size_t j = 0; free && j < labels; ++j) {
      free = x + w <= labelX[j] || labelX[j] + labelW[j] <= x || y + 8 <= labelY[j] ||
             labelY[j] + 8 <= y;
    }
    if (!free) continue;
    text(x, y, color, placed[i].shortName);
    labelX[labels] = x;
    labelY[labels] = y;
    labelW[labels] = w;
    ++labels;
  }

  char line[COLUMNS + 8], distance[10];
  formatDistance(range, distance, sizeof(distance));
  std::snprintf(line, sizeof(line), "%s%s", distance, radarRange ? "" : " auto");
  text(2, TOP, DIM, line);
  formatDistance(range / 4, distance, sizeof(distance));
  text(CX + R / 2 - 4, CY + R / 2 - 4, DIM, distance);

  text(134, TOP, DIM, "No   Dist Rumo");
  constexpr size_t rows = 9;
  for (size_t i = 0; i < rows && i < count; ++i) {
    formatDistance(placed[i].distance, distance, sizeof(distance));
    std::snprintf(line, sizeof(line), "%-5.5s%5s %3d", placed[i].shortName, distance,
                  static_cast<int>(std::lround(placed[i].bearing)) % 360);
    text(134, TOP + static_cast<int>(i + 1) * LINE, hopColor(placed[i].hops), line);
  }
  if (!count) text(134, TOP + LINE, DIM, "sem nos com GPS");
  std::snprintf(line, sizeof(line), "^v alcance  %u sem GPS", static_cast<unsigned>(withoutPosition));
  footer(line);
}

// Maior zoom em que todos os nos com posicao cabem a volta do centro.
void fitMapZoom() {
  for (int zoom = 15; zoom > MAP_MIN_ZOOM; --zoom) {
    const double cx = worldX(mapLon, zoom), cy = worldY(mapLat, zoom);
    bool fits = true;
    MeshtasticApp::Node node = {};
    for (size_t i = 0; fits && MeshtasticApp::getNode(i, node); ++i) {
      if (!node.hasPosition) continue;
      fits = std::fabs(worldX(node.longitude, zoom) - cx) < 110 &&
             std::fabs(worldY(node.latitude, zoom) - cy) < MAP_HEIGHT / 2 - 6;
    }
    if (fits) {
      mapZoom = zoom;
      return;
    }
  }
  mapZoom = MAP_MIN_ZOOM;
}

bool ensureMapCenter() {
  if (mapCentered) return true;
  MeshtasticApp::Position me = {};
  MeshtasticApp::Node node = {};
  if (MeshtasticApp::getOwnPosition(me)) {
    mapLat = me.latitude;
    mapLon = me.longitude;
    mapCentered = true;
  } else {
    for (size_t i = 0; !mapCentered && MeshtasticApp::getNode(i, node); ++i) {
      if (!node.hasPosition) continue;
      mapLat = node.latitude;
      mapLon = node.longitude;
      mapCentered = true;
    }
  }
  if (mapCentered) fitMapZoom();
  return mapCentered;
}

// Mosaicos visiveis (no maximo 2x2 num ecra de 240x112).
size_t visibleTiles(TileRef* tiles, size_t capacity, double& left, double& top) {
  left = worldX(mapLon, mapZoom) - 120.0;
  top = worldY(mapLat, mapZoom) - MAP_HEIGHT / 2.0;
  const int limit = 1 << mapZoom;
  size_t count = 0;
  for (int ty = static_cast<int>(std::floor(top / 256));
       ty <= static_cast<int>(std::floor((top + MAP_HEIGHT - 1) / 256)); ++ty) {
    for (int tx = static_cast<int>(std::floor(left / 256));
         tx <= static_cast<int>(std::floor((left + 239) / 256)); ++tx) {
      if (tx < 0 || ty < 0 || tx >= limit || ty >= limit || count >= capacity) continue;
      tiles[count++] = {mapZoom, tx, ty};
    }
  }
  return count;
}

void drawMap() {
  auto& display = M5Cardputer.Display;
  if (!ensureMapCenter()) {
    text(2, TOP, YELLOW, "Ainda nao ha posicoes.");
    text(2, TOP + LINE, WHITE, "Espere pelo GPS ou por nos que");
    text(2, TOP + 2 * LINE, WHITE, "partilhem a posicao.");
    footer("sem posicoes");
    return;
  }
  double left = 0, top = 0;
  TileRef tiles[MAX_DOWNLOADS];
  const size_t count = visibleTiles(tiles, MAX_DOWNLOADS, left, top);
  size_t drawn = 0;
  for (size_t i = 0; i < count; ++i) {
    const int sx = static_cast<int>(std::lround(tiles[i].x * 256.0 - left));
    const int sy = MAP_TOP + static_cast<int>(std::lround(tiles[i].y * 256.0 - top));
    if (MeshtasticApp::drawMapTile(tiles[i].zoom, tiles[i].x, tiles[i].y, sx, sy, MAP_TOP,
                                   MAP_HEIGHT)) {
      ++drawn;
    } else {
      // Sem mosaico: so os limites, para se perceber a grelha do mapa.
      if (sx > 0) display.drawLine(sx, MAP_TOP, sx, MAP_TOP + MAP_HEIGHT - 1, DIM);
      if (sy > MAP_TOP) display.drawLine(0, sy, 239, sy, DIM);
    }
  }

  // Nos com posicao por cima do mapa.
  MeshtasticApp::Node node = {};
  for (size_t i = 0; MeshtasticApp::getNode(i, node); ++i) {
    if (!node.hasPosition) continue;
    const int x = static_cast<int>(std::lround(worldX(node.longitude, mapZoom) - left));
    const int y = MAP_TOP + static_cast<int>(std::lround(worldY(node.latitude, mapZoom) - top));
    if (x < 0 || x >= 240 || y < MAP_TOP || y >= MAP_TOP + MAP_HEIGHT) continue;
    if (node.self) {
      display.drawLine(x - 4, y, x + 4, y, WHITE);
      display.drawLine(x, y - 4, x, y + 4, WHITE);
      continue;
    }
    display.fillRect(x - 2, y - 2, 5, 5, BLACK);
    display.fillRect(x - 1, y - 1, 3, 3, hopColor(node.hopsAway));
    if (y - 7 >= MAP_TOP) text(x + 4, y - 7, hopColor(node.hopsAway), node.shortName);
  }

  // Escala: o maior comprimento "redondo" que cabe em 60 px.
  const double metersPerPixel =
      156543.03392 * std::cos(toRad(mapLat)) / static_cast<double>(1L << mapZoom);
  const double steps[] = {10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000,
                          20000, 50000, 100000, 200000, 500000, 1000000};
  double scale = steps[0];
  for (double step : steps) {
    if (step / metersPerPixel <= 60) scale = step;
  }
  const int scalePx = static_cast<int>(scale / metersPerPixel);
  const int scaleY = MAP_TOP + MAP_HEIGHT - 4;
  display.drawLine(4, scaleY, 4 + scalePx, scaleY, WHITE);
  display.drawLine(4, scaleY - 3, 4, scaleY, WHITE);
  display.drawLine(4 + scalePx, scaleY - 3, 4 + scalePx, scaleY, WHITE);
  char line[COLUMNS + 8], distance[10];
  formatDistance(scale, distance, sizeof(distance));
  text(8 + scalePx, scaleY - 7, WHITE, distance);

  std::snprintf(line, sizeof(line), "z%d", mapZoom);
  text(2, MAP_TOP + 2, WHITE, line);
  // Atribuicao exigida pela licenca ODbL dos dados OpenStreetMap.
  text(240 - 17 * 6 - 1, MAP_TOP + MAP_HEIGHT - LINE, WHITE, "(c) OpenStreetMap");

  if (downloading) {
    footer("a descarregar mosaicos...");
  } else if (!drawn) {
    footer("ENTER > Descarregar vista");
  } else {
    footer("^v zoom  WASD mover");
  }
}

void drawMemory() {
  auto& display = M5Cardputer.Display;
  MeshtasticApp::Memory memory = {};
  MeshtasticApp::getMemory(memory);
  char line[COLUMNS + 8];
  const unsigned long kb = 1024;
  std::snprintf(line, sizeof(line), "RAM livre: %lu KB de %lu KB",
                static_cast<unsigned long>(memory.freeHeap / kb),
                static_cast<unsigned long>(memory.totalHeap / kb));
  text(2, TOP, WHITE, line);
  const int barW = 236;
  display.drawRect(2, TOP + LINE, barW, 7, WHITE);
  if (memory.totalHeap) {
    const uint32_t used = memory.totalHeap - memory.freeHeap;
    const int fill = static_cast<int>(static_cast<uint64_t>(barW - 2) * used / memory.totalHeap);
    const uint16_t color = memory.freeHeap < MeshtasticApp::LOW_HEAP_WARNING ? RED
                           : memory.freeHeap < 32 * kb                      ? YELLOW
                                                                            : GREEN;
    if (fill > 0) display.fillRect(3, TOP + LINE + 1, fill, 5, color);
  }
  std::snprintf(line, sizeof(line), "Minimo: %lu KB  Maior bloco: %lu KB",
                static_cast<unsigned long>(memory.minFreeHeap / kb),
                static_cast<unsigned long>(memory.largestBlock / kb));
  text(2, TOP + 2 * LINE, WHITE, line);
  std::snprintf(line, sizeof(line), "Nos: %u/%u (tabela %lu KB)",
                static_cast<unsigned>(memory.nodesUsed), static_cast<unsigned>(memory.nodesMax),
                static_cast<unsigned long>(memory.nodeTableBytes / kb));
  text(2, TOP + 3 * LINE, WHITE, line);
  MeshtasticApp::ArchiveStatus archive = {};
  MeshtasticApp::getArchiveStatus(archive);
  char saved[20];
  if (!archive.available) std::snprintf(saved, sizeof(saved), "sem microSD");
  else if (archive.pending) std::snprintf(saved, sizeof(saved), "a gravar %u", static_cast<unsigned>(archive.pending));
  else std::snprintf(saved, sizeof(saved), "no microSD");
  std::snprintf(line, sizeof(line), "Mensagens: %u/%u RAM, %s",
                static_cast<unsigned>(MeshtasticApp::messageCount()),
                static_cast<unsigned>(MeshtasticApp::MAX_MESSAGES), saved);
  text(2, TOP + 4 * LINE, WHITE, line);
  if (memory.sketchCapacity) {
    std::snprintf(line, sizeof(line), "Firmware: %.2f de %.2f MB (%u%%)",
                  memory.sketchBytes / 1048576.0, memory.sketchCapacity / 1048576.0,
                  static_cast<unsigned>(100ULL * memory.sketchBytes / memory.sketchCapacity));
    text(2, TOP + 5 * LINE, WHITE, line);
  }
  const bool png = memory.largestBlock >= MeshtasticApp::MIN_BLOCK_PNG;
  const bool https = memory.largestBlock >= MeshtasticApp::MIN_BLOCK_HTTPS;
  std::snprintf(line, sizeof(line), "Mapa PNG: %s  HTTPS: %s", png ? "ok" : "falta RAM",
                https ? "ok" : "falta RAM");
  text(2, TOP + 6 * LINE, png && https ? GREEN : YELLOW, line);
  if (memory.freeHeap < MeshtasticApp::LOW_HEAP_WARNING) {
    text(2, TOP + 8 * LINE, RED, "Memoria baixa: apague nos/mensagens.");
  }
  footer("ENTER limpar memoria");
}

void drawActionMenu() {
  auto& display = M5Cardputer.Display;
  const size_t visible = menuCount < MENU_ROWS ? menuCount : MENU_ROWS;
  const int boxW = 176;
  const int boxH = HEADER_HEIGHT + static_cast<int>(visible) * LINE + 4;
  const int boxX = (display.width() - boxW) / 2;
  const int boxY = (display.height() - boxH) / 2;
  display.fillRect(boxX, boxY, boxW, boxH, BLACK);
  display.drawRect(boxX, boxY, boxW, boxH, WHITE);
  display.fillRect(boxX + 1, boxY + 1, boxW - 2, HEADER_HEIGHT - 1, YELLOW);
  display.setTextColor(BLACK, YELLOW);
  display.setCursor(boxX + (boxW - static_cast<int>(std::strlen(menuTitle)) * 6) / 2, boxY + 3);
  display.print(menuTitle);
  const size_t first = menuCursor >= visible ? menuCursor - (visible - 1) : 0;
  for (size_t row = 0; row < visible; ++row) {
    const MenuItem& item = menu[first + row];
    char line[32];
    const bool selected = first + row == menuCursor;
    if (selected) std::snprintf(line, sizeof(line), "> %s <", item.label);
    else std::snprintf(line, sizeof(line), "%s", item.label);
    const int width = static_cast<int>(std::strlen(line)) * 6;
    text(boxX + (boxW - width) / 2, boxY + HEADER_HEIGHT + 2 + static_cast<int>(row) * LINE,
         selected ? YELLOW : WHITE, line);
  }
}

void drawInput() {
  const char* title = "Nova mensagem";
  const char* hint = "TAB destino ENTER envia DEL apaga";
  if (inputKind == Input::LongName) { title = "Nome longo"; hint = "ENTER gravar (ate 39)"; }
  else if (inputKind == Input::ShortName) { title = "Nome curto"; hint = "ENTER gravar (ate 4)"; }
  else if (inputKind == Input::ChannelName) { title = "Novo canal"; hint = "ENTER criar (ate 11)"; }
  else if (inputKind == Input::AudioHost) { title = "IP do computador"; hint = "ENTER guardar  DEL apaga"; }
  else if (inputKind == Input::AudioToken) { title = "Chave Audio Lab"; hint = "32 hex  ENTER guardar"; }
  header(title);
  char line[COLUMNS + 8];
  if (inputKind == Input::Message) {
    char to[16];
    destinationName(destChannel, destNode, to, sizeof(to));
    std::snprintf(line, sizeof(line), "Para: %s", to);
    text(2, TOP, CYAN, line);
  }
  // Quebra o texto em linhas de 38 colunas.
  size_t offset = 0;
  int y = TOP + LINE + 4;
  do {
    if (inputKind == Input::AudioToken) {
      const size_t count = inputLength - offset < 38 ? inputLength - offset : 38;
      std::memset(line, '*', count);
      line[count] = '\0';
    } else {
      std::snprintf(line, sizeof(line), "%.38s", input + offset);
    }
    text(2, y, WHITE, line);
    offset += 38;
    y += LINE;
  } while (offset < inputLength && y < BOTTOM - LINE);
  std::snprintf(line, sizeof(line), "%u/%u", static_cast<unsigned>(inputLength),
                static_cast<unsigned>(MeshtasticApp::TEXT_CAPACITY));
  text(240 - 2 - static_cast<int>(std::strlen(line)) * 6, BOTTOM - LINE, DIM, line);
  footer(hint);
}

uint32_t mix(uint32_t hash, uint32_t value) {
  hash ^= value;
  return hash * 16777619u;
}

// Resumo do que a pagina mostra. O ciclo so redesenha quando muda: limpar
// e desenhar o ecra inteiro a cada segundo fazia-o piscar no aparelho.
uint32_t contentSignature() {
  uint32_t hash = 2166136261u;
  hash = mix(hash, static_cast<uint32_t>(page));
  hash = mix(hash, static_cast<uint32_t>(mode));
  // Um aviso que expirou tem de sair do rodape.
  const bool noticeShown = notice[0] && static_cast<int32_t>(millis() - noticeUntil) < 0;
  hash = mix(hash, noticeShown ? 1 + static_cast<uint32_t>(std::strlen(notice)) : 0);
  if (page != Page::Map) hash = mix(hash, millis() / 60000);
  const int batteryPercent = [] {
    AppTask::BusGuard bus;  // I2C partilhado com o teclado e o IMU
    return static_cast<int>(M5.Power.getBatteryLevel());
  }();
  hash = mix(hash, static_cast<uint32_t>(batteryPercent));
  MeshtasticApp::Status status = {};
  const bool up = MeshtasticApp::getStatus(status);
  hash = mix(hash, up);
  if (!up) return hash;
  hash = mix(hash, status.nodeCount);
  hash = mix(hash, status.unread);
  hash = mix(hash, MeshtasticApp::messageCount());
  hash = mix(hash, status.regionSet | status.radioReady << 1 | status.txEnabled << 2 |
                       status.rebootPending << 3 | status.bluetoothEnabled << 4);
  hash = mix(hash, static_cast<uint32_t>(status.channelUtil));
  hash = mix(hash, static_cast<uint32_t>(status.airUtilTx * 10));
  if (page == Page::Packets) {
    // Redesenha quando chega um pacote novo (o registo tem tamanho fixo, por isso so a contagem nao chega).
    MeshtasticApp::Packet newest = {};
    hash = mix(hash, MeshtasticApp::packetCount());
    if (MeshtasticApp::getPacket(0, newest)) hash = mix(hash, newest.atMs);
  }
  if (page == Page::Radar || page == Page::Nodes || page == Page::Map) {
    MeshtasticApp::Position me = {};
    hash = mix(hash, MeshtasticApp::getOwnPosition(me));
    hash = mix(hash, me.satellites);
    hash = mix(hash, static_cast<uint32_t>(static_cast<int32_t>(me.latitude * 10000)));
    hash = mix(hash, static_cast<uint32_t>(static_cast<int32_t>(me.longitude * 10000)));
    MeshtasticApp::Node node = {};
    for (size_t i = 0; MeshtasticApp::getNode(i, node); ++i) {
      hash = mix(hash, node.number);
      hash = mix(hash, node.hopsAway);
      hash = mix(hash, static_cast<uint32_t>(static_cast<int32_t>(node.snr * 10)));
      hash = mix(hash, node.hasPosition);
      hash = mix(hash, static_cast<uint32_t>(static_cast<int32_t>(node.latitude * 10000)));
      hash = mix(hash, static_cast<uint32_t>(static_cast<int32_t>(node.longitude * 10000)));
    }
  } else if (page == Page::Memory) {
    hash = mix(hash, millis() / 10000);  // numeros da RAM: de 10 em 10 s
  }
  return hash;
}

void draw() {
  lastDraw = millis();
  lastSignature = contentSignature();
  if (mode == Mode::NodeDetails) {
    drawNodeDetails();
    return;
  }
  if (mode == Mode::WifiView) {
    drawWifiView();
    return;
  }
  if (mode == Mode::AudioView) {
    drawAudioView();
    return;
  }
  // O menu Destino abre-se por cima do ecra de escrita.
  if (mode == Mode::Input || (mode == Mode::Menu && menuReturn == Mode::Input)) {
    drawInput();
    if (mode == Mode::Menu) drawActionMenu();
    return;
  }
  MeshtasticApp::Status status = {};
  const bool up = MeshtasticApp::getStatus(status);
  if (up && page == Page::Messages) {
    MeshtasticApp::markRead();
    status.unread = 0;
    lastUnread = 0;
  }
  char title[24];
  if (status.unread) {
    std::snprintf(title, sizeof(title), "%s *%u", PAGE_NAMES[static_cast<size_t>(page)],
                  static_cast<unsigned>(status.unread));
  } else {
    std::snprintf(title, sizeof(title), "%s", PAGE_NAMES[static_cast<size_t>(page)]);
  }
  header(title);
  if (!up) {
    text(2, TOP, RED, "Core Meshtastic indisponivel.");
    text(2, TOP + LINE, WHITE, "Reinicie e verifique o CAP.");
    footer("DEL menu");
    return;
  }
  switch (page) {
    case Page::Home: drawHome(status); break;
    case Page::Messages: drawMessages(); break;
    case Page::Nodes: drawNodes(status); break;
    case Page::Radar: drawRadar(); break;
    case Page::Map: drawMap(); break;
    case Page::Lora: drawLora(status); break;
    case Page::Packets: drawPackets(); break;
    case Page::Memory: drawMemory(); break;
    case Page::Channels: drawChannels(); break;
    default: break;
  }
  pageDots();
  if (mode == Mode::Menu) drawActionMenu();
}

// --- Menus -----------------------------------------------------------------

void beginMenu(const char* title, Mode returnTo = Mode::Pages) {
  std::snprintf(menuTitle, sizeof(menuTitle), "%s", title);
  menuCount = 0;
  menuCursor = 0;
  menuReturn = returnTo;
  mode = Mode::Menu;
}

void addItem(const char* label, Tag tag, uint32_t value = 0) {
  if (menuCount >= MAX_MENU) return;
  MenuItem& item = menu[menuCount++];
  std::snprintf(item.label, sizeof(item.label), "%s", label);
  item.tag = tag;
  item.value = value;
}

void openSettingsMenu() {
  MeshtasticApp::Settings settings = {};
  MeshtasticApp::getSettings(settings);
  beginMenu("Definicoes");
  addItem("Back", Tag::Back);
  addItem("Regiao LoRa", Tag::Action, ActRegion);
  addItem("Pre-definicao", Tag::Action, ActPreset);
  addItem(settings.txEnabled ? "Desativar TX" : "Ativar TX", Tag::Action, ActTx);
  addItem("Limite de saltos", Tag::Action, ActHops);
  addItem("Nome longo", Tag::Action, ActLongName);
  addItem("Nome curto", Tag::Action, ActShortName);
  addItem("Canais", Tag::Action, ActChannels);
  addItem("Nova mensagem", Tag::Action, ActNewMessage);
  addItem("Audio Lab", Tag::Action, ActAudioLab);
}

void openRegionMenu() {
  MeshtasticApp::Settings settings = {};
  MeshtasticApp::getSettings(settings);
  beginMenu("Regiao LoRa", Mode::Menu);
  addItem("Back", Tag::Back);
  MeshtasticApp::RegionOption region = {};
  for (size_t i = 0; MeshtasticApp::getRegion(i, region); ++i) {
    addItem(region.name, Tag::Region, region.code);
    if (region.code == settings.region) menuCursor = menuCount - 1;
  }
}

void openPresetMenu() {
  MeshtasticApp::Settings settings = {};
  MeshtasticApp::getSettings(settings);
  beginMenu("Pre-definicao", Mode::Menu);
  addItem("Back", Tag::Back);
  for (const auto& preset : MeshtasticApp::PRESETS) {
    addItem(preset.name, Tag::Preset, preset.code);
    if (preset.code == settings.modemPreset) menuCursor = menuCount - 1;
  }
}

void openHopsMenu() {
  MeshtasticApp::Settings settings = {};
  MeshtasticApp::getSettings(settings);
  beginMenu("Limite de saltos", Mode::Menu);
  addItem("Back", Tag::Back);
  for (uint32_t hops = 1; hops <= 7; ++hops) {
    char label[4];
    std::snprintf(label, sizeof(label), "%u", static_cast<unsigned>(hops));
    addItem(label, Tag::Hops, hops);
    if (hops == settings.hopLimit) menuCursor = menuCount - 1;
  }
}

void openDestinationMenu() {
  beginMenu("Destino", Mode::Input);
  MeshtasticApp::Channel channel = {};
  for (size_t i = 0; i < MeshtasticApp::MAX_CHANNELS; ++i) {
    if (!MeshtasticApp::getChannel(i, channel) ||
        channel.role == MeshtasticApp::ChannelRole::Disabled) continue;
    char label[16];
    std::snprintf(label, sizeof(label), "#%s", channel.name);
    addItem(label, Tag::DestChannel, static_cast<uint32_t>(i));
    if (destNode == BROADCAST && destChannel == i) menuCursor = menuCount - 1;
  }
  MeshtasticApp::Node node = {};
  for (size_t i = 0; MeshtasticApp::getNode(i, node); ++i) {
    if (node.self) continue;
    char label[26];
    std::snprintf(label, sizeof(label), "@%s %.12s", node.shortName, node.longName);
    addItem(label, Tag::DestNode, node.number);
    if (destNode == node.number) menuCursor = menuCount - 1;
  }
}

void startInput(Input kind, const char* initial = "") {
  inputKind = kind;
  std::snprintf(input, sizeof(input), "%s", initial);
  inputLength = std::strlen(input);
  mode = Mode::Input;
}

void startMessage(uint8_t channel, uint32_t node, char first = 0) {
  destChannel = channel;
  destNode = node;
  const char initial[2] = {first, '\0'};
  startInput(Input::Message, initial);
}

void startDownload() {
  double left = 0, top = 0;
  TileRef tiles[MAX_DOWNLOADS];
  if (!ensureMapCenter()) {
    setNotice("Sem posicao para o mapa.");
    return;
  }
  const size_t count = visibleTiles(tiles, MAX_DOWNLOADS, left, top);
  downloadCount = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!MeshtasticApp::hasMapTile(tiles[i].zoom, tiles[i].x, tiles[i].y)) {
      downloadQueue[downloadCount++] = tiles[i];
    }
  }
  if (!downloadCount) {
    setNotice("Mosaicos ja estao no microSD.");
    return;
  }
  downloadNext = 0;
  downloadOk = 0;
  downloading = true;
  downloadWaitStart = millis();
  // Com Meshtastic o Wi-Fi so liga quando uma app o pede (desliga o BLE).
  Sabemos::autoConnectSaved();
  setNotice("A ligar Wi-Fi...", 20000);
}

// Um mosaico por volta do ciclo, para o ecra e o radio continuarem vivos.
void stepDownload() {
  if (!downloading) return;
  if (!MeshtasticApp::wifiReady()) {
    if (static_cast<uint32_t>(millis() - downloadWaitStart) > 20000) {
      downloading = false;
      setNotice("Sem Wi-Fi: ligue em Sabemos.", 5000);
      draw();
    }
    return;
  }
  const TileRef& tile = downloadQueue[downloadNext];
  char result[48] = {};
  if (MeshtasticApp::downloadMapTile(tile.zoom, tile.x, tile.y, result, sizeof(result))) {
    ++downloadOk;
  }
  ++downloadNext;
  char line[sizeof(notice)];
  if (downloadNext >= downloadCount) {
    downloading = false;
    if (downloadOk == downloadCount) {
      std::snprintf(line, sizeof(line), "%u mosaico(s) guardado(s).",
                    static_cast<unsigned>(downloadOk));
    } else {
      std::snprintf(line, sizeof(line), "%u/%u: %s", static_cast<unsigned>(downloadOk),
                    static_cast<unsigned>(downloadCount), result);
    }
  } else {
    std::snprintf(line, sizeof(line), "Mosaico %u/%u...", static_cast<unsigned>(downloadNext + 1),
                  static_cast<unsigned>(downloadCount));
  }
  setNotice(line, 6000);
  draw();
}

void centerOnNextNode() {
  MeshtasticApp::Node node = {};
  size_t positioned = 0;
  for (size_t i = 0; MeshtasticApp::getNode(i, node); ++i) {
    if (!node.self && node.hasPosition) ++positioned;
  }
  if (!positioned) {
    setNotice("Nenhum no partilha a posicao.");
    return;
  }
  const size_t wanted = mapNodeCursor++ % positioned;
  size_t seen = 0;
  for (size_t i = 0; MeshtasticApp::getNode(i, node); ++i) {
    if (node.self || !node.hasPosition) continue;
    if (seen++ != wanted) continue;
    mapLat = node.latitude;
    mapLon = node.longitude;
    mapCentered = true;
    char line[sizeof(notice)];
    std::snprintf(line, sizeof(line), "Centrado em %s", node.shortName);
    setNotice(line);
    return;
  }
}

void runAction(uint32_t action) {
  char result[48] = {};
  MeshtasticApp::Settings settings = {};
  MeshtasticApp::getSettings(settings);
  switch (action) {
    case ActRegion: openRegionMenu(); return;
    case ActPreset: openPresetMenu(); return;
    case ActHops: openHopsMenu(); return;
    case ActTx:
      MeshtasticApp::setTxEnabled(!settings.txEnabled, result, sizeof(result));
      break;
    case ActLongName: startInput(Input::LongName, settings.longName); return;
    case ActShortName: startInput(Input::ShortName, settings.shortName); return;
    case ActChannels: page = Page::Channels; break;
    case ActNewMessage: startMessage(0, BROADCAST); return;
    case ActNewChannel: startInput(Input::ChannelName); return;
    case ActUseChannel:
      startMessage(static_cast<uint8_t>(cursor[static_cast<size_t>(Page::Channels)]), BROADCAST);
      return;
    case ActDeleteChannel:
      MeshtasticApp::deleteChannel(cursor[static_cast<size_t>(Page::Channels)], result,
                                   sizeof(result));
      break;
    case ActDirect: {
      MeshtasticApp::Node node = {};
      if (MeshtasticApp::getNode(cursor[static_cast<size_t>(Page::Nodes)], node) && !node.self) {
        startMessage(0, node.number);
        return;
      }
      std::snprintf(result, sizeof(result), "Escolha outro no.");
      break;
    }
    case ActReply: {
      MeshtasticApp::Message message = {};
      if (MeshtasticApp::getMessage(cursor[static_cast<size_t>(Page::Messages)], message)) {
        if (message.outgoing) startMessage(message.channel, message.direct ? message.to : BROADCAST);
        else startMessage(message.channel, message.direct ? message.sender : BROADCAST);
        return;
      }
      break;
    }
    case ActCenterMe: {
      MeshtasticApp::Position me = {};
      if (MeshtasticApp::getOwnPosition(me)) {
        mapLat = me.latitude;
        mapLon = me.longitude;
        mapCentered = true;
      } else {
        std::snprintf(result, sizeof(result), "Sem posicao propria (GPS).");
      }
      break;
    }
    case ActNextNode: centerOnNextNode(); break;
    case ActNodeDetails: {
      MeshtasticApp::Node node = {};
      if (MeshtasticApp::getNode(cursor[static_cast<size_t>(Page::Nodes)], node)) {
        detailNode = node.number;
        mode = Mode::NodeDetails;
        return;
      }
      std::snprintf(result, sizeof(result), "No indisponivel.");
      break;
    }
    case ActNearbyWifi:
      wifiSelected = 0;
      mode = Mode::WifiView;
      return;
    case ActAudioLab:
      mode = Mode::AudioView;
      return;
    case ActZoomIn: if (mapZoom < MAP_MAX_ZOOM) ++mapZoom; break;
    case ActZoomOut: if (mapZoom > MAP_MIN_ZOOM) --mapZoom; break;
    case ActDownloadTiles: startDownload(); break;
    case ActRadarAuto: radarRange = 0; break;
    case ActOpenMap: page = Page::Map; break;
    case ActClearMessages:
      MeshtasticApp::clearMessages();
      std::snprintf(result, sizeof(result), "Mensagens apagadas.");
      break;
    case ActResetNodesAsk:
      beginMenu("Apagar todos os nos?");
      addItem("Back", Tag::Back);
      addItem("Sim, apagar", Tag::Action, ActResetNodes);
      return;
    case ActResetNodes:
      MeshtasticApp::resetNodes(result, sizeof(result));
      cursor[static_cast<size_t>(Page::Nodes)] = 0;
      break;
    default: break;
  }
  mode = Mode::Pages;
  if (result[0]) setNotice(result);
}

void selectMenuItem() {
  if (menuCursor >= menuCount) return;
  const MenuItem item = menu[menuCursor];
  char result[48] = {};
  switch (item.tag) {
    case Tag::Back:
      if (menuReturn == Mode::Menu) openSettingsMenu();
      else mode = menuReturn;
      return;
    case Tag::Action: runAction(item.value); return;
    case Tag::Region:
      MeshtasticApp::setRegion(static_cast<uint8_t>(item.value), result, sizeof(result));
      break;
    case Tag::Preset:
      MeshtasticApp::setModemPreset(static_cast<uint8_t>(item.value), result, sizeof(result));
      break;
    case Tag::Hops:
      MeshtasticApp::setHopLimit(static_cast<uint8_t>(item.value), result, sizeof(result));
      break;
    case Tag::DestChannel:
      destChannel = static_cast<uint8_t>(item.value);
      destNode = BROADCAST;
      mode = Mode::Input;
      return;
    case Tag::DestNode:
      destNode = item.value;
      destChannel = 0;
      mode = Mode::Input;
      return;
  }
  mode = Mode::Pages;
  if (result[0]) setNotice(result, 5000);
}

void openPageMenu() {
  switch (page) {
    case Page::Messages:
      beginMenu("Mensagem");
      addItem("Back", Tag::Back);
      if (MeshtasticApp::messageCount()) addItem("Responder", Tag::Action, ActReply);
      addItem("Nova mensagem", Tag::Action, ActNewMessage);
      break;
    case Page::Nodes: {
      MeshtasticApp::Node node = {};
      MeshtasticApp::getNode(cursor[static_cast<size_t>(Page::Nodes)], node);
      char title[24];
      std::snprintf(title, sizeof(title), "No %s", node.shortName);
      beginMenu(title);
      addItem("Back", Tag::Back);
      if (!node.self) addItem("Mensagem direta", Tag::Action, ActDirect);
      addItem("Detalhes do no", Tag::Action, ActNodeDetails);
      addItem("Wi-Fi local", Tag::Action, ActNearbyWifi);
      break;
    }
    case Page::Channels: {
      MeshtasticApp::Channel channel = {};
      MeshtasticApp::getChannel(cursor[static_cast<size_t>(Page::Channels)], channel);
      beginMenu("Canal");
      addItem("Back", Tag::Back);
      if (channel.role != MeshtasticApp::ChannelRole::Disabled) {
        addItem("Enviar neste canal", Tag::Action, ActUseChannel);
      }
      addItem("Novo canal", Tag::Action, ActNewChannel);
      if (channel.role == MeshtasticApp::ChannelRole::Secondary) {
        addItem("Apagar canal", Tag::Action, ActDeleteChannel);
      }
      break;
    }
    case Page::Radar:
      beginMenu("Radar");
      addItem("Back", Tag::Back);
      addItem("Alcance automatico", Tag::Action, ActRadarAuto);
      addItem("Abrir mapa", Tag::Action, ActOpenMap);
      break;
    case Page::Map:
      beginMenu("Mapa");
      addItem("Back", Tag::Back);
      addItem("Centrar em mim", Tag::Action, ActCenterMe);
      addItem("Proximo no", Tag::Action, ActNextNode);
      addItem("Aproximar", Tag::Action, ActZoomIn);
      addItem("Afastar", Tag::Action, ActZoomOut);
      addItem("Descarregar vista", Tag::Action, ActDownloadTiles);
      break;
    case Page::Memory:
      beginMenu("Memoria");
      addItem("Back", Tag::Back);
      addItem("Apagar mensagens", Tag::Action, ActClearMessages);
      addItem("Apagar nos", Tag::Action, ActResetNodesAsk);
      break;
    default: openSettingsMenu(); break;
  }
}

void submitInput() {
  char result[48] = {};
  bool ok = false;
  if (inputKind == Input::AudioHost || inputKind == Input::AudioToken) {
    if (inputKind == Input::AudioHost) {
      if (inputLength < sizeof(audioHost)) {
        std::memcpy(audioHost, input, inputLength + 1);
        ok = true;
      }
    } else if (inputLength == 32) {
      ok = true;
      for (size_t i = 0; i < inputLength; ++i) {
        if (input[i] >= 'A' && input[i] <= 'F') input[i] += 'a' - 'A';
        if (!((input[i] >= '0' && input[i] <= '9') ||
              (input[i] >= 'a' && input[i] <= 'f'))) ok = false;
      }
      if (ok) std::memcpy(audioToken, input, sizeof(audioToken));
    }
    if (!ok) {
      setNotice(inputKind == Input::AudioHost ? "IP demasiado longo." : "Chave: 32 digitos hex.");
      return;
    }
    std::memset(input, 0, sizeof(input));
    inputLength = 0;
    audioWifiNotice = false;
    mode = Mode::AudioView;
    return;
  }
  switch (inputKind) {
    case Input::Message:
      ok = MeshtasticApp::sendText(input, destChannel, destNode, result, sizeof(result));
      if (ok) {
        page = Page::Messages;
        cursor[static_cast<size_t>(Page::Messages)] = 0;
        if (Speech::enabled()) Speech::say("mensagem enviada");
        else MeshSounds::play(MeshSounds::Evento::Enviada);
      }
      break;
    case Input::LongName:
      ok = MeshtasticApp::setOwner(input, nullptr, result, sizeof(result));
      break;
    case Input::ShortName:
      if (inputLength > 4) {
        std::snprintf(result, sizeof(result), "Nome curto: ate 4 caracteres.");
        break;
      }
      ok = MeshtasticApp::setOwner(nullptr, input, result, sizeof(result));
      break;
    case Input::ChannelName:
      ok = MeshtasticApp::addChannel(input, result, sizeof(result));
      if (ok) page = Page::Channels;
      break;
    case Input::AudioHost:
    case Input::AudioToken: break;
  }
  setNotice(result);
  // Num erro de envio o texto fica guardado: TAB/ENTER voltam a tentar.
  if (ok || inputKind != Input::Message) {
    inputLength = 0;
    input[0] = '\0';
  }
  mode = Mode::Pages;
}

void exitApp() {
  close();
  showMenu();
}

}  // namespace

bool wantsTextInput() { return mode == Mode::Input; }

void handleMeshtasticKey(char key) {
  if (mode == Mode::Input) {
    if (key >= 32 && key <= 126 && inputLength < MeshtasticApp::TEXT_CAPACITY) {
      input[inputLength++] = key;
      input[inputLength] = '\0';
    }
    draw();
    return;
  }
  if (mode == Mode::Menu) return;
  if (page == Page::Map && mapCentered) {
    double dx = 0, dy = 0;
    if (key == 'w' || key == 'W') dy = -56;
    else if (key == 's' || key == 'S') dy = 56;
    else if (key == 'a' || key == 'A') dx = -80;
    else if (key == 'd' || key == 'D') dx = 80;
    if (dx != 0 || dy != 0) {
      const double scale = 256.0 * static_cast<double>(1L << mapZoom);
      const double x = worldX(mapLon, mapZoom) + dx;
      const double y = worldY(mapLat, mapZoom) + dy;
      mapLon = x / scale * 360.0 - 180.0;
      mapLat = std::atan(std::sinh(PI_D * (1 - 2 * y / scale))) * 180.0 / PI_D;
      draw();
      return;
    }
  }
  // Como no firmware oficial: qualquer tecla numa pagina comeca uma mensagem
  // (na pagina Nos, uma mensagem direta ao no selecionado).
  if (key > 32 && key <= 126) {
    MeshtasticApp::Node node = {};
    if (page == Page::Nodes &&
        MeshtasticApp::getNode(cursor[static_cast<size_t>(Page::Nodes)], node) && !node.self) {
      startMessage(0, node.number, key);
    } else {
      startMessage(0, BROADCAST, key);
    }
    draw();
  }
}

void handleDirection(Direction direction) {
  if (mode == Mode::WifiView) {
    if (direction == Direction::Up && wifiSelected) --wifiSelected;
    if (direction == Direction::Down) {
      Sabemos::NearbyWifi network = {};
      if (Sabemos::getNearbyWifi(wifiSelected + 1, network)) ++wifiSelected;
    }
    draw();
    return;
  }
  if (mode == Mode::Menu) {
    if (!menuCount) return;
    if (direction == Direction::Up) menuCursor = menuCursor ? menuCursor - 1 : menuCount - 1;
    else if (direction == Direction::Down) menuCursor = (menuCursor + 1) % menuCount;
    draw();
    return;
  }
  if (mode != Mode::Pages) return;
  size_t& index = cursor[static_cast<size_t>(page)];
  switch (direction) {
    case Direction::Left:
      page = static_cast<Page>((static_cast<size_t>(page) + PAGE_COUNT - 1) % PAGE_COUNT);
      break;
    case Direction::Right:
      page = static_cast<Page>((static_cast<size_t>(page) + 1) % PAGE_COUNT);
      break;
    case Direction::Up:
      if (page == Page::Radar) {
        const size_t current = radarRange ? radarRange : radarAutoIndex;
        radarRange = current > 1 ? current - 1 : 1;
      } else if (page == Page::Map) {
        if (mapZoom < MAP_MAX_ZOOM) ++mapZoom;
      } else if (index) {
        --index;
      }
      break;
    case Direction::Down: {
      if (page == Page::Radar) {
        const size_t current = radarRange ? radarRange : radarAutoIndex;
        radarRange = current + 1 < RADAR_RANGE_COUNT ? current + 1 : current;
        break;
      }
      if (page == Page::Map) {
        if (mapZoom > MAP_MIN_ZOOM) --mapZoom;
        break;
      }
      size_t limit = 0;
      if (page == Page::Messages) limit = MeshtasticApp::messageCount();
      else if (page == Page::Channels) limit = MeshtasticApp::MAX_CHANNELS;
      else if (page == Page::Nodes) {
        MeshtasticApp::Status status = {};
        if (MeshtasticApp::getStatus(status)) limit = status.nodeCount;
      }
      if (index + 1 < limit) ++index;
      break;
    }
  }
  draw();
}

void processMeshtasticKeys(const Keyboard_Class::KeysState& keys) {
  // Fn+O ouve a ultima mensagem (sem Fn, O escreve a letra). A leitura automatica liga-se
  // nas Definicoes (Audio Meshtastic: VOZ).
  if (mode == Mode::Pages && keys.fn && !keys.del && !keys.enter) {
    for (char key : keys.word) {
      if (key == 'o' || key == 'O') {
        MeshtasticApp::Message message = {};
        if (MeshtasticApp::getLatestMessage(message)) {
          Speech::say(message.text);
          setNotice("A ler a ultima mensagem.");
        } else {
          setNotice("Sem mensagens para ler.");
        }
        draw();
        return;
      }
    }
  }
  if (keys.fn && keys.del) {
    if (mode == Mode::Input &&
        (inputKind == Input::AudioHost || inputKind == Input::AudioToken)) {
      std::memset(input, 0, sizeof(input));
      inputLength = 0;
      mode = Mode::AudioView;
      draw();
      return;
    }
    if (mode == Mode::AudioView && audioFromLauncher) {
      exitApp();
      return;
    }
    if (mode == Mode::AudioView) {
      AudioLabWifi::stop();
      AudioLab::stop();
    }
    if (mode == Mode::Pages) {
      exitApp();
    } else {
      mode = Mode::Pages;
      draw();
    }
    return;
  }
  if (mode == Mode::AudioView) {
    if (keys.del) {
      if (AudioLabWifi::state() == AudioLabWifi::State::Sending) {
        AudioLabWifi::stop();
        audioWifiNotice = true;
        draw();
        return;
      }
      if (audioFromLauncher) {
        exitApp();
        return;
      }
      AudioLab::stop();
      mode = Mode::Pages;
    } else if (keys.enter && AudioLabWifi::state() != AudioLabWifi::State::Sending) {
      audioWifiNotice = false;
      AudioLab::record();
    } else {
      for (char key : keys.word) {
        if (AudioLabWifi::state() == AudioLabWifi::State::Sending) break;
        if (key == 'p' || key == 'P') {
          audioWifiNotice = false;
          AudioLab::play();
        } else if (AudioLab::state() != AudioLab::State::Recording &&
                   AudioLab::state() != AudioLab::State::Playing) {
          if (key == 'i' || key == 'I') startInput(Input::AudioHost, audioHost);
          else if (key == 'k' || key == 'K') startInput(Input::AudioToken);
          else if (key == 's' || key == 'S') {
            AudioLabWifi::start(AudioLab::state() == AudioLab::State::Ready ?
                                AudioLab::filename() : "", audioHost, audioToken);
            audioWifiNotice = true;
          }
        }
      }
    }
    draw();
    return;
  }
  if (mode == Mode::NodeDetails) {
    if (keys.del) {
      mode = Mode::Pages;
    } else if (keys.enter) {
      MeshtasticApp::Node node = {};
      if (getDetailNode(node) && node.hasPosition) {
        mapLat = node.latitude;
        mapLon = node.longitude;
        mapCentered = true;
        page = Page::Map;
        mode = Mode::Pages;
      } else {
        setNotice("No sem posicao.");
      }
    }
    draw();
    return;
  }
  if (mode == Mode::WifiView) {
    if (keys.del) {
      mode = Mode::Pages;
    } else if (keys.enter) {
      char error[72] = {};
      if (!Sabemos::startNearbyScan(error, sizeof(error))) setNotice(error, 5000);
      else wifiSelected = 0;
    }
    draw();
    return;
  }
  if (mode == Mode::Input) {
    if (keys.del) {
      if (inputLength) input[--inputLength] = '\0';
      else mode = (inputKind == Input::AudioHost || inputKind == Input::AudioToken) ?
                  Mode::AudioView : Mode::Pages;
      draw();
    } else if (keys.enter) {
      submitInput();
      draw();
    } else if (keys.tab && inputKind == Input::Message) {
      openDestinationMenu();
      draw();
    } else {
      for (char key : keys.word) handleMeshtasticKey(key);
    }
    return;
  }
  if (mode == Mode::Menu) {
    if (keys.del) {
      if (menuReturn == Mode::Menu) openSettingsMenu();
      else mode = menuReturn;
      draw();
    } else if (keys.enter) {
      selectMenuItem();
      draw();
    }
    return;
  }
  // Paginas: BACKSPACE volta a pagina anterior (como o oficial); na
  // primeira pagina regressa ao menu do OS.
  if (keys.del) {
    if (page == Page::Home) {
      exitApp();
    } else {
      page = static_cast<Page>(static_cast<size_t>(page) - 1);
      draw();
    }
    return;
  }
  if (keys.enter) {
    openPageMenu();
    draw();
    return;
  }
  if (keys.tab) {
    startMessage(0, BROADCAST);
    openDestinationMenu();
    draw();
    return;
  }
  for (char key : keys.word) handleMeshtasticKey(key);
}

void open() {
  audioFromLauncher = false;
  mode = Mode::Pages;
  page = Page::Home;
  MeshtasticApp::Status status = {};
  if (MeshtasticApp::getStatus(status)) lastUnread = status.unread;
  draw();
}

void openAudio() {
  audioFromLauncher = true;
  mode = Mode::AudioView;
  page = Page::Home;
  MeshtasticApp::Status status = {};
  if (MeshtasticApp::getStatus(status)) lastUnread = status.unread;
  draw();
}

void close() {
  AudioLabWifi::stop();
  AudioLab::stop();
  std::memset(audioToken, 0, sizeof(audioToken));
  audioFromLauncher = false;
  mode = Mode::Pages;
  downloading = false;
  inputLength = 0;
  std::memset(input, 0, sizeof(input));
}

void update() {
  if (currentScreen() != Screen::Meshtastic) return;
  if (mode == Mode::AudioView) {
    const AudioLab::State previous = AudioLab::state();
    const AudioLabWifi::State previousWifi = AudioLabWifi::state();
    AudioLab::update();
    AudioLabWifi::update();
    if (previous != AudioLab::state() ||
        previousWifi != AudioLabWifi::state() ||
        static_cast<uint32_t>(millis() - lastDraw) >= 500) draw();
  }
  MeshtasticApp::Status status = {};
  if (MeshtasticApp::getStatus(status) && status.unread > lastUnread) {
    MeshtasticApp::Message message = {};
    if (MeshtasticApp::getLatestMessage(message)) {
      char line[sizeof(notice)];
      std::snprintf(line, sizeof(line), "Nova de %s: %.24s", message.senderName, message.text);
      setNotice(line, 5000);
      if (Speech::enabled()) {  // "mensagem recebida" e depois o texto, em voz alta
        char fala[200];
        std::snprintf(fala, sizeof(fala), "mensagem recebida. %s", message.text);
        Speech::say(fala);
      } else {
        MeshSounds::play(MeshSounds::Evento::Recebida);
      }
    }
    lastUnread = status.unread;
    if (mode != Mode::Input) draw();
  } else if (status.unread < lastUnread) {
    lastUnread = status.unread;
  }
  stepDownload();
  if (mode == Mode::WifiView && Sabemos::nearbyScanState() != lastWifiState) draw();
  if (mode == Mode::NodeDetails && static_cast<uint32_t>(millis() - lastDraw) >= 10000) draw();
  // Aviso de memoria baixa, no maximo uma vez por minuto.
  if (static_cast<uint32_t>(millis() - lastMemoryCheck) >= 60000 || !lastMemoryCheck) {
    lastMemoryCheck = millis() | 1;
    MeshtasticApp::Memory memory = {};
    if (MeshtasticApp::getMemory(memory) && memory.freeHeap &&
        memory.freeHeap < MeshtasticApp::LOW_HEAP_WARNING) {
      char line[sizeof(notice)];
      std::snprintf(line, sizeof(line), "Memoria baixa: %lu KB livres",
                    static_cast<unsigned long>(memory.freeHeap / 1024));
      setNotice(line, 5000);
    }
  }
  // O mapa le os mosaicos do microSD: so se redesenha quando algo muda.
  if (mode == Mode::Pages &&
      static_cast<uint32_t>(millis() - lastDraw) >= 1000) {
    lastDraw = millis();
    if (contentSignature() != lastSignature) draw();
  }
}

}  // namespace MeshUi
}  // namespace CardputerOS
