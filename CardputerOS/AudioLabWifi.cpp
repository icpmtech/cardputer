#include "AudioLabWifi.h"

#include "MeshtasticApp.h"
#include "SdBus.h"

#include <Arduino.h>
#include <SD.h>
#include <cstdio>
#include <cstring>

#if defined(AUDIO_LAB_WIFI_TEST)
#include <winsock2.h>
#include <ws2tcpip.h>
#elif defined(ARDUINO) && !defined(EMULATOR_MESH)
#include <WiFi.h>
#include <cerrno>
#include <fcntl.h>
#include <lwip/inet.h>
#include <lwip/sockets.h>
#include <unistd.h>
#endif

namespace CardputerOS {
namespace AudioLabWifi {
namespace {
State current = State::Idle;
char statusText[64] = "Wi-Fi: configure IP e chave.";
size_t sent = 0;
constexpr size_t FILE_SIZE = 80044;

#if defined(AUDIO_LAB_WIFI_TEST) || (defined(ARDUINO) && !defined(EMULATOR_MESH))
constexpr uint32_t TIMEOUT_MS = 15000;
constexpr size_t BUFFER_SIZE = 512;
#ifdef AUDIO_LAB_WIFI_TEST
using Socket = SOCKET;
constexpr Socket INVALID = INVALID_SOCKET;
bool blocked() {
  const int error = WSAGetLastError();
  return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS;
}
bool setNonBlocking(Socket socket) {
  u_long mode = 1;
  return ioctlsocket(socket, FIONBIO, &mode) == 0;
}
void closeSocket(Socket socket) { closesocket(socket); }
bool connectedWifi() { return true; }
#else
using Socket = int;
constexpr Socket INVALID = -1;
bool blocked() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS; }
bool setNonBlocking(Socket socket) {
  const int flags = fcntl(socket, F_GETFL, 0);
  return flags >= 0 && fcntl(socket, F_SETFL, flags | O_NONBLOCK) == 0;
}
void closeSocket(Socket socket) { ::close(socket); }
bool connectedWifi() { return WiFi.status() == WL_CONNECTED; }
#endif

struct BusGuard {
  BusGuard() { MeshtasticApp::lockBus(); }
  ~BusGuard() { MeshtasticApp::unlockBus(); }
};

enum class Phase : uint8_t { Connect, Header, Data, Response };
Socket socketFd = INVALID;
File file;
Phase phase = Phase::Connect;
uint32_t lastActivity = 0;
char header[256] = {};
size_t headerLength = 0;
size_t headerSent = 0;
uint8_t buffer[BUFFER_SIZE];
size_t buffered = 0;
size_t bufferSent = 0;
char response[96] = {};
size_t responseLength = 0;

void cleanup() {
  if (socketFd != INVALID) {
    closeSocket(socketFd);
    socketFd = INVALID;
  }
  {
    BusGuard guard;
    if (file) file.close();
  }
  std::memset(header, 0, sizeof(header));
}

void fail(const char* text) {
  cleanup();
  current = State::Error;
  std::snprintf(statusText, sizeof(statusText), "%s", text);
}

bool validToken(const char* token) {
  if (!token || std::strlen(token) != 32) return false;
  for (size_t i = 0; i < 32; ++i) {
    if (!((token[i] >= '0' && token[i] <= '9') ||
          (token[i] >= 'a' && token[i] <= 'f'))) return false;
  }
  return true;
}

bool writeSome(const uint8_t* data, size_t length, size_t& offset) {
  const int result = ::send(socketFd, reinterpret_cast<const char*>(data + offset),
                            static_cast<int>(length - offset), 0);
  if (result > 0) {
    offset += static_cast<size_t>(result);
    lastActivity = millis();
    return true;
  }
  if (result < 0 && blocked()) return true;
  fail("Falha ao enviar por Wi-Fi.");
  return false;
}
#endif
}

bool start(const char* path, const char* address, const char* token, uint16_t port) {
  if (current == State::Sending) return false;
#if defined(AUDIO_LAB_WIFI_TEST) || (defined(ARDUINO) && !defined(EMULATOR_MESH))
  sent = 0;
  if (!connectedWifi()) { fail("Ligue Wi-Fi em Sabemos primeiro."); return false; }
  if (!path || !path[0]) { fail("Grave audio primeiro."); return false; }
  if (!validToken(token)) { fail("Chave deve ter 32 digitos hex."); return false; }
  if (!port) { fail("Porta invalida."); return false; }
  sockaddr_in target = {};
  target.sin_family = AF_INET;
  target.sin_port = htons(port);
  if (!address || inet_pton(AF_INET, address, &target.sin_addr) != 1) {
    fail("Endereco IPv4 invalido.");
    return false;
  }
  {
    BusGuard guard;
    if (SdBus::mount(false)) file = SD.open(path, FILE_READ);
    if (!file || file.size() != FILE_SIZE) {
      if (file) file.close();
      current = State::Error;
      std::snprintf(statusText, sizeof(statusText), "WAV indisponivel no microSD.");
      return false;
    }
  }
  const int length = std::snprintf(header, sizeof(header),
      "POST /audio HTTP/1.1\r\nHost: %s:%u\r\nAuthorization: Bearer %s\r\n"
      "Content-Type: audio/wav\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
      address, static_cast<unsigned>(port), token, static_cast<unsigned>(FILE_SIZE));
  if (length < 0 || static_cast<size_t>(length) >= sizeof(header)) {
    fail("Cabecalho HTTP invalido.");
    return false;
  }
  headerLength = static_cast<size_t>(length);
  headerSent = buffered = bufferSent = responseLength = 0;
  socketFd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (socketFd == INVALID || !setNonBlocking(socketFd)) {
    fail("Nao foi possivel abrir rede.");
    return false;
  }
  const int result = ::connect(socketFd, reinterpret_cast<const sockaddr*>(&target), sizeof(target));
  if (result != 0 && !blocked()) { fail("Nao ligou ao recetor."); return false; }
  phase = result == 0 ? Phase::Header : Phase::Connect;
  lastActivity = millis();
  current = State::Sending;
  std::snprintf(statusText, sizeof(statusText), "A enviar HTTP sem cifra...");
  return true;
#else
  (void)path;
  (void)address;
  (void)token;
  (void)port;
  current = State::Error;
  std::snprintf(statusText, sizeof(statusText), "Wi-Fi indisponivel no emulador.");
  return false;
#endif
}

void update() {
#if defined(AUDIO_LAB_WIFI_TEST) || (defined(ARDUINO) && !defined(EMULATOR_MESH))
  if (current != State::Sending) return;
  if (!connectedWifi()) return fail("Ligacao Wi-Fi perdida.");
  if (static_cast<uint32_t>(millis() - lastActivity) > TIMEOUT_MS)
    return fail("Tempo de envio esgotado.");
  if (phase == Phase::Connect) {
    fd_set writable;
    fd_set exceptional;
    FD_ZERO(&writable);
    FD_ZERO(&exceptional);
    FD_SET(socketFd, &writable);
    FD_SET(socketFd, &exceptional);
    timeval timeout = {};
    const int ready = select(static_cast<int>(socketFd + 1), nullptr, &writable, &exceptional, &timeout);
    if (ready < 0) return fail("Erro ao ligar ao recetor.");
    if (!ready) return;
    int error = 0;
#ifdef AUDIO_LAB_WIFI_TEST
    int length = sizeof(error);
    if (getsockopt(socketFd, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length) != 0 || error)
#else
    socklen_t length = sizeof(error);
    if (getsockopt(socketFd, SOL_SOCKET, SO_ERROR, &error, &length) != 0 || error)
#endif
      return fail("Nao ligou ao recetor.");
    phase = Phase::Header;
    lastActivity = millis();
  }
  if (phase == Phase::Header) {
    if (!writeSome(reinterpret_cast<const uint8_t*>(header), headerLength, headerSent)) return;
    if (headerSent != headerLength) return;
    std::memset(header, 0, sizeof(header));
    phase = Phase::Data;
  }
  if (phase == Phase::Data) {
    if (bufferSent == buffered && sent < FILE_SIZE) {
      const size_t remaining = FILE_SIZE - sent;
      const size_t wanted = remaining < BUFFER_SIZE ? remaining : BUFFER_SIZE;
      {
        BusGuard guard;
        buffered = file.read(buffer, wanted);
      }
      bufferSent = 0;
      if (buffered != wanted) return fail("Erro a ler WAV do microSD.");
    }
    const size_t before = bufferSent;
    if (!writeSome(buffer, buffered, bufferSent)) return;
    sent += bufferSent - before;
    if (sent != FILE_SIZE) return;
    phase = Phase::Response;
  }
  if (phase == Phase::Response) {
    const int result = ::recv(socketFd, response + responseLength,
                              static_cast<int>(sizeof(response) - 1 - responseLength), 0);
    if (result < 0 && blocked()) return;
    if (result <= 0) return fail("Sem resposta do recetor.");
    responseLength += static_cast<size_t>(result);
    response[responseLength] = '\0';
    lastActivity = millis();
    const char* end = std::strchr(response, '\n');
    if (!end && responseLength < sizeof(response) - 1) return;
    if (!end || (std::strncmp(response, "HTTP/1.1 201 ", 13) != 0 &&
                 std::strncmp(response, "HTTP/1.0 201 ", 13) != 0))
      return fail("Recetor recusou o audio.");
    cleanup();
    current = State::Success;
    std::snprintf(statusText, sizeof(statusText), "Audio recebido no computador.");
  }
#endif
}

void stop() {
#if defined(AUDIO_LAB_WIFI_TEST) || (defined(ARDUINO) && !defined(EMULATOR_MESH))
  if (current == State::Sending) {
    cleanup();
    current = State::Idle;
    std::snprintf(statusText, sizeof(statusText), "Envio cancelado.");
  }
#endif
}
State state() { return current; }
const char* message() { return statusText; }
unsigned progress() { return static_cast<unsigned>(sent * 100 / FILE_SIZE); }

}
}
