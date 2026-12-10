#include "MeshtasticApp.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "configuration.h"
#include "main.h"
#include "mesh/MeshRadio.h"
#include "mesh/MeshService.h"
#include "mesh/NodeDB.h"
#include "mesh/RadioLibInterface.h"
#include "modules/TextMessageModule.h"

void meshtasticSetup();
void meshtasticLoop();

namespace MeshtasticApp {
namespace {

bool started = false;
bool observerAttached = false;
bool bluetoothRestartRequired = false;
Message latestMessage = {};

void setError(char* error, size_t capacity, const char* text) {
  if (error && capacity) {
    std::snprintf(error, capacity, "%s", text);
  }
}

void copyAscii(char* destination, size_t capacity, const uint8_t* source,
               size_t length) {
  if (!capacity) return;
  const size_t copied = std::min(length, capacity - 1);
  for (size_t i = 0; i < copied; ++i) {
    const uint8_t value = source[i];
    destination[i] = value >= 32 && value < 127 ? static_cast<char>(value) : '?';
  }
  destination[copied] = '\0';
}

class TextObserver : public Observer<const meshtastic_MeshPacket*> {
 protected:
  int onNotify(const meshtastic_MeshPacket* packet) override {
    if (!packet ||
        packet->decoded.portnum != meshtastic_PortNum_TEXT_MESSAGE_APP) {
      return 0;
    }

    latestMessage = {};
    latestMessage.available = true;
    latestMessage.sender = packet->from;
    latestMessage.channel = packet->channel;
    copyAscii(latestMessage.text, sizeof(latestMessage.text),
              packet->decoded.payload.bytes, packet->decoded.payload.size);
    return 0;
  }
};

TextObserver textObserver;

void updateSenderName(Message& message) {
  if (!nodeDB || !message.available) return;

  const size_t count = nodeDB->getNumMeshNodes();
  for (size_t i = 0; i < count; ++i) {
    meshtastic_NodeInfoLite* node = nodeDB->getMeshNodeByIndex(i);
    if (node->num != message.sender) continue;

    if (node->has_user && node->user.short_name[0]) {
      std::snprintf(message.senderName, sizeof(message.senderName), "%.5s",
                    node->user.short_name);
    } else {
      std::snprintf(message.senderName, sizeof(message.senderName), "!%04lx",
                    static_cast<unsigned long>(node->num & 0xFFFF));
    }
    return;
  }
  std::snprintf(message.senderName, sizeof(message.senderName), "!%04lx",
                static_cast<unsigned long>(message.sender & 0xFFFF));
}

}  // namespace

void begin() {
  if (started) return;
  meshtasticSetup();
  started = true;
  if (textMessageModule) {
    textObserver.observe(textMessageModule);
    observerAttached = true;
  }
}

void update() {
  if (started) meshtasticLoop();
}

bool getStatus(Status& status) {
  status = {};
  status.initialized = started;
  status.messagesAvailable = observerAttached;
  if (!started || !nodeDB || !service) return false;

  status.regionSet =
      config.lora.region != meshtastic_Config_LoRaConfig_RegionCode_UNSET;
  status.radioReady = RadioLibInterface::instance != nullptr;
  status.txEnabled = config.lora.tx_enabled;
#if defined(ARCH_ESP32) && !defined(CONFIG_IDF_TARGET_ESP32S2) && \
    !MESHTASTIC_EXCLUDE_BLUETOOTH
  status.bluetoothEnabled =
      config.bluetooth.enabled && nimbleBluetooth &&
      nimbleBluetooth->isActive() && !nimbleBluetooth->isDeInit;
#endif
  status.bluetoothRestartRequired = bluetoothRestartRequired;
  status.nodeCount = nodeDB->getNumMeshNodes();
  if (status.regionSet && myRegion) {
    std::snprintf(status.region, sizeof(status.region), "%s", myRegion->name);
  } else {
    std::snprintf(status.region, sizeof(status.region), "%s",
                  status.regionSet ? "configurada" : "nao definida");
  }
  return true;
}

bool getNode(size_t index, Node& result) {
  if (!started || !nodeDB || index >= nodeDB->getNumMeshNodes()) return false;

  meshtastic_NodeInfoLite* node = nodeDB->getMeshNodeByIndex(index);
  result = {};
  result.number = node->num;
  result.snr = node->snr;
  result.lastHeard = node->last_heard;
  if (node->has_user && node->user.short_name[0]) {
    std::snprintf(result.shortName, sizeof(result.shortName), "%.5s",
                  node->user.short_name);
  } else {
    std::snprintf(result.shortName, sizeof(result.shortName), "!%04lx",
                  static_cast<unsigned long>(node->num & 0xFFFF));
  }
  return true;
}

bool getLatestMessage(Message& message) {
  message = latestMessage;
  if (!message.available) return false;
  updateSenderName(message);
  return true;
}

bool sendBroadcast(const char* text, char* error, size_t errorCapacity) {
  if (!started || !nodeDB || !service) {
    setError(error, errorCapacity, "Meshtastic nao inicializado.");
    return false;
  }
  if (config.lora.region == meshtastic_Config_LoRaConfig_RegionCode_UNSET) {
    setError(error, errorCapacity, "Defina a regiao LoRa primeiro.");
    return false;
  }
  if (!RadioLibInterface::instance || !config.lora.tx_enabled) {
    setError(error, errorCapacity, "Radio indisponivel ou TX desativada.");
    return false;
  }
  if (!text || !text[0]) {
    setError(error, errorCapacity, "A mensagem esta vazia.");
    return false;
  }

  const size_t length = std::strlen(text);
  if (length > meshtastic_Constants_DATA_PAYLOAD_LEN) {
    setError(error, errorCapacity, "Mensagem demasiado longa.");
    return false;
  }

  meshtastic_MeshPacket* packet = packetPool.allocZeroed();
  if (!packet) {
    setError(error, errorCapacity, "Sem memoria para criar o pacote.");
    return false;
  }

  packet->to = NODENUM_BROADCAST;
  packet->channel = 0;
  packet->want_ack = false;
  packet->decoded.dest = NODENUM_BROADCAST;
  packet->decoded.portnum = meshtastic_PortNum_TEXT_MESSAGE_APP;
  packet->decoded.payload.size = length;
  std::memcpy(packet->decoded.payload.bytes, text, length);
  service->sendToMesh(packet, RX_SRC_LOCAL, true);
  setError(error, errorCapacity, "Mensagem colocada na fila.");
  return true;
}

bool prepareForWifi(char* error, size_t errorCapacity) {
  if (config.network.wifi_enabled) {
    setError(error, errorCapacity,
             "Desative o Wi-Fi Meshtastic antes de usar Sabemos.");
    return false;
  }
#if defined(ARCH_ESP32) && !defined(CONFIG_IDF_TARGET_ESP32S2) && \
    !MESHTASTIC_EXCLUDE_BLUETOOTH
  if (nimbleBluetooth && nimbleBluetooth->isActive() &&
      !nimbleBluetooth->isDeInit) {
    nimbleBluetooth->deinit();
    config.bluetooth.enabled = false;
    bluetoothRestartRequired = true;
  }
#endif
  return true;
}

}  // namespace MeshtasticApp
