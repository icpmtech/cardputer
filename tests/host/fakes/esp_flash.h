#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
constexpr esp_err_t ESP_FAIL = -1;
inline bool testFlashReadFails = false;
inline esp_err_t esp_flash_read(void*, void* data, size_t, size_t count) {
  if (testFlashReadFails) return ESP_FAIL;
  std::memset(data, 0, count);
  return ESP_OK;
}
inline const char* esp_err_to_name(esp_err_t error) {
  return error == ESP_OK ? "ESP_OK" : "ESP_FAIL";
}
