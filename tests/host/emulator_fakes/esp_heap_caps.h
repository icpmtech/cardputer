#pragma once
// Emulador: memoria "folgada" para a app Apps decidir que o HTTPS cabe.
#include <cstddef>
#include <cstdint>
constexpr uint32_t MALLOC_CAP_8BIT = 4;
inline size_t heap_caps_get_largest_free_block(uint32_t) { return 110000; }
