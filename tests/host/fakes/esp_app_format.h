#pragma once
#include <cstdint>

constexpr uint8_t ESP_IMAGE_HEADER_MAGIC = 0xe9;
constexpr uint16_t ESP_CHIP_ID_ESP32S3 = 9;
constexpr uint32_t ESP_APP_DESC_MAGIC_WORD = 0xabcd5432;
struct esp_image_header_t {
  uint8_t magic;
  uint8_t segment_count;
  uint16_t chip_id;
};
struct esp_image_segment_header_t { uint32_t data_len; };
struct esp_app_desc_t {
  uint32_t magic_word;
  uint32_t secure_version;
  uint32_t reserv1[2];
  char version[32];
  char project_name[32];
};
