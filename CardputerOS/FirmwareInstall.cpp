#include "FirmwareInstall.h"
#include "Navigation.h"
#include "Storage.h"
#include "Ui.h"
#include "DebugLog.h"
#include "RecoveryFingerprint.generated.h"
#include <M5Cardputer.h>
#include <SD.h>
#include <esp_app_format.h>
#include <esp_flash.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace CardputerOS {
namespace FirmwareInstall {
namespace {
enum class Phase { Confirm, Writing, Ready, Error };
Phase phase = Phase::Error;
File image;
const esp_partition_t* target = nullptr;
esp_ota_handle_t handle = 0;
bool handleOpen = false;
size_t imageSize = 0;
size_t written = 0;
String imagePath;
char errorText[80] = {};
uint8_t buffer[1024];

void draw() {
  auto& display = M5Cardputer.Display;
  Ui::frame("INSTALAR FIRMWARE", "BACKSPACE: voltar");
  display.setCursor(3, 25);
  display.print(Ui::displayName(imagePath, 38));
  display.setCursor(3, 42);
  if (phase == Phase::Confirm) {
    display.print("Substitui a app externa na flash.");
    display.setCursor(3, 57);
    display.print("Use apenas BIN para Cardputer ADV.");
    display.setCursor(3, 72);
    display.print("Apps externas podem alterar a flash.");
    display.setCursor(3, 91);
    display.print("Y: instalar   N: cancelar");
  } else if (phase == Phase::Writing) {
    display.print("A instalar. Nao desligue!");
    display.setCursor(3, 60);
    display.printf("%u / %u bytes", static_cast<unsigned>(written),
                   static_cast<unsigned>(imageSize));
  } else if (phase == Phase::Ready) {
    display.print("Instalada e validada.");
    display.setCursor(3, 60);
    display.print("ENTER: executar; RST volta ao Lite.");
  } else {
    display.print("Erro:");
    display.setCursor(3, 57);
    display.print(errorText);
  }
}

void fail(const char* message, esp_err_t error = ESP_OK) {
  if (handleOpen) {
    esp_err_t abortResult = esp_ota_abort(handle);
    if (abortResult != ESP_OK) {
      Serial.printf("Falha ao cancelar gravacao: %s\n", esp_err_to_name(abortResult));
    }
    handleOpen = false;
  }
  image.close();
  if (error == ESP_OK) snprintf(errorText, sizeof(errorText), "%s", message);
  else snprintf(errorText, sizeof(errorText), "%s: %s", message, esp_err_to_name(error));
  CPOS_LOGE("instalador", "%s", errorText);
  phase = Phase::Error;
  draw();
}

bool hasRecoveryBootloader() {
  mbedtls_sha256_context context;
  mbedtls_sha256_init(&context);
  if (mbedtls_sha256_starts_ret(&context, 0) != 0) {
    mbedtls_sha256_free(&context);
    return false;
  }
  bool ok = true;
  for (size_t offset = 0; offset < RECOVERY_IMAGE_SIZE && ok; offset += sizeof(buffer)) {
    const size_t count = std::min(sizeof(buffer), RECOVERY_IMAGE_SIZE - offset);
    ok = esp_flash_read(nullptr, buffer, offset, count) == ESP_OK &&
         mbedtls_sha256_update_ret(&context, buffer, count) == 0;
  }
  unsigned char digest[32];
  if (ok) ok = mbedtls_sha256_finish_ret(&context, digest) == 0 &&
               memcmp(digest, RECOVERY_IMAGE_SHA256, sizeof(digest)) == 0;
  mbedtls_sha256_free(&context);
  return ok;
}

bool checkEnvironment() {
  if (!hasRecoveryBootloader()) {
    fail("Bootloader de recuperacao ausente.");
    return false;
  }
  const esp_partition_t* running = esp_ota_get_running_partition();
  target = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                     ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
  if (!running || !target || running->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_0 ||
      running->address != 0x10000 || target->address != 0x340000 ||
      target->size != 0x330000) {
    fail("Particoes incompativeis.");
    return false;
  }
  return true;
}
}

void open(const String& path) {
  image.close();
  imagePath = path;
  setScreen(Screen::FirmwareInstall);
  if (!checkEnvironment()) return;
  image = SD.open(path.c_str(), FILE_READ);
  if (!image || image.isDirectory()) {
    fail("Nao foi possivel abrir o BIN.");
    return;
  }
  imageSize = image.size();
  esp_image_header_t header = {};
  esp_image_segment_header_t segment = {};
  esp_app_desc_t desc = {};
  if (imageSize > target->size ||
      image.read(reinterpret_cast<uint8_t*>(&header), sizeof(header)) != sizeof(header) ||
      image.read(reinterpret_cast<uint8_t*>(&segment), sizeof(segment)) != sizeof(segment) ||
      image.read(reinterpret_cast<uint8_t*>(&desc), sizeof(desc)) != sizeof(desc) ||
      header.magic != ESP_IMAGE_HEADER_MAGIC || header.segment_count == 0 ||
      header.segment_count > 16 || header.chip_id != ESP_CHIP_ID_ESP32S3 ||
      segment.data_len < sizeof(desc) ||
      desc.magic_word != ESP_APP_DESC_MAGIC_WORD || !image.seek(0)) {
    fail("BIN de app ESP32-S3 invalido.");
    return;
  }
  phase = Phase::Confirm;
  draw();
}

void openInstalled() {
  image.close();
  imagePath = "App externa instalada";
  setScreen(Screen::FirmwareInstall);
  if (!checkEnvironment()) return;
  esp_app_desc_t desc = {};
  esp_err_t result = esp_ota_get_partition_description(target, &desc);
  if (result != ESP_OK) {
    fail("Nao existe app instalada", result);
    return;
  }
  phase = Phase::Ready;
  draw();
}

void handleKey(char key) {
  if (phase != Phase::Confirm) return;
  if (key == 'n') {
    image.close();
    Storage::returnToExplorer();
  } else if (key == 'y') {
    esp_err_t result = esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &handle);
    if (result != ESP_OK) {
      fail("Falha ao iniciar gravacao", result);
      return;
    }
    handleOpen = true;
    written = 0;
    phase = Phase::Writing;
    draw();
  }
}

void handleEnter() {
  if (phase != Phase::Ready) return;
  esp_err_t result = esp_ota_set_boot_partition(target);
  if (result != ESP_OK) {
    fail("Falha ao selecionar app", result);
    return;
  }
  ESP.restart();
}

bool handleBack() {
  if (phase == Phase::Writing) return true;
  image.close();
  Storage::returnToExplorer();
  return true;
}

void update() {
  if (currentScreen() != Screen::FirmwareInstall || phase != Phase::Writing) return;
  const size_t count = std::min(sizeof(buffer), imageSize - written);
  if (count && image.read(buffer, count) != count) {
    fail("Falha ao ler microSD.");
    return;
  }
  if (count) {
    esp_err_t result = esp_ota_write(handle, buffer, count);
    if (result != ESP_OK) {
      fail("Falha ao gravar", result);
      return;
    }
    written += count;
    if (written % 32768 == 0) draw();
    return;
  }
  image.close();
  esp_err_t result = esp_ota_end(handle);
  handleOpen = false;
  if (result != ESP_OK) {
    fail("Validacao falhou", result);
    return;
  }
  phase = Phase::Ready;
  draw();
}
}
}
