#pragma once
// Tarefa independente por app (fase 0 do conceito docs/microkernel/CONCEITO-MULTITHREAD.md).
//
// Uma app corre numa tarefa propria. Fala com a UI so por duas filas de tamanho fixo
// (mensagens copiadas por valor). Nao desenha e nao toca em hardware partilhado.
//
//  - No aparelho (ARDUINO): FreeRTOS (xTaskCreate, xQueue*).
//  - No host (testes): threads e mutex da biblioteca padrao, com a mesma API.
//
// Paragem: stop() pede a paragem e espera ate `timeoutMs`. Se a tarefa nao terminar
// a tempo, devolve false e NAO a mata: a UI decide (mostrar aviso). Matar tarefas
// a forca fica para a fase seguinte, quando a libertacao de memoria por processo
// estiver validada no aparelho.
//
// Regras para a funcao da tarefa:
//  - ler teclas com toApp.pop(...) e responder com toUi.push(...);
//  - verificar task.stopRequested() a cada ciclo e, ao sair, chamar task.markDone();
//  - nunca desenhar nem usar M5.Display / SPI / teclado diretamente.

#include <atomic>
#include <cstddef>
#include <cstdint>

// CPOS_HOST_BUILD: builds de teste/emulador (mesmo com ARDUINO definido) usam threads do host.
#if defined(ARDUINO) && !defined(CPOS_HOST_BUILD)
#define CPOS_APPTASK_FREERTOS 1
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#else
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#endif

namespace CardputerOS {
namespace AppTask {

// Mensagem de tamanho fixo. `kind` identifica o tipo (definido pela app).
struct Message {
  uint8_t kind = 0;
  uint8_t arg = 0;
  uint16_t value = 0;
};

// Fila de N mensagens. push nunca bloqueia: devolve false se estiver cheia.
template <size_t N>
class Mailbox {
 public:
  static_assert(N > 0, "fila sem capacidade");

  // Cria a fila (no aparelho aloca-a no heap). Devolve false se falhar.
  bool begin() {
#ifdef CPOS_APPTASK_FREERTOS
    if (handle_ == nullptr) handle_ = xQueueCreate(N, sizeof(Message));
    return handle_ != nullptr;
#else
    return true;
#endif
  }

  void end() {
#ifdef CPOS_APPTASK_FREERTOS
    if (handle_ != nullptr) {
      vQueueDelete(handle_);
      handle_ = nullptr;
    }
#endif
  }

  bool push(const Message& message) {
#ifdef CPOS_APPTASK_FREERTOS
    return handle_ != nullptr && xQueueSend(handle_, &message, 0) == pdTRUE;
#else
    std::lock_guard<std::mutex> lock(mutex_);
    if (items_.size() >= N) return false;
    items_.push_back(message);
    ready_.notify_one();
    return true;
#endif
  }

  // Espera ate `timeoutMs` por uma mensagem. Devolve false se nao chegou nenhuma.
  bool pop(Message& message, uint32_t timeoutMs) {
#ifdef CPOS_APPTASK_FREERTOS
    return handle_ != nullptr && xQueueReceive(handle_, &message, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
#else
    std::unique_lock<std::mutex> lock(mutex_);
    if (!ready_.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this] { return !items_.empty(); })) {
      return false;
    }
    message = items_.front();
    items_.pop_front();
    return true;
#endif
  }

  size_t capacity() const { return N; }

 private:
#ifdef CPOS_APPTASK_FREERTOS
  QueueHandle_t handle_ = nullptr;
#else
  std::mutex mutex_;
  std::condition_variable ready_;
  std::deque<Message> items_;
#endif
};

// Tarefa de uma app: duas filas (UI -> app e app -> UI) e um pedido de paragem.
// Capacidade de cada fila: 8 mensagens.
class Task {
 public:
  using Entry = void (*)(Task& self, void* argument);
  static constexpr size_t QUEUE = 8;

  Task() = default;
  Task(const Task&) = delete;
  Task& operator=(const Task&) = delete;

  // Cria as filas e arranca a tarefa. stackBytes e prioridade seguem o FreeRTOS.
  bool start(const char* name, uint32_t stackBytes, uint8_t priority, Entry entry, void* argument) {
    if (running_) return false;
    if (!toApp.begin() || !toUi.begin()) return false;
    stopRequested_.store(false);
    done_.store(false);
    running_ = true;
#ifdef CPOS_APPTASK_FREERTOS
    Launch launch{this, entry, argument};
    // xTaskCreate pede a pilha em palavras de 4 bytes (ESP32).
    const BaseType_t ok = xTaskCreate(&Task::trampoline, name, stackBytes / sizeof(StackType_t),
                                      new Launch(launch), priority, &handle_);
    if (ok != pdPASS) {
      running_ = false;
      toApp.end();
      toUi.end();
      return false;
    }
#else
    (void)name;
    (void)stackBytes;
    (void)priority;
    std::thread([this, entry, argument] {
      entry(*this, argument);
      done_.store(true);
    }).detach();
#endif
    return true;
  }

  // Usado pela tarefa: true quando a UI pediu paragem.
  bool stopRequested() const { return stopRequested_.load(); }

  // Usado pela tarefa, ao terminar.
  void markDone() { done_.store(true); }

  bool running() const { return running_ && !done_.load(); }

  // Pede paragem e espera ate `timeoutMs`. true = a tarefa terminou a tempo.
  // false = nao terminou (nao e morta; ver o cabecalho).
  bool stop(uint32_t timeoutMs) {
    stopRequested_.store(true);
    uint32_t waited = 0;
    while (!done_.load() && waited < timeoutMs) {
#ifdef CPOS_APPTASK_FREERTOS
      vTaskDelay(pdMS_TO_TICKS(5));
#else
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
#endif
      waited += 5;
    }
    if (!done_.load()) return false;
    running_ = false;
    toApp.end();
    toUi.end();
    return true;
  }

  Mailbox<QUEUE> toApp;  // UI -> app (teclas, pedidos)
  Mailbox<QUEUE> toUi;   // app -> UI (operacoes de desenho, resultados)

 private:
#ifdef CPOS_APPTASK_FREERTOS
  struct Launch {
    Task* task;
    Entry entry;
    void* argument;
  };
  static void trampoline(void* raw) {
    Launch* launch = static_cast<Launch*>(raw);
    launch->entry(*launch->task, launch->argument);
    launch->task->done_.store(true);
    delete launch;
    vTaskDelete(nullptr);
  }
  TaskHandle_t handle_ = nullptr;
#endif
  std::atomic<bool> stopRequested_{false};
  std::atomic<bool> done_{true};
  bool running_ = false;
};

// Espera ativa cedida ao sistema (para ciclos de leitura de sensores dentro da tarefa).
inline void sleepMs(uint32_t ms) {
#ifdef CPOS_APPTASK_FREERTOS
  vTaskDelay(pdMS_TO_TICKS(ms));
#else
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}

// Mutex do barramento I2C (teclado TCA8418, IMU BMI270, gestao de energia).
// Qualquer leitura I2C feita a partir de uma tarefa propria, ou fora do ciclo principal,
// tem de estar dentro de um BusGuard. Recursivo: um caminho pode chamar outro sem bloquear.
// Criar com begin() antes de arrancar qualquer tarefa que use o barramento.
class BusMutex {
 public:
  bool begin() {
#ifdef CPOS_APPTASK_FREERTOS
    if (handle_ == nullptr) handle_ = xSemaphoreCreateRecursiveMutex();
    return handle_ != nullptr;
#else
    return true;
#endif
  }

  void lock() {
#ifdef CPOS_APPTASK_FREERTOS
    if (handle_ != nullptr) xSemaphoreTakeRecursive(handle_, portMAX_DELAY);
#else
    mutex_.lock();
#endif
  }

  void unlock() {
#ifdef CPOS_APPTASK_FREERTOS
    if (handle_ != nullptr) xSemaphoreGiveRecursive(handle_);
#else
    mutex_.unlock();
#endif
  }

 private:
#ifdef CPOS_APPTASK_FREERTOS
  SemaphoreHandle_t handle_ = nullptr;
#else
  std::recursive_mutex mutex_;
#endif
};

// Mutex unico do barramento I2C da placa.
inline BusMutex& i2cBus() {
  static BusMutex bus;
  return bus;
}

class BusGuard {
 public:
  BusGuard() { i2cBus().lock(); }
  ~BusGuard() { i2cBus().unlock(); }
  BusGuard(const BusGuard&) = delete;
  BusGuard& operator=(const BusGuard&) = delete;
};

// Valor pequeno e copiavel (ex.: estado de uma app) partilhado entre a tarefa da app e a UI.
// Leitura e escrita sempre por copia, com secao critica (aparelho) ou mutex (host).
template <typename T>
class SharedValue {
 public:
  void set(const T& value) {
    lock();
    value_ = value;
    unlock();
  }
  T get() {
    lock();
    T copy = value_;
    unlock();
    return copy;
  }

 private:
#ifdef CPOS_APPTASK_FREERTOS
  void lock() { portENTER_CRITICAL(&mux_); }
  void unlock() { portEXIT_CRITICAL(&mux_); }
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
#else
  void lock() { mutex_.lock(); }
  void unlock() { mutex_.unlock(); }
  std::mutex mutex_;
#endif
  T value_{};
};

// App com estado: a tarefa aplica cada mensagem ao estado (so a tarefa mexe nele) e publica
// uma copia. A UI envia uma mensagem com request(), que espera pelo ack da tarefa e devolve
// o estado atualizado. Assim o desenho continua so na UI, e a logica corre na tarefa.
template <typename State>
class Runner {
 public:
  using Apply = void (*)(State& state, const Message& message);
  static constexpr uint8_t ACK = 0xAC;

  // Arranca a tarefa com o estado inicial. Devolve false se nao conseguir.
  bool start(const char* name, uint32_t stackBytes, State initial, Apply apply) {
    state_ = initial;
    apply_ = apply;
    shared_.set(initial);
    return task_.start(name, stackBytes, 1, &Runner::entry, this);
  }

  // Envia uma mensagem e espera ate `timeoutMs` pelo ack. Copia o estado para `out`.
  // false = a tarefa nao respondeu a tempo (a UI mantem o estado anterior).
  bool request(const Message& message, State& out, uint32_t timeoutMs) {
    if (!task_.running()) return false;
    if (!task_.toApp.push(message)) return false;
    Message ack;
    if (!task_.toUi.pop(ack, timeoutMs) || ack.kind != ACK) return false;
    out = shared_.get();
    return true;
  }

  bool stop(uint32_t timeoutMs) { return task_.stop(timeoutMs); }
  bool running() const { return task_.running(); }

 private:
  static void entry(Task& self, void* argument) {
    Runner* runner = static_cast<Runner*>(argument);
    Message message;
    while (!self.stopRequested()) {
      if (!self.toApp.pop(message, 10)) continue;
      runner->apply_(runner->state_, message);
      runner->shared_.set(runner->state_);
      self.toUi.push(Message{ACK, 0, 0});
    }
    self.markDone();
  }

  Task task_;
  State state_{};
  SharedValue<State> shared_;
  Apply apply_ = nullptr;
};

}  // namespace AppTask
}  // namespace CardputerOS
