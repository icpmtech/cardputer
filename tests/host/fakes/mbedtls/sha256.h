#pragma once
#include <cstddef>
#include <cstring>

struct mbedtls_sha256_context {};
inline bool testHashMatches = true;
inline void mbedtls_sha256_init(mbedtls_sha256_context*) {}
inline void mbedtls_sha256_free(mbedtls_sha256_context*) {}
inline int mbedtls_sha256_starts_ret(mbedtls_sha256_context*, int) { return 0; }
inline int mbedtls_sha256_update_ret(mbedtls_sha256_context*, const unsigned char*, size_t) { return 0; }
inline int mbedtls_sha256_finish_ret(mbedtls_sha256_context*, unsigned char* output) {
  std::memcpy(output, RECOVERY_IMAGE_SHA256, 32);
  if (!testHashMatches) output[0] ^= 1;
  return 0;
}
