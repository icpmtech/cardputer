// Testes do modulo AppTask (tarefa independente por app). Compilar com -pthread.
#include <atomic>
#include <cassert>
#include <cstdio>
#include <thread>

#include "../../CardputerOS/AppTask.h"

using namespace CardputerOS::AppTask;

static void testMailbox() {
  Mailbox<3> box;
  assert(box.begin());
  Message m;
  // Fila vazia: pop com timeout curto devolve false.
  assert(!box.pop(m, 10));
  assert(box.push({1, 10, 100}));
  assert(box.push({2, 20, 200}));
  assert(box.push({3, 30, 300}));
  assert(!box.push({4, 40, 400}));  // cheia: nao bloqueia, devolve false
  assert(box.pop(m, 10) && m.kind == 1 && m.arg == 10 && m.value == 100);
  assert(box.pop(m, 10) && m.kind == 2);
  assert(box.pop(m, 10) && m.kind == 3);
  assert(!box.pop(m, 10));
  box.end();
  std::puts("ok: fila de mensagens (ordem, capacidade, timeout)");
}

// Tarefa de eco: responde a cada pedido com arg+1 ate receber paragem.
static void echoEntry(Task& self, void*) {
  Message m;
  while (!self.stopRequested()) {
    if (self.toApp.pop(m, 5)) {
      self.toUi.push({m.kind, static_cast<uint8_t>(m.arg + 1), m.value});
    }
  }
  self.markDone();
}

static void testTaskRoundTripAndStop() {
  Task task;
  assert(task.start("eco", 4096, 1, echoEntry, nullptr));
  for (uint8_t i = 0; i < 5; ++i) {
    assert(task.toApp.push({7, i, static_cast<uint16_t>(i * 10)}));
  }
  Message reply;
  for (uint8_t i = 0; i < 5; ++i) {
    assert(task.toUi.pop(reply, 500));
    assert(reply.kind == 7 && reply.arg == i + 1 && reply.value == i * 10);
  }
  assert(task.stop(500));  // termina a tempo
  assert(!task.running());
  std::puts("ok: tarefa responde em ordem e para com pedido de paragem");
}

// Tarefa que ignora a paragem durante mais tempo do que o limite.
static std::atomic<bool> releaseStubborn{false};
static void stubbornEntry(Task& self, void*) {
  while (!releaseStubborn.load()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  self.markDone();
}

static void testStopTimeoutDoesNotBlock() {
  releaseStubborn.store(false);
  Task task;
  assert(task.start("teimosa", 4096, 1, stubbornEntry, nullptr));
  const auto before = std::chrono::steady_clock::now();
  assert(!task.stop(100));  // nao termina: devolve false sem ficar preso
  const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - before).count();
  assert(took < 500);
  assert(task.running());  // continua a correr: a UI decide o que fazer
  releaseStubborn.store(true);  // deixa a tarefa acabar
  for (int i = 0; i < 200 && task.running(); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  assert(task.stop(500));
  std::puts("ok: paragem com timeout devolve false sem bloquear");
}

int main() {
  testMailbox();
  testTaskRoundTripAndStop();
  testStopTimeoutDoesNotBlock();
  std::puts("AppTask: todos os testes passaram");
  return 0;
}
