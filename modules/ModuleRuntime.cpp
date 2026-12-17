#include "ModuleRuntime.h"
#include "Ui.h"
#include <M5Cardputer.h>
#include <esp_ota_ops.h>

extern "C" bool verifyRollbackLater() { return true; }

namespace CardputerOS {
namespace ModuleRuntime {
namespace {
bool active = false;

void error(const char* message) {
  active = false;
  Ui::frame("MODULO", "Reinicie o dispositivo");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 32);
  display.print(message);
  display.setCursor(3, 48);
  display.print("Retorno ao OS nao confirmado.");
}
}

bool begin(bool useImu) {
  active = false;
  auto config = M5.config();
  config.internal_imu = useImu;
  config.external_imu = false;
  M5Cardputer.begin(config, true);
  M5Cardputer.Display.setRotation(0);
  M5Cardputer.Display.setBrightness(255);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setTextFont(1);

  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (!running || running->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_1 ||
      esp_ota_get_state_partition(running, &state) != ESP_OK ||
      state != ESP_OTA_IMG_PENDING_VERIFY || !esp_ota_check_rollback_is_possible()) {
    error("Arranque seguro indisponivel.");
    return false;
  }
  active = true;
  return true;
}

bool ready() { return active; }

void returnToOs() {
  active = false;
  esp_ota_mark_app_invalid_rollback_and_reboot();
  error("Falha ao voltar ao OS.");
}
}
}
