#include "NetService.h"

#include "MicroKernel.h"

#ifdef ARDUINO
#include <HTTPClient.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#endif

#include <cstdio>
#include <cstring>

namespace CardputerOS {
namespace NetService {
namespace {

constexpr size_t URL_CAPACITY = 200;
constexpr size_t QUEUE_LENGTH = 4;
constexpr size_t BODY_LIMIT = 24576;     // maior resposta aceite (bytes)
constexpr uint32_t REQUEST_TIMEOUT_MS = 12000;
constexpr uint32_t STACK_WORDS = 6144;   // bytes da tarefa = palavras de 4

struct Request {
  uint32_t id;
  char url[URL_CAPACITY];
};

#ifdef ARDUINO
QueueHandle_t requests = nullptr;
QueueHandle_t responses = nullptr;

// Le o corpo inteiro (ate BODY_LIMIT) para um bloco do kernel no processo Net.
int fetch(const char* url, Response& out) {
  out.body = nullptr;
  out.length = 0;
  if (WiFi.status() != WL_CONNECTED) return -1;
  HTTPClient http;
  WiFiClient client;
  if (!http.begin(client, url)) return -2;
  http.setTimeout(REQUEST_TIMEOUT_MS);
  http.addHeader("User-Agent", "CardputerOS-net/1.0");
  const int status = http.GET();
  if (status != HTTP_CODE_OK) {
    http.end();
    return status;
  }
  const int declared = http.getSize();
  if (declared > 0 && static_cast<size_t>(declared) > BODY_LIMIT) {
    http.end();
    return -3;
  }
  const size_t capacity = declared > 0 ? static_cast<size_t>(declared) + 1 : BODY_LIMIT + 1;
  char* body = static_cast<char*>(MicroKernel::alloc(MicroKernel::Proc::Net, capacity));
  if (!body) {
    http.end();
    return -4;
  }
  WiFiClient* stream = http.getStreamPtr();
  size_t written = 0;
  const uint32_t deadline = millis() + REQUEST_TIMEOUT_MS;
  while (written < capacity - 1 && millis() < deadline && http.connected()) {
    const size_t available = stream ? stream->available() : 0;
    if (!available) {
      if (declared > 0 && written >= static_cast<size_t>(declared)) break;
      delay(2);
      continue;
    }
    const size_t room = capacity - 1 - written;
    const int got = stream->readBytes(body + written, available < room ? available : room);
    if (got > 0) written += static_cast<size_t>(got);
  }
  body[written] = '\0';
  http.end();
  out.body = body;
  out.length = written;
  return status;
}

void serviceTask(void*) {
  for (;;) {
    Request request{};
    if (xQueueReceive(requests, &request, portMAX_DELAY) != pdTRUE) continue;
    Response response{};
    response.id = request.id;
    response.status = fetch(request.url, response);
    // Fila de respostas cheia: liberta o corpo para nao perder memoria.
    if (xQueueSend(responses, &response, 0) != pdTRUE) release(response);
  }
}
#endif

}  // namespace

bool init() {
#ifdef ARDUINO
  if (requests) return true;
  MicroKernel::setBudget(MicroKernel::Proc::Net, 48u * 1024u);
  requests = xQueueCreate(QUEUE_LENGTH, sizeof(Request));
  responses = xQueueCreate(QUEUE_LENGTH, sizeof(Response));
  if (!requests || !responses) return false;
  return xTaskCreate(serviceTask, "net-svc", STACK_WORDS, nullptr, 1, nullptr) == pdPASS;
#else
  return false;
#endif
}

bool request(const char* url, uint32_t id) {
#ifdef ARDUINO
  // Criado so quando e preciso: a tarefa e a stack so custam memoria se houver pedidos.
  if (!requests && !init()) return false;
  if (!url || std::strncmp(url, "http://", 7) != 0) return false;
  Request item{};
  item.id = id;
  std::snprintf(item.url, sizeof(item.url), "%s", url);
  return xQueueSend(requests, &item, 0) == pdTRUE;
#else
  (void)url;
  (void)id;
  return false;
#endif
}

bool poll(Response& out) {
#ifdef ARDUINO
  if (!responses) return false;
  return xQueueReceive(responses, &out, 0) == pdTRUE;
#else
  (void)out;
  return false;
#endif
}

void release(Response& response) {
  MicroKernel::release(response.body);
  response.body = nullptr;
  response.length = 0;
}

}  // namespace NetService
}  // namespace CardputerOS
