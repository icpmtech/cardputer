#pragma once
// Emulador: memoria igual ao aparelho fisico (arranque: maior bloco 36852 B, livre 71152 B).
#include <cstddef>
#include <cstdint>
#include <cstdlib>
constexpr uint32_t MALLOC_CAP_8BIT = 4;
constexpr uint32_t MALLOC_CAP_INTERNAL = 1 << 11;
constexpr uint32_t MALLOC_CAP_DEFAULT = 1 << 12;
inline size_t heap_caps_get_largest_free_block(uint32_t) { return 36852; }
inline size_t heap_caps_get_free_size(uint32_t) { return 71152; }
// Como no aparelho: um pedido maior do que o maior bloco livre falha (nullptr).
inline void* heap_caps_malloc(size_t size, uint32_t) {
  if (size > 36852) return nullptr;
  return std::malloc(size);
}
inline void* heap_caps_calloc(size_t n, size_t size, uint32_t) {
  if (n * size > 36852) return nullptr;
  return std::calloc(n, size);
}
inline void heap_caps_free(void* p) { std::free(p); }
