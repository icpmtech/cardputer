#pragma once
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
inline int testNvsResult = ESP_OK;
inline esp_err_t nvs_flash_init() { return testNvsResult; }
