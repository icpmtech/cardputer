#include <cassert>
#include <cstring>

#include <Arduino.h>
#include <M5Cardputer.h>
#include <SD.h>

#include "../../CardputerOS/AudioLab.h"
#include "../../CardputerOS/Sound.h"

int main() {
  using namespace CardputerOS::AudioLab;
  assert(!record());
  assert(state() == State::Error);
  assert(std::strstr(message(), "microSD"));

  SD.present = true;
  SD.add("/", true);
  SD.add("/audio-lab", true);
  SD.add("/audio-lab/000.wav", false, "ficheiro anterior");
  assert(record());
  assert(std::strcmp(filename(), "/audio-lab/001.wav") == 0);
  for (int i = 0; i < 200 && state() == State::Recording; ++i) {
    testMillis += 32;
    M5Cardputer.Mic.testComplete();
    update();
  }
  assert(state() == State::Ready);
  const auto saved = SD.files.at("/audio-lab/001.wav");
  assert(saved->content.size() == 80044);
  assert(saved->content.substr(0, 4) == "RIFF");
  assert(saved->content.substr(8, 8) == "WAVEfmt ");
  assert(SD.files.at("/audio-lab/000.wav")->content == "ficheiro anterior");

  assert(play());
  for (int i = 0; i < 200 && state() == State::Playing; ++i) {
    update();
    M5Cardputer.Speaker.testComplete();
  }
  update();
  assert(state() == State::Ready);

  assert(record());
  assert(std::strcmp(filename(), "/audio-lab/002.wav") == 0);
  stop();
  assert(state() == State::Error);
  assert(!SD.exists("/audio-lab/002.wav"));

  assert(record());
  M5Cardputer.Mic.testComplete();
  M5Cardputer.Mic.testComplete();
  update();
  assert(state() == State::Error);
  assert(std::strstr(message(), "interrompida"));
  assert(!SD.exists("/audio-lab/002.wav"));

  SD.writeLimit = 8;
  assert(!record());
  assert(state() == State::Error);
  assert(!SD.exists("/audio-lab/002.wav"));
  SD.writeLimit = static_cast<size_t>(-1);

  M5Cardputer.Mic.beginResult = false;
  assert(!record());
  assert(std::strstr(message(), "Microfone"));
  assert(!SD.exists("/audio-lab/002.wav"));
  size_t toneCount = 0;
  CardputerOS::Sound::clearTestTones();
  CardputerOS::Sound::navigate();
  CardputerOS::Sound::testTones(toneCount);
  assert(toneCount == 1);
}
