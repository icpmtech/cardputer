#pragma once
#include "esp_app_format.h"
#include "esp_flash.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

using esp_ota_handle_t = int;
constexpr int ESP_PARTITION_TYPE_APP = 0;
constexpr int ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10;
constexpr int ESP_PARTITION_SUBTYPE_APP_OTA_1 = 0x11;
constexpr size_t OTA_WITH_SEQUENTIAL_WRITES = 0;
enum esp_ota_img_states_t { ESP_OTA_IMG_NEW, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID };
struct esp_partition_t {
  int subtype;
  size_t address;
  size_t size;
};
inline esp_partition_t testRunningPartition = {ESP_PARTITION_SUBTYPE_APP_OTA_0, 0x10000, 0x330000};
inline esp_partition_t testTargetPartition = {ESP_PARTITION_SUBTYPE_APP_OTA_1, 0x340000, 0x330000};
inline esp_err_t testBeginResult = ESP_OK;
inline esp_err_t testWriteResult = ESP_OK;
inline esp_err_t testEndResult = ESP_OK;
inline esp_err_t testBootResult = ESP_OK;
inline int testBeginCalls = 0;
inline int testAbortCalls = 0;
inline int testEndCalls = 0;
inline int testBootCalls = 0;
inline bool testRollbackPossible = true;
inline esp_ota_img_states_t testOtaState = ESP_OTA_IMG_PENDING_VERIFY;
inline esp_err_t testOtaStateResult = ESP_OK;
inline esp_err_t testRollbackResult = ESP_FAIL;
inline int testRollbackCalls = 0;
inline std::vector<uint8_t> testWritten;
inline const esp_partition_t* esp_ota_get_running_partition() { return &testRunningPartition; }
inline esp_err_t esp_ota_get_state_partition(const esp_partition_t*, esp_ota_img_states_t* state) {
  *state = testOtaState;
  return testOtaStateResult;
}
inline bool esp_ota_check_rollback_is_possible() { return testRollbackPossible; }
inline esp_err_t esp_ota_mark_app_invalid_rollback_and_reboot() {
  ++testRollbackCalls;
  return testRollbackResult;
}
inline const esp_partition_t* esp_partition_find_first(int, int, const char*) { return &testTargetPartition; }
inline esp_err_t esp_ota_begin(const esp_partition_t*, size_t, esp_ota_handle_t* handle) {
  ++testBeginCalls;
  *handle = 1;
  testWritten.clear();
  return testBeginResult;
}
inline esp_err_t esp_ota_write(esp_ota_handle_t, const void* data, size_t size) {
  if (testWriteResult != ESP_OK) return testWriteResult;
  const auto* bytes = static_cast<const uint8_t*>(data);
  testWritten.insert(testWritten.end(), bytes, bytes + size);
  return ESP_OK;
}
inline esp_err_t esp_ota_end(esp_ota_handle_t) { ++testEndCalls; return testEndResult; }
inline esp_err_t esp_ota_abort(esp_ota_handle_t) { ++testAbortCalls; return ESP_OK; }
inline esp_err_t esp_ota_set_boot_partition(const esp_partition_t*) { ++testBootCalls; return testBootResult; }
inline esp_err_t testDescriptionResult = ESP_OK;
inline esp_err_t esp_ota_get_partition_description(const esp_partition_t*, esp_app_desc_t* desc) {
  if (testDescriptionResult != ESP_OK) return testDescriptionResult;
  *desc = {};
  desc->magic_word = ESP_APP_DESC_MAGIC_WORD;
  std::snprintf(desc->project_name, sizeof(desc->project_name), "instalada");
  std::snprintf(desc->version, sizeof(desc->version), "9.9");
  return ESP_OK;
}
