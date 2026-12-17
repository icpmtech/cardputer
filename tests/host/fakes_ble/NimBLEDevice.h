#pragma once
#include <cstdint>
#include <string>

using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock) (void)(lock)
#define portEXIT_CRITICAL(lock) (void)(lock)
constexpr int pdPASS = 1;
inline void (*testInitTask)(void*) = nullptr;
inline int xTaskCreate(void (*task)(void*), const char*, int, void*, int, void*) {
  testInitTask = task;
  return pdPASS;
}
inline void vTaskDelete(void*) {}
struct TestEsp {
  int restarts = 0;
  void restart() { ++restarts; }
};
inline TestEsp ESP;

class NimBLEAddress {
 public:
  const uint8_t* getNative() const { return bytes; }
  uint8_t getType() const { return 0; }
  uint8_t bytes[6] = {};
};
class NimBLEAdvertisedDevice {
 public:
  NimBLEAddress getAddress() { return address; }
  bool haveName() { return !name.empty(); }
  std::string getName() { return name; }
  int getRSSI() { return rssi; }
  NimBLEAddress address;
  std::string name;
  int rssi = -59;
};
class NimBLEAdvertisedDeviceCallbacks {
 public:
  virtual ~NimBLEAdvertisedDeviceCallbacks() = default;
  virtual void onResult(NimBLEAdvertisedDevice*) = 0;
};
class NimBLEScan {
 public:
  void setActiveScan(bool value) { active = value; }
  void setAdvertisedDeviceCallbacks(NimBLEAdvertisedDeviceCallbacks* value, bool) { callback = value; }
  void setMaxResults(uint8_t value) { maxResults = value; }
  void setInterval(uint16_t) {}
  void setWindow(uint16_t) {}
  bool start(uint32_t, void*) { scanning = startOk; return startOk; }
  bool isScanning() { return scanning; }
  bool stop() { if (stopOk) scanning = false; return stopOk; }
  bool active = true;
  bool startOk = true;
  bool stopOk = true;
  bool scanning = false;
  uint8_t maxResults = 255;
  NimBLEAdvertisedDeviceCallbacks* callback = nullptr;
};
class NimBLEDevice {
 public:
  static void init(const std::string&) { initialized = true; }
  static bool getInitialized() { return initialized; }
  static NimBLEScan* getScan() { return &scan; }
  static void deinit(bool) { initialized = false; }
  inline static bool initialized = false;
  inline static NimBLEScan scan;
};
