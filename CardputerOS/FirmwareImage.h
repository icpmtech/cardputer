#pragma once
#include <cstddef>
#include <cstdint>

// Leitura de ficheiros .bin de firmware ESP32-S3, sem hardware: serve ao
// instalador (microSD e catalogo) e aos testes no PC.
//
// Dois formatos aparecem no catalogo M5Burner e nas releases do GitHub:
//  - so a app: comeca no cabecalho de imagem (0xE9) com a descricao da app;
//  - imagem completa ("merged"): bootloader em 0x0, tabela de particoes em
//    0x8000 (entradas 0xAA 0x50) e a app na particao factory/ota_0
//    (normalmente 0x10000). So a app e copiada: o bootloader e a tabela de
//    particoes do aparelho ficam como estao.
namespace CardputerOS {
namespace FirmwareImage {

constexpr uint8_t IMAGE_MAGIC = 0xE9;
constexpr uint16_t CHIP_ESP32S3 = 9;
constexpr uint32_t PARTITION_TABLE_OFFSET = 0x8000;
constexpr uint32_t APP_DESC_MAGIC = 0xABCD5432;

enum class Error : uint8_t {
  None,
  Read,        // falha ao ler o ficheiro
  NotImage,    // nao comeca por 0xE9
  NoApp,       // tabela de particoes sem app, ou app fora do ficheiro
  WrongChip,   // imagem para outro chip (ESP32, C3...)
  BadApp,      // cabecalho/segmentos invalidos ou sem descricao da app
  Truncated    // o ficheiro acaba antes do fim da app
};

struct Info {
  bool merged = false;
  uint32_t appOffset = 0;  // onde comeca a app dentro do ficheiro
  uint32_t appLength = 0;  // bytes a gravar (segmentos + checksum + hash)
  char project[33] = {};
  char version[33] = {};
};

// Le `length` bytes a partir de `offset` do ficheiro; devolve false se nao
// conseguir ler todos.
using ReadFn = bool (*)(void* context, uint32_t offset, uint8_t* out, size_t length);

Error inspect(ReadFn read, void* context, uint32_t fileSize, Info& out);
const char* describe(Error error);

}  // namespace FirmwareImage
}  // namespace CardputerOS
