// Ver MeshtasticSim.h. As mensagens de erro sao copiadas do adaptador real
// (CardputerOS/MeshtasticApp.cpp) para o emulador mostrar o mesmo texto que
// o aparelho.
#include "MeshtasticSim.h"

#include "../../../CardputerOS/MeshtasticApp.h"

#include <cstdio>
#include <cstring>

namespace {

constexpr size_t MAX_SIM_NODES = 8;
// meshtastic_Constants_DATA_PAYLOAD_LEN no core 2.7.
constexpr size_t PAYLOAD_LEN = 233;

struct SimNode {
  uint32_t number;
  float snr;
  const char* shortName;
};

// O primeiro no e sempre o proprio aparelho, como em NodeDB::getMeshNodeByIndex.
const SimNode KNOWN_NODES[MAX_SIM_NODES] = {
  {0x1a2b3c4d, 0.0f, "CARD"},
  {0x0000a11c, 6.5f, "ANA1"},
  {0x0000b0b0, -3.2f, "RUI"},
  {0x0000c0de, -9.8f, "BASE"},
  {0x0000d00d, 2.1f, "MAR"},
  {0x0000e1e1, -12.4f, "SERRA"},
  {0x0000f00f, 4.0f, "LUZ"},
  {0x00001234, -6.0f, "TEJO"},
};

struct State {
  bool started = true;
  bool regionSet = false;
  bool radioReady = true;
  bool txEnabled = true;
  bool bluetooth = true;
  bool bluetoothRestart = false;
  bool meshWifi = false;
  size_t nodes = 1;
  MeshtasticApp::Message message = {};
  size_t messageIndex = 0;
  std::string queued;
  size_t queuedCount = 0;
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

}  // namespace

namespace MeshtasticSim {

void reset() { state = State{}; }

bool apply(const std::string& scenario) {
  if (scenario == "noregion") {
    const std::string queued = state.queued;
    const size_t count = state.queuedCount;
    reset();
    state.queued = queued;
    state.queuedCount = count;
  } else if (scenario == "ready") {
    state.started = true;
    state.regionSet = true;
    state.radioReady = true;
    state.txEnabled = true;
    state.meshWifi = false;
    if (state.nodes < 3) state.nodes = 3;
  } else if (scenario == "nocap") {
    state.started = true;
    state.regionSet = true;
    state.radioReady = false;
  } else if (scenario == "txoff") {
    state.started = true;
    state.regionSet = true;
    state.radioReady = true;
    state.txEnabled = false;
  } else if (scenario == "down") {
    state.started = false;
  } else if (scenario == "wifi") {
    state.meshWifi = true;
  } else if (scenario == "msg") {
    if (state.nodes < 2) state.nodes = 2;
    const size_t sender = 1 + state.messageIndex % (state.nodes - 1);
    state.message = {};
    state.message.available = true;
    state.message.sender = KNOWN_NODES[sender].number;
    state.message.channel = 0;
    std::snprintf(state.message.text, sizeof(state.message.text), "%s",
                  INCOMING[state.messageIndex % (sizeof(INCOMING) / sizeof(INCOMING[0]))]);
    std::snprintf(state.message.senderName, sizeof(state.message.senderName), "%s",
                  KNOWN_NODES[sender].shortName);
    ++state.messageIndex;
  } else if (scenario == "node") {
    if (state.nodes < MAX_SIM_NODES) ++state.nodes;
  } else {
    return false;
  }
  return true;
}

const std::string& lastQueued() { return state.queued; }
size_t queuedCount() { return state.queuedCount; }

}  // namespace MeshtasticSim

namespace MeshtasticApp {

void begin() {}
void update() {}

bool getStatus(Status& status) {
  status = {};
  status.initialized = state.started;
  status.messagesAvailable = state.started;
  if (!state.started) return false;
  status.regionSet = state.regionSet;
  status.radioReady = state.radioReady;
  status.txEnabled = state.txEnabled;
  status.bluetoothEnabled = state.bluetooth;
  status.bluetoothRestartRequired = state.bluetoothRestart;
  status.nodeCount = state.nodes;
  std::snprintf(status.region, sizeof(status.region), "%s",
                state.regionSet ? "EU_868" : "nao definida");
  return true;
}

bool getNode(size_t index, Node& node) {
  if (!state.started || index >= state.nodes) return false;
  node = {};
  node.number = KNOWN_NODES[index].number;
  node.snr = KNOWN_NODES[index].snr;
  node.lastHeard = 0;
  std::snprintf(node.shortName, sizeof(node.shortName), "%.5s", KNOWN_NODES[index].shortName);
  return true;
}

bool getLatestMessage(Message& message) {
  message = state.message;
  return message.available;
}

bool sendBroadcast(const char* text, char* error, size_t errorCapacity) {
  if (!state.started) {
    setError(error, errorCapacity, "Meshtastic nao inicializado.");
    return false;
  }
  if (!state.regionSet) {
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
  state.queued = text;
  ++state.queuedCount;
  setError(error, errorCapacity, "Mensagem colocada na fila.");
  return true;
}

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

}  // namespace MeshtasticApp
