#pragma once

// Subconjunto minimo da API esp_wifi usada por Sabemos.cpp (reservar a
// memoria do Wi-Fi em RAM, nao em flash). Sem CSI nem scan: esses recursos
// pertencem a outras apps experimentais, fora do ambito deste emulador.
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
enum wifi_storage_t { WIFI_STORAGE_FLASH = 0, WIFI_STORAGE_RAM = 1 };
inline esp_err_t esp_wifi_set_storage(wifi_storage_t) { return ESP_OK; }
inline const char* esp_err_to_name(esp_err_t) { return "ESP_OK"; }
