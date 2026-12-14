#include "FirmwareImage.h"
#include <cstring>

namespace CardputerOS {
namespace FirmwareImage {
namespace {
constexpr size_t HEADER_SIZE = 24;       // esp_image_header_t
constexpr size_t SEGMENT_HEADER = 8;     // esp_image_segment_header_t
constexpr size_t PARTITION_ENTRY = 32;   // esp_partition_info_t
constexpr size_t MAX_PARTITIONS = 95;    // 0xC00 bytes de tabela
constexpr uint8_t MAX_SEGMENTS = 16;

uint32_t le32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

void copyText(char* out, size_t capacity, const uint8_t* in, size_t length) {
  size_t n = 0;
  while (n < length && n + 1 < capacity && in[n]) {
    const char c = static_cast<char>(in[n]);
    out[n] = (c >= 32 && c < 127) ? c : '?';
    ++n;
  }
  out[n] = '\0';
}

// Procura a primeira particao de app (factory ou ota_N) na tabela.
Error findApp(ReadFn read, void* context, uint32_t fileSize, uint32_t& offset) {
  uint8_t entry[PARTITION_ENTRY];
  uint32_t best = 0;
  bool found = false;
  for (size_t i = 0; i < MAX_PARTITIONS; ++i) {
    const uint32_t at = PARTITION_TABLE_OFFSET + static_cast<uint32_t>(i * PARTITION_ENTRY);
    if (at + PARTITION_ENTRY > fileSize) break;
    if (!read(context, at, entry, sizeof(entry))) return Error::Read;
    if (entry[0] != 0xAA || entry[1] != 0x50) break;  // fim (0xEB 0xEB = MD5, ou 0xFF)
    const uint8_t type = entry[2];
    const uint32_t partitionOffset = le32(entry + 4);
    if (type == 0x00 && (!found || partitionOffset < best)) {
      best = partitionOffset;
      found = true;
    }
  }
  if (!found || best >= fileSize) return Error::NoApp;
  offset = best;
  return Error::None;
}
}  // namespace

Error inspect(ReadFn read, void* context, uint32_t fileSize, Info& out) {
  out = Info{};
  if (fileSize < HEADER_SIZE) return Error::NotImage;
  uint8_t header[HEADER_SIZE];
  if (!read(context, 0, header, sizeof(header))) return Error::Read;
  if (header[0] != IMAGE_MAGIC) return Error::NotImage;

  // Imagem completa: ha uma tabela de particoes em 0x8000.
  if (fileSize > PARTITION_TABLE_OFFSET + PARTITION_ENTRY) {
    uint8_t magic[2];
    if (!read(context, PARTITION_TABLE_OFFSET, magic, sizeof(magic))) return Error::Read;
    if (magic[0] == 0xAA && magic[1] == 0x50) {
      const Error error = findApp(read, context, fileSize, out.appOffset);
      if (error != Error::None) return error;
      out.merged = true;
      if (out.appOffset + HEADER_SIZE > fileSize) return Error::Truncated;
      if (!read(context, out.appOffset, header, sizeof(header))) return Error::Read;
      if (header[0] != IMAGE_MAGIC) return Error::BadApp;
    }
  }

  const uint8_t segments = header[1];
  const uint16_t chip = static_cast<uint16_t>(header[12] | (header[13] << 8));
  const bool hashAppended = header[23] == 1;
  if (chip != CHIP_ESP32S3) return Error::WrongChip;
  if (segments == 0 || segments > MAX_SEGMENTS) return Error::BadApp;

  uint32_t position = HEADER_SIZE;  // relativo ao inicio da app
  for (uint8_t s = 0; s < segments; ++s) {
    uint8_t segment[SEGMENT_HEADER];
    if (out.appOffset + position + SEGMENT_HEADER > fileSize) return Error::Truncated;
    if (!read(context, out.appOffset + position, segment, sizeof(segment))) return Error::Read;
    const uint32_t length = le32(segment + 4);
    if (length > 0x800000) return Error::BadApp;
    if (s == 0) {
      // A descricao da app (esp_app_desc_t) abre o primeiro segmento.
      uint8_t desc[80];
      if (length < sizeof(desc)) return Error::BadApp;
      if (!read(context, out.appOffset + position + SEGMENT_HEADER, desc, sizeof(desc))) {
        return Error::Read;
      }
      if (le32(desc) != APP_DESC_MAGIC) return Error::BadApp;
      copyText(out.version, sizeof(out.version), desc + 16, 32);
      copyText(out.project, sizeof(out.project), desc + 48, 32);
    }
    position += SEGMENT_HEADER + length;
  }
  // Checksum de 1 byte, alinhado a 16, e o SHA-256 opcional.
  position = (position + 1 + 15) & ~static_cast<uint32_t>(15);
  if (hashAppended) position += 32;
  if (out.appOffset + position > fileSize) return Error::Truncated;
  out.appLength = position;
  return Error::None;
}

const char* describe(Error error) {
  switch (error) {
    case Error::None: return "";
    case Error::Read: return "Falha ao ler o ficheiro.";
    case Error::NotImage: return "Nao e um firmware ESP32.";
    case Error::NoApp: return "Imagem sem particao de app.";
    case Error::WrongChip: return "Firmware para outro chip.";
    case Error::BadApp: return "App ESP32-S3 invalida.";
    case Error::Truncated: return "Ficheiro incompleto.";
  }
  return "Erro desconhecido.";
}

}  // namespace FirmwareImage
}  // namespace CardputerOS
