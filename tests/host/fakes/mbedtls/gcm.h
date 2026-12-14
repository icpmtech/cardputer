#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

// Fake do AES-GCM do mbedTLS para testes no PC (sem mbedTLS instalado).
// NAO e criptografia: um fluxo pseudo-aleatorio derivado de chave+IV e uma
// etiqueta FNV sobre tudo. Chega para testar o formato, a ida e volta, a
// chave errada e a deteccao de adulteracoes. No ESP32 usa-se o real.
constexpr int MBEDTLS_GCM_ENCRYPT = 1;
constexpr int MBEDTLS_GCM_DECRYPT = 0;
constexpr int MBEDTLS_ERR_GCM_AUTH_FAILED = -0x0012;
enum mbedtls_cipher_id_t { MBEDTLS_CIPHER_ID_AES = 2 };
struct mbedtls_gcm_context {
  unsigned char key[32] = {};
};
inline void mbedtls_gcm_init(mbedtls_gcm_context* ctx) { *ctx = mbedtls_gcm_context{}; }
inline void mbedtls_gcm_free(mbedtls_gcm_context* ctx) { std::memset(ctx->key, 0, 32); }
inline int mbedtls_gcm_setkey(mbedtls_gcm_context* ctx, mbedtls_cipher_id_t, const unsigned char* key,
                              unsigned int bits) {
  if (bits != 256) return -1;
  std::memcpy(ctx->key, key, 32);
  return 0;
}
inline uint64_t testGcmMix(uint64_t hash, const unsigned char* data, size_t length) {
  for (size_t i = 0; i < length; ++i) hash = (hash ^ data[i]) * 1099511628211ULL;
  return hash;
}
inline void testGcmStream(const mbedtls_gcm_context* ctx, const unsigned char* iv, size_t ivLength,
                          const unsigned char* in, unsigned char* out, size_t length) {
  uint64_t state = testGcmMix(testGcmMix(1469598103934665603ULL, ctx->key, 32), iv, ivLength);
  for (size_t i = 0; i < length; ++i) {
    state = state * 6364136223846793005ULL + 1442695040888963407ULL;
    out[i] = in[i] ^ static_cast<unsigned char>(state >> 56);
  }
}
inline void testGcmTag(const mbedtls_gcm_context* ctx, const unsigned char* iv, size_t ivLength,
                       const unsigned char* aad, size_t aadLength, const unsigned char* cipher,
                       size_t length, unsigned char* tag, size_t tagLength) {
  uint64_t hash = testGcmMix(1469598103934665603ULL, ctx->key, 32);
  hash = testGcmMix(testGcmMix(testGcmMix(hash, iv, ivLength), aad, aadLength), cipher, length);
  for (size_t i = 0; i < tagLength; ++i) {
    hash = hash * 6364136223846793005ULL + 1442695040888963407ULL;
    tag[i] = static_cast<unsigned char>(hash >> 56);
  }
}
inline int mbedtls_gcm_crypt_and_tag(mbedtls_gcm_context* ctx, int mode, size_t length,
                                     const unsigned char* iv, size_t ivLength,
                                     const unsigned char* aad, size_t aadLength,
                                     const unsigned char* input, unsigned char* output,
                                     size_t tagLength, unsigned char* tag) {
  if (mode != MBEDTLS_GCM_ENCRYPT) return -1;
  testGcmStream(ctx, iv, ivLength, input, output, length);
  testGcmTag(ctx, iv, ivLength, aad, aadLength, output, length, tag, tagLength);
  return 0;
}
inline int mbedtls_gcm_auth_decrypt(mbedtls_gcm_context* ctx, size_t length, const unsigned char* iv,
                                    size_t ivLength, const unsigned char* aad, size_t aadLength,
                                    const unsigned char* tag, size_t tagLength,
                                    const unsigned char* input, unsigned char* output) {
  unsigned char expected[16] = {};
  if (tagLength > sizeof(expected)) return -1;
  testGcmTag(ctx, iv, ivLength, aad, aadLength, input, length, expected, tagLength);
  if (std::memcmp(expected, tag, tagLength) != 0) return MBEDTLS_ERR_GCM_AUTH_FAILED;
  testGcmStream(ctx, iv, ivLength, input, output, length);
  return 0;
}
