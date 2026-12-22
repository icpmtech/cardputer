#pragma once
#include <cstddef>
#include <cstdint>

// Micro-kernel, fase 1: contabilidade de heap por processo e orcamento.
//
// Cada bloco alocado com MicroKernel::alloc leva um cabecalho de 8 bytes com o
// dono (processo) e o tamanho. Assim, o kernel sabe quanta RAM cada processo usa
// e pode libertar tudo o que um processo deixou ao ser terminado (fase 2).
//
// Regras:
//  - alloc/release sao o unico caminho para memoria de um processo que queremos
//    contabilizar; malloc/free diretos nao aparecem no contador.
//  - Orcamento (setBudget): alloc recusa o pedido (devolve nullptr) se o processo
//    ultrapassaria o limite. 0 = sem limite.
//  - Nao muda o comportamento de quem nao usa o kernel.
namespace CardputerOS {
namespace MicroKernel {

enum class Proc : uint8_t {
  Os = 0,
  Sabemos,
  Tempo,
  Market,
  Mesh,
  Debug,
  Net,
  Voz,
  HamLocator,
  HamCalc,
  Count
};

struct Usage {
  size_t bytes;    // bytes em uso agora (incluindo cabecalhos)
  size_t peak;     // pico desde o arranque
  size_t budget;   // limite (0 = sem limite)
  uint32_t blocks; // blocos vivos
  uint64_t cpuUs;  // tempo de CPU acumulado (us), atribuido pelo ciclo principal
};

const char* name(Proc process);

// Aloca `size` bytes para `process`. Devolve nullptr se faltar memoria ou se
// ultrapassar o orcamento do processo.
void* alloc(Proc process, size_t size);

// Liberta um bloco devolvido por alloc (aceita nullptr).
void release(void* pointer);

void setBudget(Proc process, size_t bytes);
Usage usage(Proc process);

// Processo ativo: os blocos alocados pelo firmware (com interceção) ficam nele.
void setActive(Proc process);
Proc active();

// Tempo de CPU: o ciclo principal (loop) soma aqui o tempo gasto com o processo ativo.
void addCpuMicros(Proc process, uint32_t micros);

#ifdef CARDPUTER_MK_INTERCEPT
// Usados pelos __wrap_malloc/free/realloc/calloc (ver MicroKernel.cpp).
void* interceptMalloc(size_t size);
void interceptFree(void* pointer);
void* interceptRealloc(void* pointer, size_t size);
#endif

}  // namespace MicroKernel
}  // namespace CardputerOS
