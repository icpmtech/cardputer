#include "AudioLab.h"

#include "MeshtasticApp.h"
#include "SdBus.h"
#include "Sound.h"

#include <M5Cardputer.h>
#include <SD.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace CardputerOS {
namespace AudioLab {
namespace {
constexpr uint32_t RATE = 8000;
constexpr size_t BLOCK = 256;
constexpr size_t TOTAL = RATE * 5;
constexpr size_t BUFFERS = 3;
constexpr int CHANNEL = 0;
constexpr char DIRECTORY[] = "/audio-lab";
State current = State::Idle;
char statusText[64] = "ENTER grava 5 segundos.";
char path[40] = {};
File file;
int16_t* buffers = nullptr;
size_t lengths[BUFFERS] = {};
size_t queued = 0;
size_t completed = 0;
size_t samplesQueued = 0;
size_t samplesDone = 0;
uint32_t started = 0;
bool micActive = false;
bool speakerActive = false;

struct BusGuard {
  BusGuard() { MeshtasticApp::lockBus(); }
  ~BusGuard() { MeshtasticApp::unlockBus(); }
};

void closeFile() {
  BusGuard guard;
  if (file) file.close();
}

void releaseAudio() {
  if (micActive) {
    M5Cardputer.Mic.end();
    micActive = false;
  }
  if (speakerActive) {
    M5Cardputer.Speaker.end();
    speakerActive = false;
  }
  std::free(buffers);
  buffers = nullptr;
  Sound::begin();
  Sound::suspend(false);
}

void fail(const char* reason, bool discard) {
  releaseAudio();
  closeFile();
  bool removed = true;
  if (discard && path[0]) {
    BusGuard guard;
    removed = SD.remove(path);
    path[0] = '\0';
  }
  current = State::Error;
  std::snprintf(statusText, sizeof(statusText), "%s%s", reason,
                removed ? "" : " Parcial ficou no SD.");
}

void put16(uint8_t* out, uint16_t value) {
  out[0] = static_cast<uint8_t>(value);
  out[1] = static_cast<uint8_t>(value >> 8);
}
void put32(uint8_t* out, uint32_t value) {
  put16(out, static_cast<uint16_t>(value));
  put16(out + 2, static_cast<uint16_t>(value >> 16));
}

bool writeHeader() {
  uint8_t header[44] = {};
  std::memcpy(header, "RIFF", 4);
  put32(header + 4, 36 + TOTAL * 2);
  std::memcpy(header + 8, "WAVEfmt ", 8);
  put32(header + 16, 16);
  put16(header + 20, 1);
  put16(header + 22, 1);
  put32(header + 24, RATE);
  put32(header + 28, RATE * 2);
  put16(header + 32, 2);
  put16(header + 34, 16);
  std::memcpy(header + 36, "data", 4);
  put32(header + 40, TOTAL * 2);
  BusGuard guard;
  return file.write(header, sizeof(header)) == sizeof(header);
}

bool createFile() {
  BusGuard guard;
  if (!SdBus::mount(true)) {
    std::snprintf(statusText, sizeof(statusText), "microSD indisponivel.");
    return false;
  }
  if (!SD.exists(DIRECTORY) && !SD.mkdir(DIRECTORY)) {
    std::snprintf(statusText, sizeof(statusText), "Nao criou pasta no microSD.");
    return false;
  }
  File directory = SD.open(DIRECTORY, FILE_READ);
  const bool validDirectory = directory && directory.isDirectory();
  directory.close();
  if (!validDirectory) {
    std::snprintf(statusText, sizeof(statusText), "Pasta audio-lab invalida.");
    return false;
  }
  for (unsigned index = 0; index < 1000; ++index) {
    std::snprintf(path, sizeof(path), "/audio-lab/%03u.wav", index);
    if (!SD.exists(path)) {
      file = SD.open(path, FILE_WRITE);
      if (file) return true;
      break;
    }
  }
  path[0] = '\0';
  std::snprintf(statusText, sizeof(statusText), "Nao criou ficheiro no microSD.");
  return false;
}

bool allocateBuffers() {
  buffers = static_cast<int16_t*>(std::calloc(BUFFERS * BLOCK, sizeof(int16_t)));
  if (buffers) return true;
  std::snprintf(statusText, sizeof(statusText), "Sem memoria para audio.");
  return false;
}

void updateRecording() {
  const size_t active = M5Cardputer.Mic.isRecording();
  while (completed < queued && queued - completed > active) {
    const size_t index = completed % BUFFERS;
    const size_t bytes = lengths[index] * sizeof(int16_t);
    size_t written;
    {
      BusGuard guard;
      written = file.write(reinterpret_cast<const uint8_t*>(buffers + index * BLOCK), bytes);
    }
    if (written != bytes) return fail("Erro ao gravar no microSD.", true);
    samplesDone += lengths[index];
    ++completed;
  }
  if (samplesDone == TOTAL) {
    releaseAudio();
    closeFile();
    current = State::Ready;
    std::snprintf(statusText, sizeof(statusText), "Gravacao guardada.");
    return;
  }
  if (static_cast<uint32_t>(millis() - started) > 8000) {
    return fail("Captura demorou demasiado.", true);
  }
  if (queued > 0 && M5Cardputer.Mic.isRecording() == 0 && samplesQueued < TOTAL) {
    return fail("Captura interrompida.", true);
  }
  while (samplesQueued < TOTAL && queued - completed < 2) {
    const size_t index = queued % BUFFERS;
    const size_t remaining = TOTAL - samplesQueued;
    const size_t count = remaining < BLOCK ? remaining : BLOCK;
    if (!M5Cardputer.Mic.record(buffers + index * BLOCK, count, RATE)) {
      return fail("Erro de captura do microfone.", true);
    }
    lengths[index] = count;
    samplesQueued += count;
    ++queued;
  }
}

void updatePlaying() {
  while (samplesQueued < TOTAL && M5Cardputer.Speaker.isPlaying(CHANNEL) < 2) {
    const size_t index = queued % BUFFERS;
    const size_t remaining = TOTAL - samplesQueued;
    const size_t count = remaining < BLOCK ? remaining : BLOCK;
    size_t bytes;
    {
      BusGuard guard;
      bytes = file.read(reinterpret_cast<uint8_t*>(buffers + index * BLOCK), count * sizeof(int16_t));
    }
    if (bytes != count * sizeof(int16_t)) return fail("Erro ao ler audio do SD.", false);
    if (!M5Cardputer.Speaker.playRaw(buffers + index * BLOCK, count, RATE, false, 1, CHANNEL)) {
      return fail("Erro ao reproduzir audio.", false);
    }
    samplesQueued += count;
    ++queued;
  }
  samplesDone = samplesQueued;
  if (samplesQueued == TOTAL && !M5Cardputer.Speaker.isPlaying(CHANNEL)) {
    releaseAudio();
    closeFile();
    current = State::Ready;
    std::snprintf(statusText, sizeof(statusText), "Reproducao terminada.");
  }
}
}

bool record() {
  if (current == State::Recording || current == State::Playing) return false;
  path[0] = '\0';
  if (!createFile()) { current = State::Error; return false; }
  if (!writeHeader()) { fail("Erro ao criar WAV.", true); return false; }
  if (!allocateBuffers()) { fail("Sem memoria para audio.", true); return false; }
  Sound::suspend(true);
  M5Cardputer.Speaker.end();
  if (!M5Cardputer.Mic.begin()) { fail("Microfone indisponivel.", true); return false; }
  micActive = true;
  samplesDone = samplesQueued = queued = completed = 0;
  started = millis();
  current = State::Recording;
  std::snprintf(statusText, sizeof(statusText), "A gravar...");
  updateRecording();
  return current == State::Recording;
}

bool play() {
  if (current != State::Ready || !path[0]) return false;
  {
    BusGuard guard;
    if (!SdBus::mount(false)) {
      std::snprintf(statusText, sizeof(statusText), "microSD indisponivel.");
      current = State::Error;
      return false;
    }
    file = SD.open(path, FILE_READ);
    if (!file || file.size() != 44 + TOTAL * 2 || !file.seek(44)) {
      if (file) file.close();
      std::snprintf(statusText, sizeof(statusText), "Ficheiro audio indisponivel.");
      current = State::Error;
      return false;
    }
  }
  if (!allocateBuffers()) { closeFile(); current = State::Error; return false; }
  Sound::suspend(true);
  if (!M5Cardputer.Speaker.begin()) { fail("Coluna indisponivel.", false); return false; }
  speakerActive = true;
  samplesDone = samplesQueued = queued = completed = 0;
  current = State::Playing;
  std::snprintf(statusText, sizeof(statusText), "A reproduzir...");
  return true;
}

void update() {
  if (current == State::Recording) updateRecording();
  else if (current == State::Playing) updatePlaying();
}

void stop() {
  if (current == State::Recording) {
    fail("Gravacao cancelada.", true);
  } else if (current == State::Playing) {
    releaseAudio();
    closeFile();
    current = State::Ready;
    std::snprintf(statusText, sizeof(statusText), "Reproducao parada.");
  }
}

State state() { return current; }
unsigned progress() { return static_cast<unsigned>(samplesDone * 100 / TOTAL); }
const char* message() { return statusText; }
const char* filename() { return path; }

}
}
