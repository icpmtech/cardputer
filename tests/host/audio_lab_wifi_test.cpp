#include <winsock2.h>

#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#include <Arduino.h>
#include <SD.h>

#include "../../CardputerOS/AudioLabWifi.h"

static void put16(std::string& data, size_t offset, unsigned value) {
  data[offset] = static_cast<char>(value);
  data[offset + 1] = static_cast<char>(value >> 8);
}
static void put32(std::string& data, size_t offset, unsigned value) {
  put16(data, offset, value);
  put16(data, offset + 2, value >> 16);
}

int main(int argc, char** argv) {
  assert(argc == 3);
  WSADATA winsock;
  assert(WSAStartup(MAKEWORD(2, 2), &winsock) == 0);
  using namespace CardputerOS::AudioLabWifi;
  const auto port = static_cast<uint16_t>(std::strtoul(argv[1], nullptr, 10));
  SD.present = true;
  SD.add("/", true);
  SD.add("/audio-lab", true);
  std::string wav(80044, '\0');
  wav.replace(0, 4, "RIFF");
  put32(wav, 4, 80036);
  wav.replace(8, 8, "WAVEfmt ");
  put32(wav, 16, 16);
  put16(wav, 20, 1);
  put16(wav, 22, 1);
  put32(wav, 24, 8000);
  put32(wav, 28, 16000);
  put16(wav, 32, 2);
  put16(wav, 34, 16);
  wav.replace(36, 4, "data");
  put32(wav, 40, 80000);
  SD.add("/audio-lab/000.wav", false, wav);

  assert(!start("/audio-lab/000.wav", "bad", argv[2], port));
  assert(!start("/audio-lab/000.wav", "127.0.0.1", "bad", port));
  assert(!start("/missing.wav", "127.0.0.1", argv[2], port));
  assert(start("/audio-lab/000.wav", "127.0.0.1", argv[2], port));
  for (int i = 0; i < 5000 && state() == State::Sending; ++i) {
    update();
    testMillis += 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  assert(state() == State::Success);
  assert(progress() == 100);
  assert(start("/audio-lab/000.wav", "127.0.0.1",
               "ffffffffffffffffffffffffffffffff", port));
  for (int i = 0; i < 5000 && state() == State::Sending; ++i) {
    update();
    testMillis += 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  assert(state() == State::Error);
  assert(message()[0]);
  assert(start("/audio-lab/000.wav", "127.0.0.1", argv[2], port));
  stop();
  assert(state() == State::Idle);
  assert(SD.exists("/audio-lab/000.wav"));
  WSACleanup();
}
