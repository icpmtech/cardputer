#pragma once

// API esp_wifi do emulador: CSI, power save e AP (do fake de teste) mais o
// armazenamento em RAM usado pelo Sabemos. Os pacotes CSI nao sao simulados.
#include "../wifi_csi_fakes/esp_wifi.h"

enum wifi_storage_t { WIFI_STORAGE_FLASH = 0, WIFI_STORAGE_RAM = 1 };
inline esp_err_t esp_wifi_set_storage(wifi_storage_t) { return ESP_OK; }
