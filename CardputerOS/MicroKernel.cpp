#include "MicroKernel.h"

#include <cstdlib>
#include <cstring>

#ifdef ARDUINO
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

// Com CARDPUTER_MK_INTERCEPT, o linker desvia malloc/free/realloc/calloc para
// __wrap_* (--wrap): cada bloco do firmware fica contabilizado no processo ativo.
// Nessa modalidade e so contabilidade (sem orcamento), para nao bloquear pedidos
// legitimos; o orcamento continua a valer para MicroKernel::alloc.
#ifdef CARDPUTER_MK_INTERCEPT
// O malloc/free do newlib chamam as variantes reentrantes (_malloc_r, ...). Se o
// kernel chamasse malloc() real, cairia de novo no wrapper. Por isso usa-se a
// variante reentrante real (__real__*_r), com o _reent global.
#include <sys/reent.h>
extern "C" {
void* __real__malloc_r(struct _reent* reent, size_t size);
void __real__free_r(struct _reent* reent, void* pointer);
void* __real__realloc_r(struct _reent* reent, void* pointer, size_t size);
void* __real__calloc_r(struct _reent* reent, size_t count, size_t size);
}
#define MK_RAW_MALLOC(n) __real__malloc_r(_impure_ptr, (n))
#define MK_RAW_FREE(p) __real__free_r(_impure_ptr, (p))
#define MK_RAW_REALLOC(p, n) __real__realloc_r(_impure_ptr, (p), (n))
#else
#define MK_RAW_MALLOC(n) std::malloc(n)
#define MK_RAW_FREE(p) std::free(p)
#define MK_RAW_REALLOC(p, n) std::realloc((p), (n))
#endif

namespace CardputerOS {
namespace MicroKernel {
namespace {

constexpr size_t HEADER = 8;  // mantem o bloco alinhado a 8 bytes

struct Header {
  uint32_t size;  // bytes pedidos pelo processo
  uint8_t owner;  // Proc
  uint8_t magic;  // 0xA5: cabecalho valido
  uint16_t reserved;
};
static_assert(sizeof(Header) == HEADER, "cabecalho de 8 bytes");

constexpr uint8_t MAGIC = 0xA5;
constexpr size_t COUNT = static_cast<size_t>(Proc::Count);

struct Account {
  size_t bytes = 0;
  size_t peak = 0;
  size_t budget = 0;
  uint32_t blocks = 0;
  uint64_t cpuUs = 0;
};

Account accounts[COUNT];
volatile uint8_t activeProcess = static_cast<uint8_t>(Proc::Os);

#ifdef ARDUINO
portMUX_TYPE accountMux = portMUX_INITIALIZER_UNLOCKED;
#define MK_LOCK() portENTER_CRITICAL(&accountMux)
#define MK_UNLOCK() portEXIT_CRITICAL(&accountMux)
#else
#define MK_LOCK() ((void)0)
#define MK_UNLOCK() ((void)0)
#endif

const char* const NAMES[COUNT] = {"os", "sabemos", "tempo", "mercado", "mesh", "debug", "net", "voz", "ham_loc", "ham_calc"};

Account& accountOf(Proc process) {
  return accounts[static_cast<size_t>(process)];
}

void charge(Proc process, size_t total) {
  MK_LOCK();
  Account& account = accountOf(process);
  account.bytes += total;
  if (account.bytes > account.peak) account.peak = account.bytes;
  account.blocks++;
  MK_UNLOCK();
}

void discharge(Proc process, size_t total) {
  MK_LOCK();
  Account& account = accountOf(process);
  account.bytes = account.bytes >= total ? account.bytes - total : 0;
  if (account.blocks) account.blocks--;
  MK_UNLOCK();
}

// Reserva um bloco com cabecalho para `process`. enforce: aplica o orcamento.
void* allocFor(Proc process, size_t size, bool enforce) {
  if (static_cast<size_t>(process) >= COUNT || size == 0 || size > 0x7FFFFFFFu) return nullptr;
  const size_t total = size + HEADER;
  if (enforce) {
    MK_LOCK();
    const Account& account = accountOf(process);
    const bool over = account.budget && account.bytes + total > account.budget;
    MK_UNLOCK();
    if (over) return nullptr;
  }
  uint8_t* raw = static_cast<uint8_t*>(MK_RAW_MALLOC(total));
  if (!raw) return nullptr;
  Header header{};
  header.size = static_cast<uint32_t>(size);
  header.owner = static_cast<uint8_t>(process);
  header.magic = MAGIC;
  std::memcpy(raw, &header, sizeof(header));
  charge(process, total);
  return raw + HEADER;
}

// Le o cabecalho de um bloco; false se nao for um bloco do kernel.
bool headerOf(void* pointer, Header& header) {
  std::memcpy(&header, static_cast<uint8_t*>(pointer) - HEADER, sizeof(header));
  return header.magic == MAGIC && header.owner < COUNT;
}

}  // namespace

const char* name(Proc process) {
  const size_t index = static_cast<size_t>(process);
  return index < COUNT ? NAMES[index] : "?";
}

void setActive(Proc process) {
  if (static_cast<size_t>(process) < COUNT) activeProcess = static_cast<uint8_t>(process);
}

Proc active() { return static_cast<Proc>(activeProcess); }

void addCpuMicros(Proc process, uint32_t micros) {
  if (static_cast<size_t>(process) >= COUNT) return;
  MK_LOCK();
  accounts[static_cast<size_t>(process)].cpuUs += micros;
  MK_UNLOCK();
}

void* alloc(Proc process, size_t size) { return allocFor(process, size, true); }

void release(void* pointer) {
  if (!pointer) return;
  Header header;
  uint8_t* raw = static_cast<uint8_t*>(pointer) - HEADER;
  if (!headerOf(pointer, header)) {
    // Bloco fora do kernel (ou corrompido): nao mexer na contabilidade.
    MK_RAW_FREE(raw);
    return;
  }
  discharge(static_cast<Proc>(header.owner), static_cast<size_t>(header.size) + HEADER);
  MK_RAW_FREE(raw);
}

void setBudget(Proc process, size_t bytes) {
  if (static_cast<size_t>(process) < COUNT) {
    MK_LOCK();
    accountOf(process).budget = bytes;
    MK_UNLOCK();
  }
}

Usage usage(Proc process) {
  MK_LOCK();
  const Account account = accountOf(process);
  MK_UNLOCK();
  return Usage{account.bytes, account.peak, account.budget, account.blocks, account.cpuUs};
}

#ifdef CARDPUTER_MK_INTERCEPT
// Interceção do heap inteiro: contabiliza sem orcamento.
void* interceptMalloc(size_t size) {
  if (size == 0) size = 1;
  return allocFor(active(), size, false);
}

void interceptFree(void* pointer) {
  if (!pointer) return;
  Header header;
  // Ponteiro sem cabecalho do kernel: nao libertar (evita corromper o heap).
  if (!headerOf(pointer, header)) return;
  discharge(static_cast<Proc>(header.owner), static_cast<size_t>(header.size) + HEADER);
  MK_RAW_FREE(static_cast<uint8_t*>(pointer) - HEADER);
}

void* interceptRealloc(void* pointer, size_t size) {
  if (!pointer) return interceptMalloc(size);
  if (size == 0) {
    release(pointer);
    return nullptr;
  }
  Header header;
  if (!headerOf(pointer, header)) return nullptr;  // nao e nosso: nao mexer
  uint8_t* raw = static_cast<uint8_t*>(pointer) - HEADER;
  uint8_t* moved = static_cast<uint8_t*>(MK_RAW_REALLOC(raw, size + HEADER));
  if (!moved) return nullptr;  // o bloco original continua valido
  const Proc owner = static_cast<Proc>(header.owner);
  discharge(owner, static_cast<size_t>(header.size) + HEADER);
  Header updated = header;
  updated.size = static_cast<uint32_t>(size);
  std::memcpy(moved, &updated, sizeof(updated));
  charge(owner, size + HEADER);
  return moved + HEADER;
}
#endif

}  // namespace MicroKernel
}  // namespace CardputerOS

#ifdef CARDPUTER_MK_INTERCEPT
extern "C" {
// Variantes reentrantes (ver --wrap=_malloc_r em platformio.ini, ambiente intercept).
void* __wrap__malloc_r(struct _reent*, size_t size) {
  return CardputerOS::MicroKernel::interceptMalloc(size);
}
void __wrap__free_r(struct _reent*, void* pointer) { CardputerOS::MicroKernel::interceptFree(pointer); }
void* __wrap__realloc_r(struct _reent*, void* pointer, size_t size) {
  return CardputerOS::MicroKernel::interceptRealloc(pointer, size);
}
void* __wrap__calloc_r(struct _reent*, size_t count, size_t size) {
  if (count && size > 0x7FFFFFFFu / count) return nullptr;
  const size_t total = count * size;
  void* pointer = CardputerOS::MicroKernel::interceptMalloc(total);
  if (pointer) std::memset(pointer, 0, total);
  return pointer;
}
void* __wrap_malloc(size_t size) { return CardputerOS::MicroKernel::interceptMalloc(size); }

void __wrap_free(void* pointer) { CardputerOS::MicroKernel::interceptFree(pointer); }

void* __wrap_realloc(void* pointer, size_t size) {
  return CardputerOS::MicroKernel::interceptRealloc(pointer, size);
}

void* __wrap_calloc(size_t count, size_t size) {
  if (count && size > 0x7FFFFFFFu / count) return nullptr;
  const size_t total = count * size;
  void* pointer = CardputerOS::MicroKernel::interceptMalloc(total);
  if (pointer) std::memset(pointer, 0, total);
  return pointer;
}
}
#endif
