#include "MeshtasticApp.h"

// FS/SD antes de qualquer M5GFX: so assim existe drawPngFile(SD, ...).
#include <FS.h>
#include <SD.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "configuration.h"
#include "airtime.h"
#include "gps/RTC.h"
#include "gps/GPS.h"
#ifndef GPS_SERIAL_PORT
#define GPS_SERIAL_PORT Serial1  // como em gps/GPS.cpp
#endif
#include "main.h"
#include "mesh/Channels.h"
#include "mesh/CryptoEngine.h"
#include "mesh/Default.h"
#include "mesh/MeshRadio.h"
#include "mesh/MeshService.h"
#include "mesh/NodeDB.h"
#include "mesh/RadioLibInterface.h"
#include "mesh/Router.h"
#include "modules/TextMessageModule.h"

#include <esp_random.h>
#include <esp_heap_caps.h>

#include <HTTPClient.h>
#include <M5Cardputer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "SPILock.h"

// SdBus.h traz BoardPins.h, cujos nomes (LORA_CS...) colidem com as macros da
// variante do core; a montagem do microSD vem do lado do OS (CardputerOS.cpp).
namespace CardputerOS {
namespace SdBus {
bool mountShared();
}
}

void meshtasticSetup();
void meshtasticLoop();

namespace MeshtasticApp {
namespace {

// O CAP LoRa-1262 / LoRa868 tem antena e filtro para 868-923 MHz: so se
// mostram as regioes do core que cabem nesta faixa.
constexpr float CAP_MIN_MHZ = 862.0f;
constexpr float CAP_MAX_MHZ = 928.5f;
// Pausa antes de o core reiniciar apos mudar o radio (como o menu oficial).
constexpr uint32_t REBOOT_DELAY_MS = 5000;

// Raizes da GlobalSign para tile.openstreetmap.org (cadeia: Atlas R46 DV TLS
// CA -> GlobalSign Root R46, tambem assinada pela Root CA R3). Obtidas de
// secure.globalsign.com e verificadas contra o servidor dos mosaicos.
const char OSM_ROOT_CA[] =
  "-----BEGIN CERTIFICATE-----\n"
  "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\n"
  "-----END CERTIFICATE-----\n"
  "-----BEGIN CERTIFICATE-----\n"
  "MIIDXzCCAkegAwIBAgILBAAAAAABIVhTCKIwDQYJKoZIhvcNAQELBQAwTDEgMB4G\n"
  "A1UECxMXR2xvYmFsU2lnbiBSb290IENBIC0gUjMxEzARBgNVBAoTCkdsb2JhbFNp\n"
  "Z24xEzARBgNVBAMTCkdsb2JhbFNpZ24wHhcNMDkwMzE4MTAwMDAwWhcNMjkwMzE4\n"
  "MTAwMDAwWjBMMSAwHgYDVQQLExdHbG9iYWxTaWduIFJvb3QgQ0EgLSBSMzETMBEG\n"
  "A1UEChMKR2xvYmFsU2lnbjETMBEGA1UEAxMKR2xvYmFsU2lnbjCCASIwDQYJKoZI\n"
  "hvcNAQEBBQADggEPADCCAQoCggEBAMwldpB5BngiFvXAg7aEyiie/QV2EcWtiHL8\n"
  "RgJDx7KKnQRfJMsuS+FggkbhUqsMgUdwbN1k0ev1LKMPgj0MK66X17YUhhB5uzsT\n"
  "gHeMCOFJ0mpiLx9e+pZo34knlTifBtc+ycsmWQ1z3rDI6SYOgxXG71uL0gRgykmm\n"
  "KPZpO/bLyCiR5Z2KYVc3rHQU3HTgOu5yLy6c+9C7v/U9AOEGM+iCK65TpjoWc4zd\n"
  "QQ4gOsC0p6Hpsk+QLjJg6VfLuQSSaGjlOCZgdbKfd/+RFO+uIEn8rUAVSNECMWEZ\n"
  "XriX7613t2Saer9fwRPvm2L7DWzgVGkWqQPabumDk3F2xmmFghcCAwEAAaNCMEAw\n"
  "DgYDVR0PAQH/BAQDAgEGMA8GA1UdEwEB/wQFMAMBAf8wHQYDVR0OBBYEFI/wS3+o\n"
  "LkUkrk1Q+mOai97i3Ru8MA0GCSqGSIb3DQEBCwUAA4IBAQBLQNvAUKr+yAzv95ZU\n"
  "RUm7lgAJQayzE4aGKAczymvmdLm6AC2upArT9fHxD4q/c2dKg8dEe3jgr25sbwMp\n"
  "jjM5RcOO5LlXbKr8EpbsU8Yt5CRsuZRj+9xTaGdWPoO4zzUhw8lo/s7awlOqzJCK\n"
  "6fBdRoyV3XpYKBovHd7NADdBj+1EbddTKJd+82cEHhXXipa0095MJ6RMG3NzdvQX\n"
  "mcIfeg7jLQitChws/zyrVQ4PkX4268NXSb7hLi18YIvDQVETI53O9zJrlAGomecs\n"
  "Mx86OyXShkDOOyyGeMlhLxS67ttVb9+E7gUJTb0o2HLO02JQZR7rkpeDMdmztcpH\n"
  "WD9f\n"
  "-----END CERTIFICATE-----\n";

// A politica de uso dos mosaicos pede um User-Agent que identifique a app.
constexpr const char* MAP_USER_AGENT = "CardputerOS/0.3 Meshtastic-map (ESP32-S3)";
constexpr size_t MAX_TILE_BYTES = 120 * 1024;
constexpr const char* ARCHIVE_PATH = "/meshtastic/mensagens.txt";

bool started = false;
bool observerAttached = false;
bool bluetoothRestartRequired = false;

struct StoredMessage {
  Message message;
  uint32_t receivedAt;  // millis()
  uint32_t epoch;       // hora UTC (0 se o relogio nao estava acertado)
  bool restored;        // lida do microSD no arranque
};
StoredMessage history[MAX_MESSAGES] = {};
size_t historyHead = 0;   // proxima posicao a escrever
size_t historySize = 0;
size_t unreadCount = 0;
// Mensagens no historico ainda por escrever no microSD (as mais recentes).
size_t pendingSave = 0;
uint32_t lastSaveAttempt = 0;
bool archiveLoaded = false;
bool archiveOk = false;
size_t archivedCount = 0;

void saveArchive();
void loadArchive();

void setError(char* error, size_t capacity, const char* text) {
  if (error && capacity) std::snprintf(error, capacity, "%s", text);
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

void nodeShortName(uint32_t number, char* out, size_t capacity) {
  if (nodeDB) {
    const meshtastic_NodeInfoLite* node = nodeDB->getMeshNode(number);
    if (node && node->has_user && node->user.short_name[0]) {
      std::snprintf(out, capacity, "%.5s", node->user.short_name);
      return;
    }
  }
  std::snprintf(out, capacity, "!%04lx",
                static_cast<unsigned long>(number & 0xFFFF));
}

void store(const Message& message, uint32_t epoch, bool restored) {
  history[historyHead] = {message, millis(), epoch, restored};
  historyHead = (historyHead + 1) % MAX_MESSAGES;
  if (historySize < MAX_MESSAGES) ++historySize;
}

// Guarda no historico em RAM; a escrita no microSD fica para update(), fora
// do callback do radio.
void remember(const Message& message) {
  store(message, getValidTime(RTCQualityDevice), false);
  if (pendingSave < MAX_MESSAGES) ++pendingSave;
}

// Registo dos ultimos pacotes LoRa (qualquer porto), para a vista de pacotes. Um modulo
// do core ve todos os pacotes que a radio recebe (MeshModule::callModules); o construtor
// regista-o sozinho, por isso so o criamos em begin().
constexpr size_t PACKET_LOG_CAPACITY = 12;
Packet packetLog[PACKET_LOG_CAPACITY];
size_t packetLogCount = 0;
size_t packetLogHead = 0;  // proxima posicao a escrever

class PacketLogModule : public MeshModule {
 public:
  PacketLogModule() : MeshModule("PacketLog") {}

  bool wantPacket(const meshtastic_MeshPacket* packet) override { return packet != nullptr; }

  ProcessMessage handleReceived(const meshtastic_MeshPacket& mp) override {
    Packet entry = {};
    entry.from = mp.from;
    entry.to = mp.to;
    entry.portnum = mp.which_payload_variant == meshtastic_MeshPacket_decoded_tag
                        ? static_cast<uint8_t>(mp.decoded.portnum)
                        : 0;
    entry.hopsUsed = mp.hop_start >= mp.hop_limit ? static_cast<uint8_t>(mp.hop_start - mp.hop_limit) : 0;
    entry.channel = static_cast<uint8_t>(mp.channel);
    entry.rssi = static_cast<int8_t>(mp.rx_rssi);
    entry.snr = mp.rx_snr;
    entry.atMs = millis();
    packetLog[packetLogHead] = entry;
    packetLogHead = (packetLogHead + 1) % PACKET_LOG_CAPACITY;
    if (packetLogCount < PACKET_LOG_CAPACITY) ++packetLogCount;
    return ProcessMessage::CONTINUE;  // os outros modulos continuam a tratar o pacote
  }
};

PacketLogModule* packetLogModule = nullptr;

class TextObserver : public Observer<const meshtastic_MeshPacket*> {
 protected:
  int onNotify(const meshtastic_MeshPacket* packet) override {
    if (!packet ||
        packet->decoded.portnum != meshtastic_PortNum_TEXT_MESSAGE_APP) {
      return 0;
    }
    Message message = {};
    message.available = true;
    message.sender = packet->from;
    message.to = packet->to;
    message.direct = nodeDB && packet->to == nodeDB->getNodeNum();
    message.channel = packet->channel;
    copyAscii(message.text, sizeof(message.text), packet->decoded.payload.bytes,
              packet->decoded.payload.size);
    remember(message);
    ++unreadCount;
    Serial.printf("[I] mesh: mensagem de !%08lx canal %u%s: %s\n",
                  static_cast<unsigned long>(packet->from),
                  static_cast<unsigned>(packet->channel),
                  message.direct ? " (direta)" : "", message.text);
    return 0;
  }
};

TextObserver textObserver;

// Mesmo procedimento do menu do core (graphics/draw/MenuHandler.cpp) e do
// AdminModule quando a regiao e definida pela primeira vez.
void applyFirstRegionSetup() {
#if !(MESHTASTIC_EXCLUDE_PKI_KEYGEN || MESHTASTIC_EXCLUDE_PKI)
  if (!owner.is_licensed && crypto) {
    bool keygenSuccess = false;
    if (config.security.private_key.size == 32) {
      keygenSuccess = crypto->regeneratePublicKey(
        config.security.public_key.bytes, config.security.private_key.bytes);
    } else {
      crypto->generateKeyPair(config.security.public_key.bytes,
                              config.security.private_key.bytes);
      keygenSuccess = true;
    }
    if (keygenSuccess) {
      config.security.public_key.size = 32;
      config.security.private_key.size = 32;
      owner.public_key.size = 32;
      std::memcpy(owner.public_key.bytes, config.security.public_key.bytes, 32);
    }
  }
#endif
}

bool ready(char* error, size_t capacity) {
  if (!started || !nodeDB || !service) {
    setError(error, capacity, "Meshtastic nao inicializado.");
    return false;
  }
  return true;
}

void scheduleReboot() { rebootAtMsec = millis() + REBOOT_DELAY_MS; }

}  // namespace

void begin() {
  if (started) return;
  meshtasticSetup();
#ifdef CARDPUTER_DEBUG_MIRROR
  // Com o espelho de depuracao (copia do ecra de ~64 KB) sobram ~52 KB de
  // heap e o NimBLE bloqueava o arranque no aparelho real ("Init the NimBLE
  // bluetooth module" sem mais nada). So nesta variante, o BLE fica
  // desligado em memoria (nao e gravado): o firmware normal mantem-no.
  config.bluetooth.enabled = false;
  Serial.println("[W] mesh: BLE desligado nesta variante de depuracao (memoria)");
#endif
  started = true;
  if (!packetLogModule) packetLogModule = new PacketLogModule();
  if (textMessageModule) {
    textObserver.observe(textMessageModule);
    observerAttached = true;
  }
}

void update() {
  if (!started) return;
  meshtasticLoop();
  if (!archiveLoaded) {
    archiveLoaded = true;
    loadArchive();
  }
  // Escreve em lote; sem microSD tenta de novo de 30 em 30 s.
  if (pendingSave &&
      static_cast<uint32_t>(millis() - lastSaveAttempt) >= (archiveOk ? 1000u : 30000u)) {
    lastSaveAttempt = millis();
    saveArchive();
  }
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
  status.rebootPending = rebootAtMsec != 0;
  status.nodeCount = nodeDB->getNumMeshNodes();
  status.unread = unreadCount;
  if (airTime) {
    status.channelUtil = airTime->channelUtilizationPercent();
    status.airUtilTx = airTime->utilizationTXPercent();
  }
  std::snprintf(status.preset, sizeof(status.preset), "%s",
                presetName(static_cast<uint8_t>(config.lora.modem_preset)));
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
  result.hasSignal = node->last_heard != 0 && std::isfinite(node->snr);
  result.self = node->num == nodeDB->getNodeNum();
  result.hopsAway = node->has_hops_away ? node->hops_away : 0xFF;
  if (node->has_device_metrics) {
    const auto& metrics = node->device_metrics;
    result.hasBattery = metrics.has_battery_level;
    result.batteryLevel = metrics.battery_level;
    result.hasVoltage = metrics.has_voltage && std::isfinite(metrics.voltage);
    result.voltage = metrics.voltage;
  }
  if (node->has_position &&
      node->position.latitude_i >= -900000000 && node->position.latitude_i <= 900000000 &&
      node->position.longitude_i >= -1800000000 && node->position.longitude_i <= 1800000000 &&
      (node->position.latitude_i != 0 || node->position.longitude_i != 0)) {
    result.hasPosition = true;
    result.latitude = node->position.latitude_i * 1e-7;
    result.longitude = node->position.longitude_i * 1e-7;
    result.altitude = node->position.altitude;
  }
  const uint32_t now = getTime();
  result.lastHeard = node->last_heard && now >= node->last_heard
                       ? now - node->last_heard
                       : 0;
  nodeShortName(node->num, result.shortName, sizeof(result.shortName));
  if (node->has_user && node->user.long_name[0]) {
    std::snprintf(result.longName, sizeof(result.longName), "%s",
                  node->user.long_name);
  } else {
    std::snprintf(result.longName, sizeof(result.longName), "%s",
                  result.shortName);
  }
  return true;
}

size_t messageCount() { return historySize; }

size_t packetCount() { return packetLogCount; }

bool getPacket(size_t index, Packet& packet) {
  if (index >= packetLogCount) return false;
  // Indice 0 = o mais recente (a posicao anterior a escrita).
  const size_t slot = (packetLogHead + PACKET_LOG_CAPACITY - 1 - index) % PACKET_LOG_CAPACITY;
  packet = packetLog[slot];
  return true;
}

bool getMessage(size_t index, Message& message) {
  message = {};
  if (index >= historySize) return false;
  const size_t slot = (historyHead + MAX_MESSAGES - 1 - index) % MAX_MESSAGES;
  message = history[slot].message;
  if (!history[slot].restored) {
    message.ageSeconds = (millis() - history[slot].receivedAt) / 1000;
  } else {
    const uint32_t now = getValidTime(RTCQualityDevice);
    message.ageSeconds = now && history[slot].epoch && now >= history[slot].epoch
                             ? now - history[slot].epoch
                             : AGE_UNKNOWN;
  }
  nodeShortName(message.sender, message.senderName, sizeof(message.senderName));
  return true;
}

bool getLatestMessage(Message& message) {
  // A ultima mensagem recebida (as enviadas tambem ficam no historico).
  for (size_t i = 0; i < historySize; ++i) {
    if (getMessage(i, message) && !message.outgoing) return true;
  }
  message = {};
  return false;
}

void markRead() { unreadCount = 0; }

bool sendText(const char* text, uint8_t channel, uint32_t to, char* error,
              size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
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
  if (channel >= MAX_CHANNELS ||
      channels.getByIndex(channel).role ==
          meshtastic_Channel_Role_DISABLED) {
    setError(error, errorCapacity, "Canal desativado.");
    return false;
  }
  if (!router) {
    setError(error, errorCapacity, "Router indisponivel.");
    return false;
  }

  meshtastic_MeshPacket* packet = router->allocForSending();
  if (!packet) {
    setError(error, errorCapacity, "Sem memoria para criar o pacote.");
    return false;
  }
  const bool direct = to != BROADCAST;
  packet->to = direct ? to : NODENUM_BROADCAST;
  packet->channel = channel;
  // Mensagens diretas pedem confirmacao de entrega, como a app oficial.
  packet->want_ack = direct;
  packet->decoded.portnum = meshtastic_PortNum_TEXT_MESSAGE_APP;
  packet->decoded.payload.size = length;
  std::memcpy(packet->decoded.payload.bytes, text, length);

  Message message = {};
  message.available = true;
  message.outgoing = true;
  message.direct = direct;
  message.sender = nodeDB->getNodeNum();
  message.to = packet->to;
  message.channel = channel;
  std::snprintf(message.text, sizeof(message.text), "%s", text);
  remember(message);

  service->sendToMesh(packet, RX_SRC_LOCAL, true);
  Serial.printf("[I] mesh: enviada para %s canal %u: %s\n",
                direct ? "no" : "todos", static_cast<unsigned>(channel), text);
  setError(error, errorCapacity, "Mensagem colocada na fila.");
  return true;
}

bool sendBroadcast(const char* text, char* error, size_t errorCapacity) {
  return sendText(text, 0, BROADCAST, error, errorCapacity);
}

bool prepareForWifi(char* error, size_t errorCapacity) {
  if (!started) return true;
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

bool wifiOwnedByMesh() { return started && config.network.wifi_enabled; }

// --- Definicoes -----------------------------------------------------------

namespace {
bool regionFits(const RegionInfo& region) {
  return region.code != meshtastic_Config_LoRaConfig_RegionCode_UNSET &&
         region.freqStart >= CAP_MIN_MHZ && region.freqEnd <= CAP_MAX_MHZ;
}
}  // namespace

size_t regionCount() {
  size_t count = 0;
  for (const RegionInfo* r = regions;
       r->code != meshtastic_Config_LoRaConfig_RegionCode_UNSET; ++r) {
    if (regionFits(*r)) ++count;
  }
  return count;
}

bool getRegion(size_t index, RegionOption& option) {
  option = {};
  for (const RegionInfo* r = regions;
       r->code != meshtastic_Config_LoRaConfig_RegionCode_UNSET; ++r) {
    if (!regionFits(*r)) continue;
    if (index-- == 0) {
      option.code = static_cast<uint8_t>(r->code);
      std::snprintf(option.name, sizeof(option.name), "%s", r->name);
      option.freqStart = r->freqStart;
      option.freqEnd = r->freqEnd;
      option.dutyCycle = r->dutyCycle;
      return true;
    }
  }
  return false;
}

bool getSettings(Settings& settings) {
  settings = {};
  if (!started || !nodeDB) return false;
  settings.region = static_cast<uint8_t>(config.lora.region);
  settings.modemPreset = static_cast<uint8_t>(config.lora.modem_preset);
  settings.txEnabled = config.lora.tx_enabled;
  settings.hopLimit = static_cast<uint8_t>(config.lora.hop_limit);
  settings.nodeNumber = nodeDB->getNodeNum();
  std::snprintf(settings.longName, sizeof(settings.longName), "%s",
                owner.long_name);
  std::snprintf(settings.shortName, sizeof(settings.shortName), "%s",
                owner.short_name);
  return true;
}

// Regiao LoRa no cartao: a NVS nao a guarda entre arranques neste aparelho.
constexpr const char* REGION_PATH = "/malha-regiao.txt";

void saveRegionToSd(uint8_t code) {
  if (!CardputerOS::SdBus::mountShared()) return;
  if (SD.exists(REGION_PATH)) SD.remove(REGION_PATH);
  File file = SD.open(REGION_PATH, FILE_WRITE);
  if (!file) return;
  char text[8];
  std::snprintf(text, sizeof(text), "%u", static_cast<unsigned>(code));
  file.print(text);
  file.close();
}

bool setRegion(uint8_t code, char* error, size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
  bool valid = false;
  RegionOption option = {};
  for (size_t i = 0; getRegion(i, option); ++i) {
    if (option.code == code) valid = true;
  }
  if (!valid) {
    setError(error, errorCapacity, "Regiao fora da faixa do CAP.");
    return false;
  }
  if (config.lora.region == code) {
    setError(error, errorCapacity, "Regiao ja definida.");
    return true;
  }
  const bool firstTime =
      config.lora.region == meshtastic_Config_LoRaConfig_RegionCode_UNSET;
  config.lora.region =
      static_cast<meshtastic_Config_LoRaConfig_RegionCode>(code);
  int changes = SEGMENT_CONFIG;
  if (firstTime) applyFirstRegionSetup();
  config.lora.tx_enabled = true;
  saveRegionToSd(code);
  initRegion();
  if (myRegion->dutyCycle < 100) config.lora.ignore_mqtt = true;
  if (std::strncmp(moduleConfig.mqtt.root, default_mqtt_root,
                   std::strlen(default_mqtt_root)) == 0) {
    std::snprintf(moduleConfig.mqtt.root, sizeof(moduleConfig.mqtt.root),
                  "%s/%s", default_mqtt_root, myRegion->name);
    changes |= SEGMENT_MODULECONFIG;
  }
  service->reloadConfig(changes);
  scheduleReboot();
  Serial.printf("[I] mesh: regiao %s gravada; a reiniciar\n", myRegion->name);
  setError(error, errorCapacity, "Regiao gravada. A reiniciar...");
  return true;
}

bool setModemPreset(uint8_t code, char* error, size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
  bool valid = false;
  for (const auto& preset : PRESETS) valid = valid || preset.code == code;
  if (!valid) {
    setError(error, errorCapacity, "Pre-definicao invalida.");
    return false;
  }
  if (config.lora.use_preset && config.lora.modem_preset == code) {
    setError(error, errorCapacity, "Pre-definicao ja ativa.");
    return true;
  }
  config.lora.use_preset = true;
  config.lora.modem_preset =
      static_cast<meshtastic_Config_LoRaConfig_ModemPreset>(code);
  config.lora.channel_num = 0;
  config.lora.override_frequency = 0;
  service->reloadConfig(SEGMENT_CONFIG);
  scheduleReboot();
  setError(error, errorCapacity, "Pre-definicao gravada. A reiniciar...");
  return true;
}

bool setTxEnabled(bool enabled, char* error, size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
  config.lora.tx_enabled = enabled;
  service->reloadConfig(SEGMENT_CONFIG);
  setError(error, errorCapacity, enabled ? "TX ativada." : "TX desativada.");
  return true;
}

bool setHopLimit(uint8_t hops, char* error, size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
  if (hops < 1 || hops > 7) {
    setError(error, errorCapacity, "Saltos entre 1 e 7.");
    return false;
  }
  config.lora.hop_limit = hops;
  service->reloadConfig(SEGMENT_CONFIG);
  setError(error, errorCapacity, "Limite de saltos gravado.");
  return true;
}

bool setOwner(const char* longName, const char* shortName, char* error,
              size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
  if (longName && longName[0]) {
    std::snprintf(owner.long_name, sizeof(owner.long_name), "%s", longName);
  }
  if (shortName && shortName[0]) {
    std::snprintf(owner.short_name, sizeof(owner.short_name), "%s", shortName);
  }
  std::snprintf(owner.id, sizeof(owner.id), "!%08x",
                static_cast<unsigned>(nodeDB->getNodeNum()));
  // Anuncia o novo nome na malha e grava (como AdminModule::handleSetOwner,
  // mas sem reiniciar).
  service->reloadOwner(true);
  service->reloadConfig(SEGMENT_DEVICESTATE | SEGMENT_NODEDATABASE);
  setError(error, errorCapacity, "Nome gravado.");
  return true;
}

bool getChannel(size_t index, Channel& channel) {
  channel = {};
  if (!started || index >= MAX_CHANNELS) return false;
  const meshtastic_Channel& source =
      channels.getByIndex(static_cast<ChannelIndex>(index));
  channel.index = static_cast<uint8_t>(index);
  channel.role = static_cast<ChannelRole>(source.role);
  channel.encrypted = source.settings.psk.size > 0;
  channel.defaultKey = source.settings.psk.size == 1;
  std::snprintf(channel.name, sizeof(channel.name), "%s",
                channels.getName(static_cast<ChannelIndex>(index)));
  return true;
}

bool addChannel(const char* name, char* error, size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
  if (!name || !name[0] || std::strlen(name) > 11) {
    setError(error, errorCapacity, "Nome com 1 a 11 caracteres.");
    return false;
  }
  for (size_t i = 1; i < MAX_CHANNELS; ++i) {
    const meshtastic_Channel& existing =
        channels.getByIndex(static_cast<ChannelIndex>(i));
    if (existing.role != meshtastic_Channel_Role_DISABLED) continue;

    meshtastic_Channel channel = meshtastic_Channel_init_default;
    channel.index = static_cast<int8_t>(i);
    channel.has_settings = true;
    channel.role = meshtastic_Channel_Role_SECONDARY;
    std::snprintf(channel.settings.name, sizeof(channel.settings.name), "%s",
                  name);
    channel.settings.psk.size = 32;
    esp_fill_random(channel.settings.psk.bytes, 32);
    channels.setChannel(channel);
    channels.onConfigChanged();
    service->reloadConfig(SEGMENT_CHANNELS);
    std::snprintf(error, errorCapacity, "Canal %u criado.",
                  static_cast<unsigned>(i));
    return true;
  }
  setError(error, errorCapacity, "Sem espaco: maximo de 8 canais.");
  return false;
}

bool deleteChannel(size_t index, char* error, size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
  if (index == 0 || index >= MAX_CHANNELS) {
    setError(error, errorCapacity, "O canal primario nao se apaga.");
    return false;
  }
  meshtastic_Channel channel = meshtastic_Channel_init_default;
  channel.index = static_cast<int8_t>(index);
  channel.role = meshtastic_Channel_Role_DISABLED;
  channels.setChannel(channel);
  channels.onConfigChanged();
  service->reloadConfig(SEGMENT_CHANNELS);
  setError(error, errorCapacity, "Canal apagado.");
  return true;
}

// --- Posicao, memoria e mapa ------------------------------------------------

bool getOwnPosition(Position& position) {
  position = {};
  if (!started || !nodeDB) return false;
  position.satellites = localPosition.sats_in_view;
  const meshtastic_NodeInfoLite* self = nodeDB->getMeshNode(nodeDB->getNodeNum());
  if (self && self->has_position &&
      (self->position.latitude_i != 0 || self->position.longitude_i != 0)) {
    position.valid = true;
    position.latitude = self->position.latitude_i * 1e-7;
    position.longitude = self->position.longitude_i * 1e-7;
    position.altitude = self->position.altitude;
  } else if (localPosition.latitude_i != 0 || localPosition.longitude_i != 0) {
    position.valid = true;
    position.latitude = localPosition.latitude_i * 1e-7;
    position.longitude = localPosition.longitude_i * 1e-7;
    position.altitude = localPosition.altitude;
  }
  return position.valid;
}

bool getMemory(Memory& memory) {
  memory = {};
  memory.freeHeap = ESP.getFreeHeap();
  memory.minFreeHeap = ESP.getMinFreeHeap();
  memory.largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  memory.totalHeap = ESP.getHeapSize();
  memory.sketchBytes = ESP.getSketchSize();
  memory.sketchCapacity = ESP.getSketchSize() + ESP.getFreeSketchSpace();
  if (started && nodeDB) {
    memory.nodesUsed = nodeDB->getNumMeshNodes();
    memory.nodesMax = MAX_NUM_NODES;
    memory.nodeTableBytes = memory.nodesMax * sizeof(meshtastic_NodeInfoLite);
  }
  return true;
}

bool resetNodes(char* error, size_t errorCapacity) {
  if (!ready(error, errorCapacity)) return false;
  nodeDB->resetNodes();
  clearMessages();
  setError(error, errorCapacity, "Lista de nos apagada.");
  return true;
}

void clearMessages() {
  if (pendingSave) saveArchive();
  historyHead = 0;
  historySize = 0;
  unreadCount = 0;
  pendingSave = 0;
  // O ficheiro fica como arquivo; a marca impede que o arranque seguinte
  // volte a carregar as mensagens apagadas.
  concurrency::LockGuard guard(spiLock);
  if (!CardputerOS::SdBus::mountShared()) return;
  File file = SD.open(ARCHIVE_PATH, FILE_APPEND);
  if (file) {
    file.print("#apagadas\n");
    file.close();
  }
}

// --- Arquivo de mensagens no microSD ------------------------------------------
// Uma linha por mensagem, separada por tabs:
//   hora_utc  E|R  D|C  !de  !para  canal  texto
// O texto ja vem em ASCII imprimivel (copyAscii), sem tabs nem mudancas de linha.

namespace {

bool parseArchiveLine(const char* line, Message& message, uint32_t& epoch) {
  char direction = 0, kind = 0;
  unsigned long from = 0, to = 0;
  unsigned channel = 0;
  int consumed = 0;
  unsigned long time = 0;
  if (std::sscanf(line, "%lu\t%c\t%c\t!%lx\t!%lx\t%u\t%n", &time, &direction, &kind, &from,
                  &to, &channel, &consumed) < 6 ||
      consumed <= 0) {
    return false;
  }
  message = {};
  message.available = true;
  message.outgoing = direction == 'E';
  message.direct = kind == 'D';
  message.sender = static_cast<uint32_t>(from);
  message.to = static_cast<uint32_t>(to);
  message.channel = static_cast<uint8_t>(channel);
  std::snprintf(message.text, sizeof(message.text), "%s", line + consumed);
  epoch = static_cast<uint32_t>(time);
  return true;
}

void loadArchive() {
  // Le so o fim do ficheiro (as ultimas ~3 KB chegam para 12 mensagens), linha
  // a linha, com um buffer fixo: nao usa String nem heap.
  Message restored[MAX_MESSAGES];
  uint32_t epochs[MAX_MESSAGES];
  size_t count = 0;
  {
    concurrency::LockGuard guard(spiLock);
    if (!CardputerOS::SdBus::mountShared()) return;
    archiveOk = true;
    // Primeiro arranque: ainda nao ha arquivo. SD.open() de um caminho
    // inexistente regista um erro do VFS ("no permits for creation").
    if (!SD.exists(ARCHIVE_PATH)) return;
    File file = SD.open(ARCHIVE_PATH, FILE_READ);
    if (!file) return;
    const size_t size = file.size();
    const size_t tail = 3072;
    if (size > tail) {
      file.seek(size - tail);
      while (file.available() && file.read() != '\n') {
      }
    }
    char line[160];
    size_t length = 0;
    while (file.available()) {
      const int c = file.read();
      if (c < 0) break;
      if (c != '\n') {
        if (length + 1 < sizeof(line)) line[length++] = static_cast<char>(c);
        continue;
      }
      line[length] = '\0';
      length = 0;
      if (std::strcmp(line, "#apagadas") == 0) {
        count = 0;
        continue;
      }
      Message message = {};
      uint32_t epoch = 0;
      if (!parseArchiveLine(line, message, epoch)) continue;
      if (count == MAX_MESSAGES) {
        std::memmove(restored, restored + 1, sizeof(Message) * (MAX_MESSAGES - 1));
        std::memmove(epochs, epochs + 1, sizeof(uint32_t) * (MAX_MESSAGES - 1));
        --count;
      }
      restored[count] = message;
      epochs[count] = epoch;
      ++count;
    }
    file.close();
  }
  // As que chegaram durante o arranque ficam depois das antigas.
  StoredMessage fresh[MAX_MESSAGES];
  const size_t freshCount = historySize;
  for (size_t i = 0; i < freshCount; ++i) {
    fresh[i] = history[(historyHead + MAX_MESSAGES - freshCount + i) % MAX_MESSAGES];
  }
  historyHead = 0;
  historySize = 0;
  for (size_t i = 0; i < count; ++i) store(restored[i], epochs[i], true);
  for (size_t i = 0; i < freshCount; ++i) {
    history[historyHead] = fresh[i];
    historyHead = (historyHead + 1) % MAX_MESSAGES;
    if (historySize < MAX_MESSAGES) ++historySize;
  }
  archivedCount = count;
  Serial.printf("[I] mesh: %u mensagem(ns) recuperada(s) do microSD\n",
                static_cast<unsigned>(count));
}

void saveArchive() {
  concurrency::LockGuard guard(spiLock);
  if (!CardputerOS::SdBus::mountShared()) {
    archiveOk = false;
    return;
  }
  archiveOk = true;
  SD.mkdir("/meshtastic");
  File file = SD.open(ARCHIVE_PATH, FILE_APPEND);
  if (!file) {
    archiveOk = false;
    return;
  }
  const size_t count = std::min(pendingSave, historySize);
  bool ok = true;
  for (size_t i = count; ok && i > 0; --i) {
    const StoredMessage& stored = history[(historyHead + MAX_MESSAGES - i) % MAX_MESSAGES];
    char line[160];
    const int length = std::snprintf(
        line, sizeof(line), "%lu\t%c\t%c\t!%08lx\t!%08lx\t%u\t%s\n",
        static_cast<unsigned long>(stored.epoch), stored.message.outgoing ? 'E' : 'R',
        stored.message.direct ? 'D' : 'C', static_cast<unsigned long>(stored.message.sender),
        static_cast<unsigned long>(stored.message.to),
        static_cast<unsigned>(stored.message.channel), stored.message.text);
    ok = length > 0 && file.write(reinterpret_cast<const uint8_t*>(line), length) ==
                           static_cast<size_t>(length);
    if (ok) {
      --pendingSave;
      ++archivedCount;
    }
  }
  file.close();
  if (!ok) archiveOk = false;
}

}  // namespace

bool getArchiveStatus(ArchiveStatus& status) {
  status = {};
  status.available = archiveOk;
  status.pending = pendingSave;
  status.saved = archivedCount;
  return true;
}

namespace {
void tilePath(char* out, size_t capacity, int zoom, int x, int y, const char* ext) {
  std::snprintf(out, capacity, "/mapas/osm/%d/%d/%d.%s", zoom, x, y, ext);
}

bool validTile(int zoom, int x, int y) {
  if (zoom < 0 || zoom > 19) return false;
  const int count = 1 << zoom;
  return x >= 0 && y >= 0 && x < count && y < count;
}
}  // namespace

bool hasMapTile(int zoom, int x, int y) {
  if (!validTile(zoom, x, y)) return false;
  char path[48];
  tilePath(path, sizeof(path), zoom, x, y, "png");
  // O microSD partilha o SPI com o radio LoRa: o mesmo trinco do core.
  concurrency::LockGuard guard(spiLock);
  return CardputerOS::SdBus::mountShared() && SD.exists(path);
}

bool wifiReady() { return WiFi.status() == WL_CONNECTED; }

bool drawMapTile(int zoom, int x, int y, int screenX, int screenY, int clipTop,
                 int clipHeight) {
  if (!validTile(zoom, x, y)) return false;
  // Descodificar PNG precisa de um bloco grande (zlib); sem ele, o desenho
  // falharia a meio. A app usa a grelha simples.
  if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < MIN_BLOCK_PNG) return false;
  char path[48];
  tilePath(path, sizeof(path), zoom, x, y, "png");
  concurrency::LockGuard guard(spiLock);
  if (!CardputerOS::SdBus::mountShared() || !SD.exists(path)) return false;
  auto& display = M5Cardputer.Display;
  display.setClipRect(0, clipTop, display.width(), clipHeight);
  const bool drawn = display.drawPngFile(SD, path, screenX, screenY);
  display.clearClipRect();
  return drawn;
}

bool downloadMapTile(int zoom, int x, int y, char* error, size_t errorCapacity) {
  if (!validTile(zoom, x, y)) {
    setError(error, errorCapacity, "Mosaico fora do mapa.");
    return false;
  }
  if (WiFi.status() != WL_CONNECTED) {
    setError(error, errorCapacity, "Sem Wi-Fi: ligue em Sabemos.");
    return false;
  }
  if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < MIN_BLOCK_HTTPS) {
    setError(error, errorCapacity, "Memoria insuficiente para HTTPS.");
    return false;
  }
  char url[96];
  std::snprintf(url, sizeof(url), "https://tile.openstreetmap.org/%d/%d/%d.png", zoom, x, y);
  WiFiClientSecure client;
  client.setCACert(OSM_ROOT_CA);
  HTTPClient http;
  http.setUserAgent(MAP_USER_AGENT);
  http.setTimeout(10000);
  if (!http.begin(client, url)) {
    setError(error, errorCapacity, "Nao foi possivel iniciar HTTPS.");
    return false;
  }
  const int code = http.GET();
  if (code != HTTP_CODE_OK) {
    std::snprintf(error, errorCapacity, "Mosaico: HTTP %d.", code);
    http.end();
    return false;
  }
  const int length = http.getSize();
  if (length > static_cast<int>(MAX_TILE_BYTES)) {
    setError(error, errorCapacity, "Mosaico demasiado grande.");
    http.end();
    return false;
  }

  char dir[40];
  char temp[48];
  char finalPath[48];
  tilePath(temp, sizeof(temp), zoom, x, y, "tmp");
  tilePath(finalPath, sizeof(finalPath), zoom, x, y, "png");
  {
    concurrency::LockGuard guard(spiLock);
    if (!CardputerOS::SdBus::mountShared()) {
      setError(error, errorCapacity, "microSD indisponivel.");
      http.end();
      return false;
    }
    SD.mkdir("/mapas");
    SD.mkdir("/mapas/osm");
    std::snprintf(dir, sizeof(dir), "/mapas/osm/%d", zoom);
    SD.mkdir(dir);
    std::snprintf(dir, sizeof(dir), "/mapas/osm/%d/%d", zoom, x);
    SD.mkdir(dir);
    SD.remove(temp);
  }

  WiFiClient* stream = http.getStreamPtr();
  uint8_t buffer[1024];
  size_t total = 0;
  int remaining = length;
  bool ok = true;
  const uint32_t startMs = millis();
  while (http.connected() && (remaining > 0 || remaining == -1)) {
    const size_t available = stream->available();
    if (!available) {
      if (millis() - startMs > 15000) {
        ok = false;
        break;
      }
      delay(5);
      continue;
    }
    const int got = stream->readBytes(buffer, std::min(available, sizeof(buffer)));
    if (got <= 0) break;
    if (total == 0 && (got < 8 || buffer[1] != 'P' || buffer[2] != 'N' || buffer[3] != 'G')) {
      ok = false;
      break;
    }
    total += got;
    if (total > MAX_TILE_BYTES) {
      ok = false;
      break;
    }
    concurrency::LockGuard guard(spiLock);
    File file = SD.open(temp, FILE_APPEND);
    if (!file || file.write(buffer, got) != static_cast<size_t>(got)) {
      ok = false;
      if (file) file.close();
      break;
    }
    file.close();
    if (remaining > 0) remaining -= got;
  }
  http.end();

  concurrency::LockGuard guard(spiLock);
  if (!ok || total == 0 || (length > 0 && total != static_cast<size_t>(length))) {
    SD.remove(temp);
    setError(error, errorCapacity, "Mosaico incompleto.");
    return false;
  }
  SD.remove(finalPath);
  if (!SD.rename(temp, finalPath)) {
    setError(error, errorCapacity, "Falha a gravar no microSD.");
    return false;
  }
  std::snprintf(error, errorCapacity, "Mosaico %d/%d/%d guardado.", zoom, x, y);
  return true;
}

// --- Cap CC1101 --------------------------------------------------------------

namespace {
bool gpsPaused = false;
}  // namespace

bool beginExternalRadio(char* error, size_t errorCapacity) {
  if (!started) return true;
  if (RadioLibInterface::instance != nullptr) {
    setError(error, errorCapacity, "Cap LoRa ligado: troque pelo CC1101.");
    return false;
  }
#if !MESHTASTIC_EXCLUDE_GPS
  // O GPS do core usa a UART em G15/G13; com o Cap CC1101 esses pinos sao o
  // GDO0 e o comutador de antena RF_SW0.
  if (gps) gps->disable();
  GPS_SERIAL_PORT.end();
  gpsPaused = true;
#endif
  return true;
}

void endExternalRadio() {
#if !MESHTASTIC_EXCLUDE_GPS
  if (!gpsPaused) return;
  gpsPaused = false;
  if (gps) {
    GPS_SERIAL_PORT.begin(GPS_BAUDRATE, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
    gps->enable();
  }
#endif
}

void lockBus() {
  if (spiLock) spiLock->lock();
}

void unlockBus() {
  if (spiLock) spiLock->unlock();
}

}  // namespace MeshtasticApp

// Chamado por src/main.cpp logo depois de criar o NodeDB e antes de o radio arrancar:
// se a NVS deixou a regiao por definir, usa a do cartao ou EU_868 por omissao.
extern "C" void cardputerRestoreRegion(void) {
  if (config.lora.region != meshtastic_Config_LoRaConfig_RegionCode_UNSET) return;
  uint8_t code = meshtastic_Config_LoRaConfig_RegionCode_EU_868;
  if (CardputerOS::SdBus::mountShared() && SD.exists(MeshtasticApp::REGION_PATH)) {
    File file = SD.open(MeshtasticApp::REGION_PATH, FILE_READ);
    if (file) {
      const int value = file.parseInt();
      file.close();
      if (value > 0 && value < 32) code = static_cast<uint8_t>(value);
    }
  }
  config.lora.region = static_cast<meshtastic_Config_LoRaConfig_RegionCode>(code);
  config.lora.tx_enabled = true;
}
