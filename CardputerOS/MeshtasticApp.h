#pragma once

#include <cstddef>
#include <cstdint>

namespace MeshtasticApp {

constexpr uint32_t BROADCAST = 0xFFFFFFFFu;
constexpr size_t MAX_CHANNELS = 8;
constexpr size_t MAX_MESSAGES = 12;
constexpr size_t TEXT_CAPACITY = 80;

struct Status {
  bool initialized;
  bool regionSet;
  bool radioReady;
  bool txEnabled;
  bool bluetoothEnabled;
  bool bluetoothRestartRequired;
  bool messagesAvailable;
  bool rebootPending;
  size_t nodeCount;
  size_t unread;
  float channelUtil;  // ChUtil, percentagem
  float airUtilTx;    // tempo de emissao na ultima hora, percentagem
  char region[24];
  char preset[14];
};

struct Node {
  uint32_t number;
  float snr;
  bool hasSignal;
  uint32_t lastHeard;  // segundos desde que foi ouvido (0 = desconhecido)
  uint8_t hopsAway;    // 0xFF = desconhecido
  bool self;
  bool hasPosition;
  double latitude;   // graus
  double longitude;  // graus
  int32_t altitude;  // metros
  bool hasBattery;
  uint32_t batteryLevel;  // 0-100%, >100 = alimentacao externa
  bool hasVoltage;
  float voltage;
  char shortName[6];
  char longName[24];
};

struct Position {
  bool valid;
  double latitude;
  double longitude;
  int32_t altitude;
  uint32_t satellites;  // satelites em vista (0 se desconhecido)
};

// Memoria do aparelho (sem PSRAM: tudo sai dos ~320 KB de RAM interna).
struct Memory {
  uint32_t freeHeap;
  uint32_t minFreeHeap;
  uint32_t largestBlock;
  uint32_t totalHeap;
  size_t nodesUsed;
  size_t nodesMax;
  uint32_t nodeTableBytes;
  uint32_t sketchBytes;
  uint32_t sketchCapacity;
};

// Memoria necessaria (bloco contiguo) para as tarefas pesadas. Abaixo disto
// a app recusa e explica, em vez de o ESP32 reiniciar a meio.
// pngle (M5GFX) aloca ~44 KB numa so estrutura: 32 KB de janela zlib + inflator.
constexpr uint32_t MIN_BLOCK_PNG = 48 * 1024;
constexpr uint32_t MIN_BLOCK_HTTPS = 38 * 1024;
constexpr uint32_t LOW_HEAP_WARNING = 12 * 1024;

// ageSeconds de uma mensagem recuperada do microSD sem hora conhecida.
constexpr uint32_t AGE_UNKNOWN = 0xFFFFFFFF;

// Arquivo das mensagens em /meshtastic/mensagens.txt no microSD.
struct ArchiveStatus {
  bool available;  // microSD montado e escrita a funcionar
  size_t pending;  // mensagens ainda por escrever
  size_t saved;    // escritas (ou recuperadas) nesta sessao
};

struct Message {
  bool available;
  bool outgoing;
  bool direct;
  uint32_t sender;
  uint32_t to;
  uint8_t channel;
  uint32_t ageSeconds;
  char text[TEXT_CAPACITY + 1];
  char senderName[6];
};

// Regiao LoRa que o CAP (868-923 MHz) consegue usar.
struct RegionOption {
  uint8_t code;
  char name[12];
  float freqStart;
  float freqEnd;
  float dutyCycle;  // percentagem; 100 = sem limite
};

struct Settings {
  uint8_t region;       // codigo meshtastic_Config_LoRaConfig_RegionCode
  uint8_t modemPreset;  // codigo meshtastic_Config_LoRaConfig_ModemPreset
  bool txEnabled;
  uint8_t hopLimit;
  uint32_t nodeNumber;
  char longName[40];
  char shortName[5];
};

enum class ChannelRole : uint8_t { Disabled = 0, Primary = 1, Secondary = 2 };

struct Channel {
  uint8_t index;
  ChannelRole role;
  bool encrypted;
  bool defaultKey;
  char name[12];
};

// Pre-definicoes de modem, pela ordem em que a app as mostra.
struct PresetOption {
  uint8_t code;
  const char* name;
};
constexpr PresetOption PRESETS[] = {
  {0, "LongFast"},   {7, "LongModerate"}, {1, "LongSlow"},
  {3, "MediumSlow"}, {4, "MediumFast"},   {5, "ShortSlow"},
  {6, "ShortFast"},  {8, "ShortTurbo"},   {9, "LongTurbo"},
};
constexpr size_t PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);
inline const char* presetName(uint8_t code) {
  for (const auto& preset : PRESETS) {
    if (preset.code == code) return preset.name;
  }
  return "?";
}

// Pacotes LoRa recebidos (qualquer porto), 0 = o mais recente (ver packetCount).
struct Packet {
  uint32_t from;
  uint32_t to;
  uint8_t portnum;   // porto da aplicacao; 0 = pacote cifrado (conteudo nao lido)
  uint8_t hopsUsed;  // saltos gastos (hop_start - hop_limit)
  uint8_t channel;
  int8_t rssi;
  float snr;
  uint32_t atMs;     // millis() quando chegou
};
#ifdef MESHTASTIC_OS_INTEGRATION
void begin();
void update();
bool getStatus(Status& status);
bool getNode(size_t index, Node& node);
bool getLatestMessage(Message& message);
// Historico (recebidas e enviadas), 0 = a mais recente.
size_t messageCount();
bool getMessage(size_t index, Message& message);
void markRead();
size_t packetCount();
bool getPacket(size_t index, Packet& packet);
// to = BROADCAST para o canal; outro numero para mensagem direta.
bool sendText(const char* text, uint8_t channel, uint32_t to, char* error,
              size_t errorCapacity);
bool sendBroadcast(const char* text, char* error, size_t errorCapacity);
bool prepareForWifi(char* error, size_t errorCapacity);
// Meshtastic tem o Wi-Fi ligado (configuracao): as apps nao o desligam.
bool wifiOwnedByMesh();

size_t regionCount();
bool getRegion(size_t index, RegionOption& region);
bool getSettings(Settings& settings);
// Regiao e pre-definicao mudam o radio: o core reinicia em poucos segundos.
bool setRegion(uint8_t code, char* error, size_t errorCapacity);
bool setModemPreset(uint8_t code, char* error, size_t errorCapacity);
bool setTxEnabled(bool enabled, char* error, size_t errorCapacity);
bool setHopLimit(uint8_t hops, char* error, size_t errorCapacity);
bool setOwner(const char* longName, const char* shortName, char* error,
              size_t errorCapacity);

bool getChannel(size_t index, Channel& channel);
// Novo canal secundario com chave aleatoria de 256 bits.
bool addChannel(const char* name, char* error, size_t errorCapacity);
bool deleteChannel(size_t index, char* error, size_t errorCapacity);

bool getOwnPosition(Position& position);
bool getMemory(Memory& memory);
// Esquece os outros nos (mantem o proprio) e o historico de mensagens.
bool resetNodes(char* error, size_t errorCapacity);
// Esquece as mensagens em RAM. O ficheiro do microSD fica como arquivo, com
// uma marca para o arranque seguinte nao as voltar a carregar.
void clearMessages();
bool getArchiveStatus(ArchiveStatus& status);

// Cap CC1101 (app Sub-GHz) no lugar do Cap LoRa-1262. Recusa se o SX1262
// responder (os dois CAP usam o CS G5). Para o GPS do core, que usa G15/G13
// (GDO0 e RF_SW0 do CC1101), ate endExternalRadio().
bool beginExternalRadio(char* error, size_t errorCapacity);
void endExternalRadio();
// Trinco do SPI do core (microSD e radio partilham o barramento).
void lockBus();
void unlockBus();

// Mapa OpenStreetMap: mosaicos PNG 256x256 em /mapas/osm/z/x/y.png no
// microSD. drawMapTile desenha um mosaico guardado (false se nao existir ou
// faltar memoria); downloadMapTile descarrega-o por HTTPS (Wi-Fi ligado).
bool drawMapTile(int zoom, int x, int y, int screenX, int screenY, int clipTop,
                 int clipHeight);
bool wifiReady();
bool hasMapTile(int zoom, int x, int y);
bool downloadMapTile(int zoom, int x, int y, char* error, size_t errorCapacity);
#else
inline void begin() {}
inline void update() {}
inline bool getStatus(Status& status) {
  status = {};
  return false;
}
inline bool getNode(size_t, Node&) { return false; }
inline size_t packetCount() { return 0; }
inline bool getPacket(size_t, Packet& packet) {
  packet = {};
  return false;
}
inline bool getLatestMessage(Message& message) {
  message = {};
  return false;
}
inline size_t messageCount() { return 0; }
inline bool getMessage(size_t, Message&) { return false; }
inline void markRead() {}
inline bool sendText(const char*, uint8_t, uint32_t, char*, size_t) {
  return false;
}
inline bool sendBroadcast(const char*, char*, size_t) { return false; }
inline bool prepareForWifi(char*, size_t) { return true; }
inline bool wifiOwnedByMesh() { return false; }
inline size_t regionCount() { return 0; }
inline bool getRegion(size_t, RegionOption&) { return false; }
inline bool getSettings(Settings&) { return false; }
inline bool setRegion(uint8_t, char*, size_t) { return false; }
inline bool setModemPreset(uint8_t, char*, size_t) { return false; }
inline bool setTxEnabled(bool, char*, size_t) { return false; }
inline bool setHopLimit(uint8_t, char*, size_t) { return false; }
inline bool setOwner(const char*, const char*, char*, size_t) { return false; }
inline bool getChannel(size_t, Channel&) { return false; }
inline bool addChannel(const char*, char*, size_t) { return false; }
inline bool deleteChannel(size_t, char*, size_t) { return false; }
inline bool getOwnPosition(Position& position) {
  position = {};
  return false;
}
inline bool getMemory(Memory& memory) {
  memory = {};
  return false;
}
inline bool resetNodes(char*, size_t) { return false; }
inline void clearMessages() {}
inline bool getArchiveStatus(ArchiveStatus& status) {
  status = {};
  return false;
}
inline bool beginExternalRadio(char*, size_t) { return true; }
inline void endExternalRadio() {}
inline void lockBus() {}
inline void unlockBus() {}
inline bool drawMapTile(int, int, int, int, int, int, int) { return false; }
inline bool wifiReady() { return false; }
inline bool hasMapTile(int, int, int) { return false; }
inline bool downloadMapTile(int, int, int, char*, size_t) { return false; }
#endif

}  // namespace MeshtasticApp
