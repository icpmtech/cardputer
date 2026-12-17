#include "MicroKernel.h"

#include <cstdlib>
#include <cstring>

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
};

Account accounts[COUNT];

const char* const NAMES[COUNT] = {"os", "sabemos", "tempo", "mercado", "mesh", "debug"};

Account& accountOf(Proc process) {
  return accounts[static_cast<size_t>(process)];
}

}  // namespace

const char* name(Proc process) {
  const size_t index = static_cast<size_t>(process);
  return index < COUNT ? NAMES[index] : "?";
}

void* alloc(Proc process, size_t size) {
  if (static_cast<size_t>(process) >= COUNT || size == 0 || size > 0x7FFFFFFFu) return nullptr;
  Account& account = accountOf(process);
  const size_t total = size + HEADER;
  if (account.budget && account.bytes + total > account.budget) return nullptr;

  uint8_t* raw = static_cast<uint8_t*>(std::malloc(total));
  if (!raw) return nullptr;
  Header header{};
  header.size = static_cast<uint32_t>(size);
  header.owner = static_cast<uint8_t>(process);
  header.magic = MAGIC;
  std::memcpy(raw, &header, sizeof(header));

  account.bytes += total;
  if (account.bytes > account.peak) account.peak = account.bytes;
  account.blocks++;
  return raw + HEADER;
}

void release(void* pointer) {
  if (!pointer) return;
  uint8_t* raw = static_cast<uint8_t*>(pointer) - HEADER;
  Header header;
  std::memcpy(&header, raw, sizeof(header));
  if (header.magic != MAGIC || header.owner >= COUNT) {
    // Bloco fora do kernel (ou corrompido): nao mexer na contabilidade.
    std::free(raw);
    return;
  }
  Account& account = accountOf(static_cast<Proc>(header.owner));
  const size_t total = static_cast<size_t>(header.size) + HEADER;
  account.bytes = account.bytes >= total ? account.bytes - total : 0;
  if (account.blocks) account.blocks--;
  std::free(raw);
}

void setBudget(Proc process, size_t bytes) {
  if (static_cast<size_t>(process) < COUNT) accountOf(process).budget = bytes;
}

Usage usage(Proc process) {
  const Account& account = accountOf(process);
  return Usage{account.bytes, account.peak, account.budget, account.blocks};
}

}  // namespace MicroKernel
}  // namespace CardputerOS
