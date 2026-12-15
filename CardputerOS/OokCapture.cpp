#include "Cc1101.h"
#include "OokCapture.h"
#include "SdBus.h"

#include <cstdio>
#include <cstring>

#ifdef CPOS_CC1101_HARDWARE
#include <driver/rmt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/ringbuf.h>
#endif

namespace CardputerOS {
namespace OokCapture {
namespace {

constexpr size_t HEADER_SIZE = 12;
constexpr size_t CHECKSUM_SIZE = 4;
constexpr size_t MAX_FILE_SIZE = HEADER_SIZE + MAX_PULSES * 2 + CHECKSUM_SIZE;
constexpr unsigned MIN_PULSES = 8;
constexpr char DIRECTORY[] = "/radio";
constexpr uint8_t MAGIC[] = {'C', 'P', 'O', 'O', 'K', 1};
int errorCode = 0;

#ifdef CPOS_CC1101_HARDWARE
constexpr rmt_channel_t CHANNEL = RMT_CHANNEL_4;
RingbufHandle_t ring = nullptr;
bool installed = false;
#else
uint16_t simulated[MAX_PULSES] = {};
size_t simulatedCount = 0;
bool active = false;
#endif

void message(char* out, size_t capacity, const char* text) {
  if (capacity) std::snprintf(out, capacity, "%s", text);
}

bool mountCard(char* out, size_t capacity) {
  if (!SdBus::mount(true)) {
    message(out, capacity, "Sem microSD.");
    return false;
  }
  File root = SD.open("/");
  const bool readable = root && root.isDirectory();
  root.close();
  if (!readable) message(out, capacity, "Erro ao ler raiz do microSD.");
  return readable;
}

uint32_t checksum(const uint8_t* bytes, size_t length) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < length; ++i) hash = (hash ^ bytes[i]) * 16777619u;
  return hash;
}

void write32(uint8_t* dest, uint32_t value) {
  for (unsigned i = 0; i < 4; ++i) dest[i] = static_cast<uint8_t>(value >> (8 * i));
}

uint32_t read32(const uint8_t* src) {
  uint32_t value = 0;
  for (unsigned i = 0; i < 4; ++i) value |= static_cast<uint32_t>(src[i]) << (8 * i);
  return value;
}

bool valid(const Recording& recording) {
  if (recording.count < MIN_PULSES || recording.count > MAX_PULSES ||
      recording.frequencyHz < 430000000u || recording.frequencyHz > 440000000u) return false;
  for (size_t i = 0; i < recording.count; ++i) {
    if (!(recording.pulses[i] & 0x7fff)) return false;
    if (i && ((recording.pulses[i] ^ recording.pulses[i - 1]) & 0x8000) == 0) return false;
  }
  return true;
}

}  // namespace

void path(unsigned slot, char* output, size_t capacity) {
  if (capacity) std::snprintf(output, capacity, "/radio/ook%u.bin", slot);
}

bool start() {
  errorCode = 0;
#ifdef CPOS_CC1101_HARDWARE
  if (installed) { errorCode = ESP_ERR_INVALID_STATE; return false; }
  rmt_config_t config{};
  config.rmt_mode = RMT_MODE_RX;
  config.channel = CHANNEL;
  config.gpio_num = GPIO_NUM_15;
  config.clk_div = 80;
  config.mem_block_num = 4;
  config.rx_config.idle_threshold = 3000;
  config.rx_config.filter_en = true;
  config.rx_config.filter_ticks_thresh = 80;
  errorCode = rmt_config(&config);
  if (errorCode != ESP_OK) return false;
  errorCode = rmt_driver_install(CHANNEL, 8192, 0);
  if (errorCode != ESP_OK) return false;
  installed = true;
  errorCode = rmt_get_ringbuf_handle(CHANNEL, &ring);
  if (errorCode == ESP_OK && ring) errorCode = rmt_rx_start(CHANNEL, true);
  else if (errorCode == ESP_OK) errorCode = ESP_ERR_INVALID_STATE;
  if (errorCode != ESP_OK) {
    const int initialError = errorCode;
    if (!stop()) return false;
    errorCode = initialError;
    return false;
  }
  return true;
#else
  if (active) { errorCode = -1; return false; }
  active = true;
  simulatedCount = 0;
  return true;
#endif
}

Result poll(Recording& recording, bool signalPresent) {
#ifdef CPOS_CC1101_HARDWARE
  if (!installed || !ring) { errorCode = ESP_ERR_INVALID_STATE; return Result::Error; }
  size_t bytes = 0;
  auto* items = static_cast<rmt_item32_t*>(xRingbufferReceive(ring, &bytes, 0));
  if (!items) return Result::Waiting;
  const size_t count = bytes / sizeof(rmt_item32_t);
  recording.count = 0;
  Result result = Result::Waiting;
  if (!signalPresent) {
    result = Result::Waiting;
  } else if (bytes % sizeof(rmt_item32_t) || count >= 4 * RMT_MEM_ITEM_NUM) {
    result = Result::Overflow;
  } else {
    for (size_t i = 0; i < count; ++i) {
      if (items[i].duration0)
        recording.pulses[recording.count++] = items[i].duration0 | (items[i].level0 ? 0x8000 : 0);
      if (items[i].duration1)
        recording.pulses[recording.count++] = items[i].duration1 | (items[i].level1 ? 0x8000 : 0);
    }
    if (recording.count >= MIN_PULSES) result = valid(recording) ? Result::Captured : Result::Error;
  }
  vRingbufferReturnItem(ring, items);
  if (result == Result::Waiting) {
    errorCode = rmt_rx_start(CHANNEL, true);
    if (errorCode != ESP_OK) result = Result::Error;
  } else if (result == Result::Error) {
    errorCode = ESP_ERR_INVALID_RESPONSE;
  }
  return result;
#else
  if (!active) { errorCode = -1; return Result::Error; }
  if (!simulatedCount) return Result::Waiting;
  if (!signalPresent) { simulatedCount = 0; return Result::Waiting; }
  recording.count = static_cast<uint16_t>(simulatedCount);
  std::memcpy(recording.pulses, simulated, simulatedCount * sizeof(uint16_t));
  simulatedCount = 0;
  if (!valid(recording)) { errorCode = -2; return Result::Error; }
  return Result::Captured;
#endif
}

bool stop() {
#ifdef CPOS_CC1101_HARDWARE
  if (!installed) return true;
  const int rxError = rmt_rx_stop(CHANNEL);
  const int uninstallError = rmt_driver_uninstall(CHANNEL);
  if (uninstallError == ESP_OK) {
    installed = false;
    ring = nullptr;
    pinMode(15, INPUT);
  }
  errorCode = uninstallError != ESP_OK ? uninstallError : rxError;
  return errorCode == ESP_OK;
#else
  active = false;
  simulatedCount = 0;
  return true;
#endif
}

int lastError() { return errorCode; }

bool save(unsigned slot, const Recording& recording, char* out, size_t capacity) {
  if (slot >= SLOT_COUNT || !valid(recording)) {
    message(out, capacity, "Captura invalida; nao guardada.");
    return false;
  }
  if (!mountCard(out, capacity)) return false;
  if (!SD.exists(DIRECTORY) && !SD.mkdir(DIRECTORY)) {
    message(out, capacity, "Erro ao criar /radio.");
    return false;
  }
  char filename[24];
  path(slot, filename, sizeof(filename));
  if (SD.exists(filename)) {
    message(out, capacity, "Posicao ocupada; escolha outra.");
    return false;
  }
  uint8_t bytes[MAX_FILE_SIZE];
  std::memcpy(bytes, MAGIC, sizeof(MAGIC));
  write32(bytes + 6, recording.frequencyHz);
  bytes[10] = static_cast<uint8_t>(recording.count & 0xff);
  bytes[11] = static_cast<uint8_t>(recording.count >> 8);
  const size_t pulseOffset = 12;
  for (size_t i = 0; i < recording.count; ++i) {
    bytes[pulseOffset + 2 * i] = static_cast<uint8_t>(recording.pulses[i]);
    bytes[pulseOffset + 2 * i + 1] = static_cast<uint8_t>(recording.pulses[i] >> 8);
  }
  const size_t dataLength = pulseOffset + recording.count * 2;
  write32(bytes + dataLength, checksum(bytes, dataLength));
  const size_t length = dataLength + CHECKSUM_SIZE;
  File file = SD.open(filename, FILE_WRITE);
  if (!file) {
    message(out, capacity, "Erro ao abrir ficheiro.");
    return false;
  }
  const size_t written = file.write(bytes, length);
  file.flush();
  const bool writeError = file.getWriteError() != 0;
  file.close();
  if (written != length || writeError) {
    message(out, capacity, SD.remove(filename) ? "Erro de escrita; incompleto apagado."
                                               : "Erro de escrita; ficheiro incompleto.");
    return false;
  }
  Recording verified{};
  if (!load(slot, verified, out, capacity) ||
      verified.frequencyHz != recording.frequencyHz || verified.count != recording.count ||
      std::memcmp(verified.pulses, recording.pulses, recording.count * sizeof(uint16_t)) != 0) {
    message(out, capacity, "Erro ao verificar ficheiro.");
    return false;
  }
  std::snprintf(out, capacity, "Guardado: ook%u.bin", slot);
  return true;
}

bool load(unsigned slot, Recording& recording, char* out, size_t capacity) {
  if (slot >= SLOT_COUNT) { message(out, capacity, "Posicao invalida."); return false; }
  if (!mountCard(out, capacity)) return false;
  char filename[24];
  path(slot, filename, sizeof(filename));
  File file = SD.open(filename, FILE_READ);
  if (!file) { message(out, capacity, "Posicao vazia ou erro de leitura."); return false; }
  uint8_t bytes[MAX_FILE_SIZE];
  const size_t length = file.size();
  if (length < 12 + MIN_PULSES * 2 + CHECKSUM_SIZE || length > sizeof(bytes) ||
      file.read(bytes, length) != length) {
    file.close();
    message(out, capacity, "Ficheiro invalido ou incompleto.");
    return false;
  }
  file.close();
  const size_t count = bytes[10] | static_cast<size_t>(bytes[11]) << 8;
  if (std::memcmp(bytes, MAGIC, sizeof(MAGIC)) != 0 || count > MAX_PULSES ||
      length != 12 + count * 2 + CHECKSUM_SIZE ||
      checksum(bytes, length - CHECKSUM_SIZE) != read32(bytes + length - CHECKSUM_SIZE)) {
    message(out, capacity, "Ficheiro invalido ou corrompido.");
    return false;
  }
  Recording parsed{};
  parsed.frequencyHz = read32(bytes + 6);
  parsed.count = static_cast<uint16_t>(count);
  for (size_t i = 0; i < count; ++i)
    parsed.pulses[i] = bytes[12 + 2 * i] | static_cast<uint16_t>(bytes[13 + 2 * i]) << 8;
  if (!valid(parsed)) { message(out, capacity, "Pulsos ou frequencia invalidos."); return false; }
  recording = parsed;
  std::snprintf(out, capacity, "Lido: ook%u.bin", slot);
  return true;
}

#ifndef CPOS_CC1101_HARDWARE
void simulate(const uint16_t* pulses, size_t count) {
  if (!active || !pulses || count > MAX_PULSES) return;
  std::memcpy(simulated, pulses, count * sizeof(uint16_t));
  simulatedCount = count;
}
#endif

}  // namespace OokCapture
}  // namespace CardputerOS
