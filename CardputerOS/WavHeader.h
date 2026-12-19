#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

// Leitura do cabecalho de um WAV PCM (RIFF/WAVE): so aceita 16 bits, mono.
// Funcao pura (sem Arduino), para testar no PC. 'buf' tem os primeiros 'len' bytes do ficheiro.
namespace CardputerOS {
namespace WavHeader {

struct Info {
  uint32_t sampleRate;  // Hz
  uint32_t dataOffset;  // onde comecam as amostras no ficheiro
  uint32_t dataSize;    // bytes de amostras declarados no cabecalho
};

inline uint32_t le32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

inline uint16_t le16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

// true se o cabecalho e um WAV PCM 16 bits mono com o bloco 'data' dentro de 'len' bytes.
inline bool parse(const uint8_t* buf, size_t len, Info& out) {
  if (len < 12 || std::memcmp(buf, "RIFF", 4) != 0 || std::memcmp(buf + 8, "WAVE", 4) != 0) return false;
  bool formatoLido = false;
  size_t pos = 12;
  while (pos + 8 <= len) {
    const uint8_t* cabecalho = buf + pos;
    const uint32_t tamanho = le32(cabecalho + 4);
    if (std::memcmp(cabecalho, "fmt ", 4) == 0) {
      if (pos + 8 + 16 > len) return false;
      const uint8_t* fmt = cabecalho + 8;
      const uint16_t formato = le16(fmt);
      const uint16_t canais = le16(fmt + 2);
      out.sampleRate = le32(fmt + 4);
      const uint16_t bits = le16(fmt + 14);
      if ((formato != 1) || canais != 1 || bits != 16 || out.sampleRate == 0) return false;
      formatoLido = true;
    } else if (std::memcmp(cabecalho, "data", 4) == 0) {
      if (!formatoLido) return false;
      out.dataOffset = static_cast<uint32_t>(pos + 8);
      out.dataSize = tamanho;
      return true;
    }
    pos += 8 + static_cast<size_t>(tamanho) + (tamanho & 1);  // blocos com tamanho impar tem 1 byte de preenchimento
  }
  return false;
}

}  // namespace WavHeader
}  // namespace CardputerOS
