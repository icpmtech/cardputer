#pragma once
// Emulador: o registo do ESP-IDF nao existe no PC; os niveis ficam sem efeito.
enum esp_log_level_t { ESP_LOG_NONE, ESP_LOG_ERROR, ESP_LOG_WARN, ESP_LOG_INFO, ESP_LOG_DEBUG, ESP_LOG_VERBOSE };
inline void esp_log_level_set(const char*, esp_log_level_t) {}
