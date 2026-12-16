// Ver MeshtasticSim.h. As verificacoes e mensagens sao copiadas do adaptador
// real (CardputerOS/MeshtasticApp.cpp) para o emulador mostrar o mesmo texto
// que o aparelho. As regioes sao as do core (RadioInterface.cpp) que cabem na
// faixa do CAP (862-928 MHz), pela mesma ordem.
#include "MeshtasticSim.h"

#include "../../../CardputerOS/MeshtasticApp.h"

#include <Arduino.h>
#include <cstdio>
#include <cstring>

namespace {

using MeshtasticApp::BROADCAST;
using MeshtasticApp::MAX_CHANNELS;
using MeshtasticApp::MAX_MESSAGES;

constexpr size_t MAX_SIM_NODES = 8;
// meshtastic_Constants_DATA_PAYLOAD_LEN no core 2.7.
constexpr size_t PAYLOAD_LEN = 233;
constexpr uint8_t EU_868 = 3;

struct SimNode {
  uint32_t number;
  float snr;
  uint32_t lastHeard;
  uint8_t hops;
  const char* shortName;
  const char* longName;
  double latitude;   // 0/0 = sem posicao
  double longitude;
  int32_t altitude;
};

// O primeiro no e sempre o proprio aparelho, como em NodeDB::getMeshNodeByIndex.
const SimNode KNOWN_NODES[MAX_SIM_NODES] = {
  {0x1a2b3c4d, 0.0f, 0, 0, "CARD", "Cardputer", 38.7223, -9.1393, 80},
  {0x0000a11c, 6.5f, 40, 0, "ANA1", "Ana Lisboa", 38.7300, -9.1500, 95},
  {0x0000b0b0, -3.2f, 300, 1, "RUI", "Rui Base Movel", 38.7100, -9.1200, 20},
  {0x0000c0de, -9.8f, 1500, 2, "BASE", "Base Serra", 38.7800, -9.2000, 210},
  {0x0000d00d, 2.1f, 90, 0, "MAR", "Marina", 38.6900, -9.3000, 5},
  {0x0000e1e1, -12.4f, 5000, 3, "SERRA", "Serra Norte", 38.8000, -9.3800, 420},
  {0x0000f00f, 4.0f, 20, 0, "LUZ", "Luz", 38.7500, -9.1000, 110},
  {0x00001234, -6.0f, 7000, 2, "TEJO", "Tejo Rio", 0.0, 0.0, 0},
};

const MeshtasticApp::RegionOption REGIONS[] = {
  {1, "US", 902.0f, 928.0f, 100},      {3, "EU_868", 869.4f, 869.65f, 10},
  {5, "JP", 920.5f, 923.5f, 100},      {6, "ANZ", 915.0f, 928.0f, 100},
  {9, "RU", 868.7f, 869.2f, 100},      {7, "KR", 920.0f, 923.0f, 100},
  {8, "TW", 920.0f, 925.0f, 100},      {10, "IN", 865.0f, 867.0f, 100},
  {11, "NZ_865", 864.0f, 868.0f, 100}, {12, "TH", 920.0f, 925.0f, 10},
  {15, "UA_868", 868.0f, 868.6f, 1},   {17, "MY_919", 919.0f, 924.0f, 100},
  {18, "SG_923", 917.0f, 925.0f, 100}, {20, "PH_868", 868.0f, 869.4f, 100},
  {21, "PH_915", 915.0f, 918.0f, 100}, {24, "KZ_863", 863.0f, 868.0f, 100},
  {25, "NP_865", 865.0f, 868.0f, 100}, {26, "BR_902", 902.0f, 907.5f, 100},
};
constexpr size_t REGION_COUNT = sizeof(REGIONS) / sizeof(REGIONS[0]);

struct SimMessage {
  MeshtasticApp::Message message;
  uint32_t at;
};

struct State {
  bool started = true;
  uint8_t region = 0;
  uint8_t preset = 0;
  uint8_t hopLimit = 3;
  bool radioReady = true;
  bool txEnabled = true;
  bool bluetooth = true;
  bool bluetoothRestart = false;
  bool meshWifi = false;
  bool channelsReady = false;
  size_t nodes = 1;
  char longName[40] = "Cardputer";
  char shortName[5] = "CARD";
  MeshtasticApp::Channel channels[MAX_CHANNELS] = {};
  SimMessage history[MAX_MESSAGES] = {};
  size_t historyHead = 0;
  size_t historySize = 0;
  size_t unread = 0;
  size_t messageIndex = 0;
  std::string queued;
  size_t queuedCount = 0;
  uint32_t queuedTo = BROADCAST;
  uint8_t queuedChannel = 0;
  bool gps = true;
  size_t archived = 0;  // simula o arquivo no microSD
};

State state;

const char* const INCOMING[] = {
  "Ola da malha! Recebes-me?",
  "Teste de alcance a 2 km.",
  "Base: tudo calmo por aqui.",
};

void setError(char* error, size_t capacity, const char* text) {
  if (error && capacity) std::snprintf(error, capacity, "%s", text);
}

void ensureChannels() {
  if (state.channelsReady) return;
  state.channelsReady = true;
  for (size_t i = 0; i < MAX_CHANNELS; ++i) {
    state.channels[i] = {};
    state.channels[i].index = static_cast<uint8_t>(i);
  }
  state.channels[0].role = MeshtasticApp::ChannelRole::Primary;
  state.channels[0].encrypted = true;
  state.channels[0].defaultKey = true;
  std::snprintf(state.channels[0].name, sizeof(state.channels[0].name), "%s",
                MeshtasticApp::presetName(state.preset));
}

void remember(const MeshtasticApp::Message& message) {
  ++state.archived;
  state.history[state.historyHead] = {message, static_cast<uint32_t>(millis())};
  state.historyHead = (state.historyHead + 1) % MAX_MESSAGES;
  if (state.historySize < MAX_MESSAGES) ++state.historySize;
}

void receive(size_t sender, bool direct) {
  if (state.nodes < 2) state.nodes = 2;
  if (sender >= state.nodes) sender = state.nodes - 1;
  MeshtasticApp::Message message = {};
  message.available = true;
  message.sender = KNOWN_NODES[sender].number;
  message.to = direct ? KNOWN_NODES[0].number : BROADCAST;
  message.direct = direct;
  message.channel = 0;
  std::snprintf(message.text, sizeof(message.text), "%s",
                direct ? "So para ti: ve o canal 1."
                       : INCOMING[state.messageIndex % (sizeof(INCOMING) / sizeof(INCOMING[0]))]);
  remember(message);
  ++state.unread;
  ++state.messageIndex;
}

void nodeShortName(uint32_t number, char* out, size_t capacity) {
  for (size_t i = 0; i < state.nodes; ++i) {
    if (KNOWN_NODES[i].number == number) {
      std::snprintf(out, capacity, "%.5s", i == 0 ? state.shortName : KNOWN_NODES[i].shortName);
      return;
    }
  }
  std::snprintf(out, capacity, "!%04lx", static_cast<unsigned long>(number & 0xFFFF));
}

}  // namespace

namespace MeshtasticSim {

void reset() { state = State{}; }

bool apply(const std::string& scenario) {
  ensureChannels();
  if (scenario == "noregion") {
    const std::string queued = state.queued;
    const size_t count = state.queuedCount;
    reset();
    state.queued = queued;
    state.queuedCount = count;
  } else if (scenario == "ready") {
    state.started = true;
    state.region = EU_868;
    state.radioReady = true;
    state.txEnabled = true;
    state.meshWifi = false;
    if (state.nodes < 3) state.nodes = 3;
  } else if (scenario == "nocap") {
    state.started = true;
    if (!state.region) state.region = EU_868;
    state.radioReady = false;
  } else if (scenario == "txoff") {
    state.started = true;
    if (!state.region) state.region = EU_868;
    state.radioReady = true;
    state.txEnabled = false;
  } else if (scenario == "down") {
    state.started = false;
  } else if (scenario == "wifi") {
    state.meshWifi = true;
  } else if (scenario == "msg") {
    const size_t others = state.nodes < 2 ? 1 : state.nodes - 1;
    receive(1 + state.messageIndex % others, false);
  } else if (scenario == "dm") {
    receive(2, true);
  } else if (scenario == "nogps") {
    state.gps = false;
  } else if (scenario == "node") {
    if (state.nodes < MAX_SIM_NODES) ++state.nodes;
  } else {
    return false;
  }
  return true;
}

const std::string& lastQueued() { return state.queued; }
size_t queuedCount() { return state.queuedCount; }
uint32_t lastQueuedTo() { return state.queuedTo; }
unsigned lastQueuedChannel() { return state.queuedChannel; }
unsigned region() { return state.region; }

}  // namespace MeshtasticSim

namespace MeshtasticApp {

void begin() { ensureChannels(); }
void update() {}

bool getStatus(Status& status) {
  status = {};
  status.initialized = state.started;
  status.messagesAvailable = state.started;
  if (!state.started) return false;
  ensureChannels();
  status.regionSet = state.region != 0;
  status.radioReady = state.radioReady;
  status.txEnabled = state.txEnabled;
  status.bluetoothEnabled = state.bluetooth;
  status.bluetoothRestartRequired = state.bluetoothRestart;
  status.nodeCount = state.nodes;
  status.unread = state.unread;
  status.channelUtil = state.region ? 4.5f : 0.0f;
  status.airUtilTx = state.queuedCount ? 0.3f : 0.0f;
  const char* name = "nao definida";
  for (const auto& region : REGIONS) {
    if (region.code == state.region) name = region.name;
  }
  std::snprintf(status.region, sizeof(status.region), "%s", name);
  std::snprintf(status.preset, sizeof(status.preset), "%s", presetName(state.preset));
  return true;
}

bool getNode(size_t index, Node& node) {
  if (!state.started || index >= state.nodes) return false;
  const SimNode& source = KNOWN_NODES[index];
  node = {};
  node.number = source.number;
  node.snr = source.snr;
  node.hasSignal = index != 0;
  node.lastHeard = source.lastHeard;
  node.hopsAway = source.hops;
  node.self = index == 0;
  if (index == 1) {
    node.hasBattery = true;
    node.batteryLevel = 73;
    node.hasVoltage = true;
    node.voltage = 3.9f;
  }
  std::snprintf(node.shortName, sizeof(node.shortName), "%.5s",
                index == 0 ? state.shortName : source.shortName);
  std::snprintf(node.longName, sizeof(node.longName), "%s",
                index == 0 ? state.longName : source.longName);
  node.hasPosition = (source.latitude != 0.0 || source.longitude != 0.0) &&
                     (index != 0 || state.gps);
  if (node.hasPosition) {
    node.latitude = source.latitude;
    node.longitude = source.longitude;
    node.altitude = source.altitude;
  }
  return true;
}

size_t messageCount() { return state.historySize; }

bool getMessage(size_t index, Message& message) {
  message = {};
  if (index >= state.historySize) return false;
  const size_t slot = (state.historyHead + MAX_MESSAGES - 1 - index) % MAX_MESSAGES;
  message = state.history[slot].message;
  message.ageSeconds = (static_cast<uint32_t>(millis()) - state.history[slot].at) / 1000;
  nodeShortName(message.sender, message.senderName, sizeof(message.senderName));
  return true;
}

bool getLatestMessage(Message& message) {
  for (size_t i = 0; i < state.historySize; ++i) {
    if (getMessage(i, message) && !message.outgoing) return true;
  }
  message = {};
  return false;
}

void markRead() { state.unread = 0; }

bool sendText(const char* text, uint8_t channel, uint32_t to, char* error,
              size_t errorCapacity) {
  if (!state.started) {
    setError(error, errorCapacity, "Meshtastic nao inicializado.");
    return false;
  }
  if (!state.region) {
    setError(error, errorCapacity, "Defina a regiao LoRa primeiro.");
    return false;
  }
  if (!state.radioReady || !state.txEnabled) {
    setError(error, errorCapacity, "Radio indisponivel ou TX desativada.");
    return false;
  }
  if (!text || !text[0]) {
    setError(error, errorCapacity, "A mensagem esta vazia.");
    return false;
  }
  if (std::strlen(text) > PAYLOAD_LEN) {
    setError(error, errorCapacity, "Mensagem demasiado longa.");
    return false;
  }
  if (channel >= MAX_CHANNELS || state.channels[channel].role == ChannelRole::Disabled) {
    setError(error, errorCapacity, "Canal desativado.");
    return false;
  }
  Message message = {};
  message.available = true;
  message.outgoing = true;
  message.direct = to != BROADCAST;
  message.sender = KNOWN_NODES[0].number;
  message.to = to;
  message.channel = channel;
  std::snprintf(message.text, sizeof(message.text), "%s", text);
  remember(message);
  state.queued = text;
  state.queuedTo = to;
  state.queuedChannel = channel;
  ++state.queuedCount;
  setError(error, errorCapacity, "Mensagem colocada na fila.");
  return true;
}

bool sendBroadcast(const char* text, char* error, size_t errorCapacity) {
  return sendText(text, 0, BROADCAST, error, errorCapacity);
}

bool wifiOwnedByMesh() { return state.meshWifi; }

bool prepareForWifi(char* error, size_t errorCapacity) {
  if (state.meshWifi) {
    setError(error, errorCapacity, "Desative o Wi-Fi Meshtastic antes de usar Sabemos.");
    return false;
  }
  if (state.bluetooth) {
    state.bluetooth = false;
    state.bluetoothRestart = true;
  }
  return true;
}

size_t regionCount() { return REGION_COUNT; }

bool getRegion(size_t index, RegionOption& region) {
  region = {};
  if (index >= REGION_COUNT) return false;
  region = REGIONS[index];
  return true;
}

bool getSettings(Settings& settings) {
  settings = {};
  if (!state.started) return false;
  settings.region = state.region;
  settings.modemPreset = state.preset;
  settings.txEnabled = state.txEnabled;
  settings.hopLimit = state.hopLimit;
  settings.nodeNumber = KNOWN_NODES[0].number;
  std::snprintf(settings.longName, sizeof(settings.longName), "%s", state.longName);
  std::snprintf(settings.shortName, sizeof(settings.shortName), "%s", state.shortName);
  return true;
}

// No emulador nao ha reinicio: a alteracao aplica-se logo.
bool setRegion(uint8_t code, char* error, size_t errorCapacity) {
  for (const auto& region : REGIONS) {
    if (region.code != code) continue;
    state.region = code;
    state.txEnabled = true;
    setError(error, errorCapacity, "Regiao gravada. A reiniciar...");
    return true;
  }
  setError(error, errorCapacity, "Regiao fora da faixa do CAP.");
  return false;
}

bool setModemPreset(uint8_t code, char* error, size_t errorCapacity) {
  ensureChannels();
  for (const auto& preset : PRESETS) {
    if (preset.code != code) continue;
    state.preset = code;
    if (state.channels[0].defaultKey) {
      std::snprintf(state.channels[0].name, sizeof(state.channels[0].name), "%s", preset.name);
    }
    setError(error, errorCapacity, "Pre-definicao gravada. A reiniciar...");
    return true;
  }
  setError(error, errorCapacity, "Pre-definicao invalida.");
  return false;
}

bool setTxEnabled(bool enabled, char* error, size_t errorCapacity) {
  state.txEnabled = enabled;
  setError(error, errorCapacity, enabled ? "TX ativada." : "TX desativada.");
  return true;
}

bool setHopLimit(uint8_t hops, char* error, size_t errorCapacity) {
  if (hops < 1 || hops > 7) {
    setError(error, errorCapacity, "Saltos entre 1 e 7.");
    return false;
  }
  state.hopLimit = hops;
  setError(error, errorCapacity, "Limite de saltos gravado.");
  return true;
}

bool setOwner(const char* longName, const char* shortName, char* error,
              size_t errorCapacity) {
  if (longName && longName[0]) {
    std::snprintf(state.longName, sizeof(state.longName), "%s", longName);
  }
  if (shortName && shortName[0]) {
    std::snprintf(state.shortName, sizeof(state.shortName), "%s", shortName);
  }
  setError(error, errorCapacity, "Nome gravado.");
  return true;
}

bool getChannel(size_t index, Channel& channel) {
  channel = {};
  if (!state.started || index >= MAX_CHANNELS) return false;
  ensureChannels();
  channel = state.channels[index];
  return true;
}

bool addChannel(const char* name, char* error, size_t errorCapacity) {
  ensureChannels();
  if (!name || !name[0] || std::strlen(name) > 11) {
    setError(error, errorCapacity, "Nome com 1 a 11 caracteres.");
    return false;
  }
  for (size_t i = 1; i < MAX_CHANNELS; ++i) {
    if (state.channels[i].role != ChannelRole::Disabled) continue;
    Channel& channel = state.channels[i];
    channel.role = ChannelRole::Secondary;
    channel.encrypted = true;
    channel.defaultKey = false;
    std::snprintf(channel.name, sizeof(channel.name), "%s", name);
    std::snprintf(error, errorCapacity, "Canal %u criado.", static_cast<unsigned>(i));
    return true;
  }
  setError(error, errorCapacity, "Sem espaco: maximo de 8 canais.");
  return false;
}

bool deleteChannel(size_t index, char* error, size_t errorCapacity) {
  if (index == 0 || index >= MAX_CHANNELS) {
    setError(error, errorCapacity, "O canal primario nao se apaga.");
    return false;
  }
  state.channels[index] = {};
  state.channels[index].index = static_cast<uint8_t>(index);
  setError(error, errorCapacity, "Canal apagado.");
  return true;
}

bool getOwnPosition(Position& position) {
  position = {};
  if (!state.started) return false;
  position.satellites = state.gps ? 7 : 0;
  if (!state.gps) return false;
  position.valid = true;
  position.latitude = KNOWN_NODES[0].latitude;
  position.longitude = KNOWN_NODES[0].longitude;
  position.altitude = KNOWN_NODES[0].altitude;
  return true;
}

// Numeros tipicos medidos no Cardputer ADV (build de producao, 80 nos).
bool getMemory(Memory& memory) {
  memory = {};
  memory.freeHeap = 71 * 1024;
  memory.minFreeHeap = 52 * 1024;
  memory.largestBlock = 52 * 1024;
  memory.totalHeap = 300 * 1024;
  memory.nodesUsed = state.started ? state.nodes : 0;
  memory.nodesMax = 80;
  memory.nodeTableBytes = 80 * 196;
  memory.sketchBytes = 2470000;
  memory.sketchCapacity = 3342336;
  return true;
}

bool resetNodes(char* error, size_t errorCapacity) {
  if (!state.started) {
    setError(error, errorCapacity, "Meshtastic nao iniciou.");
    return false;
  }
  state.nodes = 1;
  clearMessages();
  setError(error, errorCapacity, "Lista de nos apagada.");
  return true;
}

void clearMessages() {
  state.historyHead = 0;
  state.historySize = 0;
  state.unread = 0;
}

// O emulador nao tem microSD com mosaicos: a app usa a grelha.
bool drawMapTile(int, int, int, int, int, int, int) { return false; }
bool wifiReady() { return false; }
bool hasMapTile(int, int, int) { return false; }
bool downloadMapTile(int, int, int, char* error, size_t errorCapacity) {
  setError(error, errorCapacity, "Sem Wi-Fi: ligue em Sabemos.");
  return false;
}

bool getArchiveStatus(ArchiveStatus& status) {
  status = {};
  status.available = true;
  status.saved = state.archived;
  return true;
}

// O emulador simula o Cap CC1101 em Cc1101.cpp; o Cap LoRa "ligado" (radio
// pronto) recusa, como no aparelho.
bool beginExternalRadio(char* error, size_t errorCapacity) {
  if (state.started && state.radioReady && state.region) {
    setError(error, errorCapacity, "Cap LoRa ligado: troque pelo CC1101.");
    return false;
  }
  return true;
}
void endExternalRadio() {}
void lockBus() {}
void unlockBus() {}

}  // namespace MeshtasticApp
