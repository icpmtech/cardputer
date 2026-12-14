#include "FirmwareInstall.h"
#include "AppStore.h"
#include "FirmwareImage.h"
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
#include <cstdlib>

// Instala uma app externa (Bruce, User Demo, UIFlow...) na particao ota_1.
// O CardputerOS fica sempre em ota_0: o bootloader de recuperacao
// (bootloader/) arranca a app escolhida so depois de um reinicio por
// software; ligar o aparelho ou carregar em RST volta ao CardputerOS.
namespace CardputerOS {
namespace FirmwareInstall {
namespace {
enum class Phase { Confirm, Writing, Ready, Error };
Phase phase = Phase::Error;
Screen origin = Screen::Explorer;
File image;
const esp_partition_t* target = nullptr;
esp_ota_handle_t handle = 0;
bool handleOpen = false;
FirmwareImage::Info info;
size_t written = 0;
String imagePath;
char errorText[80] = {};
// Bloco de leitura/gravacao: so existe durante a verificacao do bootloader
// e a gravacao (4 KB de RAM livres no resto do tempo).
constexpr size_t CHUNK = 4096;
uint8_t* buffer = nullptr;

bool takeBuffer() {
  if (!buffer) buffer = static_cast<uint8_t*>(std::malloc(CHUNK));
  return buffer != nullptr;
}

void releaseBuffer() {
  std::free(buffer);
  buffer = nullptr;
}

unsigned kb(size_t bytes) { return static_cast<unsigned>((bytes + 1023) / 1024); }

void drawBar(int y) {
  auto& display = M5Cardputer.Display;
  const int width = 234;
  const int filled = info.appLength ? static_cast<int>(static_cast<uint64_t>(written) * width /
                                                       info.appLength)
                                    : 0;
  display.drawRect(3, y, width, 8, Ui::UI_SUBTEXT);
  display.fillRect(3, y, filled, 8, Ui::UI_ACCENT);
}

void draw() {
  auto& display = M5Cardputer.Display;
  Ui::frame("INSTALAR APP", phase == Phase::Writing ? "a gravar..." : "BACKSPACE: voltar");
  display.setCursor(3, 25);
  display.print(Ui::displayName(imagePath, 38));
  display.setCursor(3, 40);
  if (phase == Phase::Confirm) {
    display.printf("%s %s", info.project, info.version);
    display.setCursor(3, 55);
    // Max. 38 colunas: "Imagem completa: app 4394 de 3264 KB".
    display.printf(info.merged ? "Imagem completa: app %u de %u KB" : "App %u KB (cabem %u KB)",
                   kb(info.appLength), kb(target->size));
    display.setCursor(3, 70);
    display.print("Substitui a app externa anterior.");
    display.setCursor(3, 85);
    display.print("RST ou desligar volta ao CardputerOS.");
    display.setCursor(3, 102);
    display.print("Y: instalar   N: cancelar");
  } else if (phase == Phase::Writing) {
    display.print("A instalar. Nao desligue!");
    display.setCursor(3, 60);
    display.printf("%u / %u KB", kb(written), kb(info.appLength));
    drawBar(76);
  } else if (phase == Phase::Ready) {
    display.printf("%s %s", info.project, info.version);
    display.setCursor(3, 57);
    display.print("Instalada e validada.");
    display.setCursor(3, 75);
    display.print("ENTER: arrancar a app.");
    display.setCursor(3, 90);
    display.print("Voltar: RST ou desligar e ligar.");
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
      CPOS_LOGW("instalador", "falha ao cancelar gravacao: %s", esp_err_to_name(abortResult));
    }
    handleOpen = false;
  }
  image.close();
  releaseBuffer();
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
  bool ok = takeBuffer();
  for (size_t offset = 0; offset < RECOVERY_IMAGE_SIZE && ok; offset += CHUNK) {
    const size_t count = std::min(CHUNK, RECOVERY_IMAGE_SIZE - offset);
    ok = esp_flash_read(nullptr, buffer, offset, count) == ESP_OK &&
         mbedtls_sha256_update_ret(&context, buffer, count) == 0;
  }
  unsigned char digest[32];
  if (ok) ok = mbedtls_sha256_finish_ret(&context, digest) == 0 &&
               memcmp(digest, RECOVERY_IMAGE_SHA256, sizeof(digest)) == 0;
  mbedtls_sha256_free(&context);
  releaseBuffer();
  return ok;
}

bool checkEnvironment() {
  // Sem o bootloader de recuperacao, uma app externa ficava a arrancar
  // sempre e so se voltava ao CardputerOS gravando por USB.
  if (!hasRecoveryBootloader()) {
    fail("Falta o bootloader de recuperacao.");
    return false;
  }
  const esp_partition_t* running = esp_ota_get_running_partition();
  target = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                     ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
  if (!running || !target || running->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_0 ||
      running->address != 0x10000) {
    fail("Particoes incompativeis.");
    return false;
  }
  return true;
}

bool readImage(void* context, uint32_t offset, uint8_t* out, size_t length) {
  File& file = *static_cast<File*>(context);
  return file.seek(offset) && file.read(out, length) == length;
}

void leave() {
  image.close();
  releaseBuffer();
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  if (origin == Screen::Apps) {
    AppStore::returnHere();
    return;
  }
#endif
  Storage::returnToExplorer();
}
}  // namespace

void open(const String& path) { open(path, Screen::Explorer); }

void open(const String& path, Screen from) {
  image.close();
  origin = from;
  imagePath = path;
  info = FirmwareImage::Info{};
  setScreen(Screen::FirmwareInstall);
  if (!checkEnvironment()) return;
  image = SD.open(path.c_str(), FILE_READ);
  if (!image || image.isDirectory()) {
    fail("Nao foi possivel abrir o BIN.");
    return;
  }
  const FirmwareImage::Error error =
      FirmwareImage::inspect(readImage, &image, static_cast<uint32_t>(image.size()), info);
  if (error != FirmwareImage::Error::None) {
    fail(FirmwareImage::describe(error));
    return;
  }
  if (info.appLength > target->size) {
    char text[80];
    snprintf(text, sizeof(text), "App de %u KB; cabem %u KB.", kb(info.appLength),
             kb(target->size));
    fail(text);
    return;
  }
  CPOS_LOGI("instalador", "%s: %s %s, app 0x%lx + %lu B%s", path.c_str(), info.project,
            info.version, static_cast<unsigned long>(info.appOffset),
            static_cast<unsigned long>(info.appLength), info.merged ? " (completa)" : "");
  phase = Phase::Confirm;
  draw();
}

void openInstalled() { openInstalled(Screen::Explorer); }

void openInstalled(Screen from) {
  image.close();
  origin = from;
  imagePath = "App externa instalada";
  info = FirmwareImage::Info{};
  setScreen(Screen::FirmwareInstall);
  if (!checkEnvironment()) return;
  esp_app_desc_t desc = {};
  esp_err_t result = esp_ota_get_partition_description(target, &desc);
  if (result != ESP_OK) {
    fail("Nao ha app instalada", result);
    return;
  }
  snprintf(info.project, sizeof(info.project), "%s", desc.project_name);
  snprintf(info.version, sizeof(info.version), "%s", desc.version);
  phase = Phase::Ready;
  draw();
}

bool installedName(char* out, size_t capacity) {
  const esp_partition_t* app = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                                        ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
  esp_app_desc_t desc = {};
  if (!app || esp_ota_get_partition_description(app, &desc) != ESP_OK) return false;
  snprintf(out, capacity, "%s %s", desc.project_name, desc.version);
  return true;
}

void handleKey(char key) {
  if (phase != Phase::Confirm) return;
  if (key == 'n') {
    leave();
  } else if (key == 'y') {
    if (!takeBuffer()) {
      fail("Sem memoria para instalar.");
      return;
    }
    if (!image.seek(info.appOffset)) {
      fail("Falha ao ler microSD.");
      return;
    }
    esp_err_t result = esp_ota_begin(target, info.appLength, &handle);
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
  CPOS_LOGI("instalador", "a arrancar %s %s", info.project, info.version);
  delay(100);
  ESP.restart();
}

bool handleBack() {
  if (phase == Phase::Writing) return true;
  leave();
  return true;
}

void update() {
  if (currentScreen() != Screen::FirmwareInstall || phase != Phase::Writing) return;
  // Varios blocos por volta do ciclo: ~25 ms de trabalho, o resto da
  // interface continua a responder.
  const uint32_t started = millis();
  while (written < info.appLength && static_cast<uint32_t>(millis() - started) < 25) {
    const size_t count = std::min(CHUNK, info.appLength - written);
    if (image.read(buffer, count) != count) {
      fail("Falha ao ler microSD.");
      return;
    }
    esp_err_t result = esp_ota_write(handle, buffer, count);
    if (result != ESP_OK) {
      fail("Falha ao gravar", result);
      return;
    }
    const size_t before = written;
    written += count;
    if (before / 65536 != written / 65536) draw();
  }
  if (written < info.appLength) return;
  image.close();
  releaseBuffer();
  esp_err_t result = esp_ota_end(handle);
  handleOpen = false;
  if (result != ESP_OK) {
    fail("Validacao falhou", result);
    return;
  }
  CPOS_LOGI("instalador", "instalada: %s %s (%u KB)", info.project, info.version,
            kb(info.appLength));
  phase = Phase::Ready;
  draw();
}
}
}
