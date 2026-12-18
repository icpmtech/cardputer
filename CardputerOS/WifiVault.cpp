#include "WifiVault.h"
#include "SdBus.h"
#include "DebugLog.h"
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <mbedtls/gcm.h>
#ifdef ESP_PLATFORM
#include <esp_random.h>
#else
#include <random>
#endif

namespace CardputerOS {
namespace WifiVault {
namespace {
constexpr uint8_t MAGIC[4] = {'C', 'P', 'W', 'V'};
constexpr uint8_t VERSION = 1;
constexpr size_t IV_SIZE = 12;
constexpr size_t TAG_SIZE = 16;
constexpr size_t HEADER_SIZE = sizeof(MAGIC) + 1 + IV_SIZE + TAG_SIZE + 2;
constexpr size_t PLAIN_CAPACITY = 1 + MAX_NETWORKS * (2 + SSID_CAPACITY + PASSWORD_CAPACITY);
constexpr size_t FILE_CAPACITY = HEADER_SIZE + PLAIN_CAPACITY;
constexpr const char* KEY_PATH = "/wifi-chave.bin";

void fillRandom(uint8_t* out, size_t length) {
#ifdef ESP_PLATFORM
  esp_fill_random(out, length);
#else
  static std::mt19937 generator(12345);
  for (size_t i = 0; i < length; ++i) out[i] = static_cast<uint8_t>(generator());
#endif
}

void wipe(void* data, size_t length) {
  volatile uint8_t* bytes = static_cast<volatile uint8_t*>(data);
  while (length--) *bytes++ = 0;
}

#ifndef ARDUINO
uint8_t hostKey[32] = {};
bool hostKeyPresent = false;
#endif

// Le a chave da NVS; se create, gera uma nova quando nao existe.
// A chave e guardada como texto hexadecimal (64 caracteres), e nao como blob:
// os blobs de 32 bytes repartidos entre paginas do NVS deixavam de ser lidos
// depois de um reinicio (BLOB_INDEX sem o BLOB_DATA), e a chave era recriada.
bool deviceKey(uint8_t key[32], bool create) {
#ifdef ARDUINO
  // A chave fica no cartao (/wifi-chave.bin, 32 bytes binarios), e nao na NVS:
  // a NVS deste firmware nao devolvia a chave gravada (ver docs/microkernel).
  if (!SdBus::mount()) return false;
  bool ok = false;
  if (SD.exists(KEY_PATH)) {
    File file = SD.open(KEY_PATH, FILE_READ);
    if (file && file.size() == 32 && file.read(key, 32) == 32) ok = true;
    file.close();
  }
  if (!ok && create) {
    fillRandom(key, 32);
    if (SD.exists(KEY_PATH)) SD.remove(KEY_PATH);
    File file = SD.open(KEY_PATH, FILE_WRITE);
    if (file) {
      ok = file.write(key, 32) == 32;
      file.close();
    }
    if (ok) CPOS_LOGI("wifi", "nova chave do cofre criada no cartao");
  }
  CPOS_LOGI("wifi", "cofre: chave no cartao presente=%d ok=%d", SD.exists(KEY_PATH) ? 1 : 0, ok ? 1 : 0);
  return ok;
#else
  if (!hostKeyPresent && create) {
    fillRandom(hostKey, 32);
    hostKeyPresent = true;
  }
  if (!hostKeyPresent) return false;
  std::memcpy(key, hostKey, 32);
  return true;
#endif
}

void eraseDeviceKey() {
#ifdef ARDUINO
  if (SdBus::mount() && SD.exists(KEY_PATH)) SD.remove(KEY_PATH);
#else
  wipe(hostKey, sizeof(hostKey));
  hostKeyPresent = false;
#endif
}

Result readFile(uint8_t* buffer, size_t capacity, size_t& length) {
  length = 0;
  if (!SdBus::mount()) return Result::NoCard;
  if (!SD.exists(VAULT_PATH)) return Result::NoFile;
  File file = SD.open(VAULT_PATH, FILE_READ);
  if (!file || file.isDirectory()) return Result::NoFile;
  while (length < capacity && file.available()) {
    const int value = file.read();
    if (value < 0) break;
    buffer[length++] = static_cast<uint8_t>(value);
  }
  file.close();
  return Result::Ok;
}

Result writeNetworks(const Network* networks, size_t count) {
  uint8_t key[32];
  if (!deviceKey(key, true)) return Result::NoKey;
  if (!SdBus::mount()) {
    wipe(key, sizeof(key));
    return Result::NoCard;
  }
  static uint8_t plain[PLAIN_CAPACITY];
  static uint8_t file[FILE_CAPACITY];
  const size_t plainLength = pack(networks, count, plain, sizeof(plain));
  uint8_t iv[IV_SIZE];
  fillRandom(iv, sizeof(iv));
  const size_t fileLength = seal(key, iv, plain, plainLength, file, sizeof(file));
  wipe(key, sizeof(key));
  wipe(plain, sizeof(plain));
  if (!fileLength) return Result::WriteFailed;
  File out = SD.open(VAULT_PATH, FILE_WRITE);
  if (!out || out.isDirectory()) return Result::WriteFailed;
  const size_t written = out.write(file, fileLength);
  out.flush();
  const bool error = out.getWriteError() != 0;
  out.close();
  return written == fileLength && !error ? Result::Ok : Result::WriteFailed;
}
}

const char* describe(Result result) {
  switch (result) {
    case Result::Ok: return "ok";
    case Result::NoCard: return "microSD indisponivel";
    case Result::NoFile: return "sem redes guardadas";
    case Result::NoKey: return "chave do cofre indisponivel";
    case Result::Corrupt: return "ficheiro invalido ou de outro aparelho";
    case Result::WriteFailed: return "falha ao gravar no microSD";
  }
  return "?";
}

size_t pack(const Network* networks, size_t count, uint8_t* out, size_t capacity) {
  if (!out || capacity < 1) return 0;
  size_t used = 1;
  uint8_t stored = 0;
  for (size_t i = 0; i < count && stored < MAX_NETWORKS; ++i) {
    const size_t ssidLength = std::strlen(networks[i].ssid);
    const size_t passwordLength = std::strlen(networks[i].password);
    if (!ssidLength || ssidLength > SSID_CAPACITY || passwordLength > PASSWORD_CAPACITY) continue;
    if (used + 2 + ssidLength + passwordLength > capacity) break;
    out[used++] = static_cast<uint8_t>(ssidLength);
    std::memcpy(out + used, networks[i].ssid, ssidLength);
    used += ssidLength;
    out[used++] = static_cast<uint8_t>(passwordLength);
    std::memcpy(out + used, networks[i].password, passwordLength);
    used += passwordLength;
    ++stored;
  }
  out[0] = stored;
  return used;
}

size_t unpack(const uint8_t* data, size_t length, Network* out, size_t capacity) {
  if (!data || !length || !out) return 0;
  const size_t declared = data[0];
  size_t position = 1;
  size_t count = 0;
  for (size_t i = 0; i < declared && count < capacity; ++i) {
    if (position >= length) return 0;
    const size_t ssidLength = data[position++];
    if (!ssidLength || ssidLength > SSID_CAPACITY || position + ssidLength >= length) return 0;
    Network network;
    std::memcpy(network.ssid, data + position, ssidLength);
    position += ssidLength;
    const size_t passwordLength = data[position++];
    if (passwordLength > PASSWORD_CAPACITY || position + passwordLength > length) return 0;
    std::memcpy(network.password, data + position, passwordLength);
    position += passwordLength;
    out[count++] = network;
  }
  return count;
}

size_t seal(const uint8_t key[32], const uint8_t iv[12], const uint8_t* plain, size_t length,
            uint8_t* out, size_t capacity) {
  if (!key || !iv || !out || length > 0xFFFF || HEADER_SIZE + length > capacity) return 0;
  std::memcpy(out, MAGIC, sizeof(MAGIC));
  out[4] = VERSION;
  std::memcpy(out + 5, iv, IV_SIZE);
  uint8_t* tag = out + 5 + IV_SIZE;
  out[5 + IV_SIZE + TAG_SIZE] = static_cast<uint8_t>(length & 0xFF);
  out[5 + IV_SIZE + TAG_SIZE + 1] = static_cast<uint8_t>(length >> 8);
  mbedtls_gcm_context gcm;
  mbedtls_gcm_init(&gcm);
  // Os 5 primeiros bytes (magia + versao) entram como dados autenticados.
  int status = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256);
  if (status == 0) {
    status = mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, length, iv, IV_SIZE, out, 5,
                                       plain, out + HEADER_SIZE, TAG_SIZE, tag);
  }
  mbedtls_gcm_free(&gcm);
  return status == 0 ? HEADER_SIZE + length : 0;
}

size_t open(const uint8_t key[32], const uint8_t* file, size_t length, uint8_t* plain,
            size_t capacity, bool& authentic) {
  authentic = false;
  if (!key || !file || length < HEADER_SIZE || std::memcmp(file, MAGIC, sizeof(MAGIC)) != 0 ||
      file[4] != VERSION) {
    return 0;
  }
  const size_t declared = static_cast<size_t>(file[5 + IV_SIZE + TAG_SIZE]) |
                          (static_cast<size_t>(file[5 + IV_SIZE + TAG_SIZE + 1]) << 8);
  if (HEADER_SIZE + declared != length || declared > capacity) return 0;
  mbedtls_gcm_context gcm;
  mbedtls_gcm_init(&gcm);
  int status = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256);
  if (status == 0) {
    status = mbedtls_gcm_auth_decrypt(&gcm, declared, file + 5, IV_SIZE, file, 5,
                                      file + 5 + IV_SIZE, TAG_SIZE, file + HEADER_SIZE, plain);
  }
  mbedtls_gcm_free(&gcm);
  if (status != 0) {
    wipe(plain, declared);
    return 0;
  }
  authentic = true;
  return declared;
}

Result load(Network* out, size_t capacity, size_t& count) {
  count = 0;
  static uint8_t file[FILE_CAPACITY];
  size_t length = 0;
  const Result read = readFile(file, sizeof(file), length);
  if (read != Result::Ok) return read;
  uint8_t key[32];
  if (!deviceKey(key, false)) return Result::NoKey;
  static uint8_t plain[PLAIN_CAPACITY];
  bool authentic = false;
  const size_t plainLength = open(key, file, length, plain, sizeof(plain), authentic);
  wipe(key, sizeof(key));
  if (!authentic) return Result::Corrupt;
  count = unpack(plain, plainLength, out, capacity);
  wipe(plain, sizeof(plain));
  return Result::Ok;
}

bool find(const char* ssid, Network& out) {
  if (!ssid || !ssid[0]) return false;
  Network networks[MAX_NETWORKS];
  size_t count = 0;
  bool found = false;
  if (load(networks, MAX_NETWORKS, count) == Result::Ok) {
    for (size_t i = 0; i < count; ++i) {
      if (std::strcmp(networks[i].ssid, ssid) == 0) {
        out = networks[i];
        found = true;
        break;
      }
    }
  }
  wipe(networks, sizeof(networks));
  return found;
}

Result remember(const char* ssid, const char* password) {
  if (!ssid || !ssid[0] || std::strlen(ssid) > SSID_CAPACITY || !password ||
      std::strlen(password) > PASSWORD_CAPACITY) {
    return Result::WriteFailed;
  }
  Network networks[MAX_NETWORKS + 1];
  size_t count = 0;
  const Result loaded = load(networks + 1, MAX_NETWORKS, count);
  // Ficheiro invalido (por exemplo, chave apagada): recomeca do zero.
  if (loaded != Result::Ok) count = 0;
  std::strncpy(networks[0].ssid, ssid, SSID_CAPACITY);
  std::strncpy(networks[0].password, password, PASSWORD_CAPACITY);
  size_t total = 1;
  for (size_t i = 1; i <= count && total < MAX_NETWORKS; ++i) {
    if (std::strcmp(networks[i].ssid, ssid) == 0) continue;
    networks[total++] = networks[i];
  }
  const Result result = writeNetworks(networks, total);
  wipe(networks, sizeof(networks));
  return result;
}

Result forgetAll() {
  eraseDeviceKey();
  if (!SdBus::mount()) return Result::NoCard;
  if (SD.exists(VAULT_PATH) && !SD.remove(VAULT_PATH)) return Result::WriteFailed;
  return Result::Ok;
}

}
}
