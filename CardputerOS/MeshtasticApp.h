#pragma once

#include <cstddef>
#include <cstdint>

namespace MeshtasticApp {

struct Status {
  bool initialized;
  bool regionSet;
  bool radioReady;
  bool txEnabled;
  bool bluetoothEnabled;
  bool bluetoothRestartRequired;
  bool messagesAvailable;
  size_t nodeCount;
  char region[24];
};

struct Node {
  uint32_t number;
  float snr;
  uint32_t lastHeard;
  char shortName[6];
};

struct Message {
  bool available;
  uint32_t sender;
  uint8_t channel;
  char text[81];
  char senderName[6];
};

#ifdef MESHTASTIC_OS_INTEGRATION
void begin();
void update();
bool getStatus(Status& status);
bool getNode(size_t index, Node& node);
bool getLatestMessage(Message& message);
bool sendBroadcast(const char* text, char* error, size_t errorCapacity);
bool prepareForWifi(char* error, size_t errorCapacity);
#else
inline void begin() {}
inline void update() {}
inline bool getStatus(Status& status) {
  status = {};
  return false;
}
inline bool getNode(size_t, Node&) { return false; }
inline bool getLatestMessage(Message& message) {
  message = {};
  return false;
}
inline bool sendBroadcast(const char*, char*, size_t) { return false; }
inline bool prepareForWifi(char*, size_t) { return true; }
#endif

}  // namespace MeshtasticApp
