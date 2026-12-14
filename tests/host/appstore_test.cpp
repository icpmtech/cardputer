// Testes da app "Apps": leitura de imagens de firmware (FirmwareImage) e do
// catalogo M5Burner em fluxo (AppCatalog). Sem hardware.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../CardputerOS/AppCatalog.cpp"
#include "../../CardputerOS/FirmwareImage.cpp"

using namespace CardputerOS;

namespace {
void put32(std::vector<uint8_t>& image, size_t at, uint32_t value) {
  for (int i = 0; i < 4; ++i) image[at + i] = static_cast<uint8_t>(value >> (8 * i));
}

// App ESP32-S3 com 2 segmentos, descricao "demo" "1.2.3" e SHA-256 anexo.
std::vector<uint8_t> makeApp(uint16_t chip = 9, bool hash = true) {
  std::vector<uint8_t> app(24, 0);
  app[0] = 0xE9;
  app[1] = 2;
  app[12] = static_cast<uint8_t>(chip);
  app[13] = static_cast<uint8_t>(chip >> 8);
  app[23] = hash ? 1 : 0;
  const uint32_t lengths[] = {0x100, 0x30};
  for (uint32_t length : lengths) {
    const size_t at = app.size();
    app.resize(at + 8 + length, 0xA5);
    put32(app, at, 0x3C000020);
    put32(app, at + 4, length);
    if (length == 0x100) {
      std::memset(&app[at + 8], 0, 80);
      put32(app, at + 8, 0xABCD5432);
      std::memcpy(&app[at + 8 + 16], "1.2.3", 5);
      std::memcpy(&app[at + 8 + 48], "demo", 4);
    }
  }
  size_t end = (app.size() + 1 + 15) & ~static_cast<size_t>(15);
  if (hash) end += 32;
  app.resize(end, 0x11);
  return app;
}

std::vector<uint8_t> makeMerged(const std::vector<uint8_t>& app, uint32_t appAt = 0x10000) {
  std::vector<uint8_t> image(appAt, 0xFF);
  image[0] = 0xE9;  // bootloader
  auto entry = [&](size_t index, uint8_t type, uint8_t subtype, uint32_t offset, uint32_t size,
                   const char* label) {
    const size_t at = 0x8000 + index * 32;
    image[at] = 0xAA;
    image[at + 1] = 0x50;
    image[at + 2] = type;
    image[at + 3] = subtype;
    put32(image, at + 4, offset);
    put32(image, at + 8, size);
    std::memset(&image[at + 12], 0, 16);
    std::memcpy(&image[at + 12], label, std::strlen(label));
  };
  entry(0, 1, 2, 0x9000, 0x6000, "nvs");
  entry(1, 0, 0, appAt, 0x4E0000, "factory");
  entry(2, 1, 0x82, 0x4F0000, 0x300000, "spiffs");
  image.insert(image.end(), app.begin(), app.end());
  return image;
}

bool readVector(void* context, uint32_t offset, uint8_t* out, size_t length) {
  auto& data = *static_cast<std::vector<uint8_t>*>(context);
  if (offset + length > data.size()) return false;
  std::memcpy(out, data.data() + offset, length);
  return true;
}

FirmwareImage::Error inspect(std::vector<uint8_t>& data, FirmwareImage::Info& info) {
  return FirmwareImage::inspect(readVector, &data, static_cast<uint32_t>(data.size()), info);
}

void testFirmwareImage() {
  using FirmwareImage::Error;
  FirmwareImage::Info info;

  std::vector<uint8_t> app = makeApp();
  assert(inspect(app, info) == Error::None);
  assert(!info.merged && info.appOffset == 0 && info.appLength == app.size());
  assert(std::strcmp(info.project, "demo") == 0 && std::strcmp(info.version, "1.2.3") == 0);

  std::vector<uint8_t> noHash = makeApp(9, false);
  assert(inspect(noHash, info) == Error::None && info.appLength == noHash.size());

  // Imagem completa: so a app (em 0x10000) e gravada, sem dados a seguir.
  std::vector<uint8_t> merged = makeMerged(app);
  merged.resize(merged.size() + 4096, 0xFF);  // lixo/dados depois da app
  assert(inspect(merged, info) == Error::None);
  assert(info.merged && info.appOffset == 0x10000 && info.appLength == app.size());

  std::vector<uint8_t> otherChip = makeApp(0);  // ESP32 classico
  assert(inspect(otherChip, info) == Error::WrongChip);

  std::vector<uint8_t> truncated = makeApp();
  truncated.resize(truncated.size() - 40);
  assert(inspect(truncated, info) == Error::Truncated);

  std::vector<uint8_t> text(100, 'x');
  assert(inspect(text, info) == Error::NotImage);

  std::vector<uint8_t> badDesc = makeApp();
  put32(badDesc, 24 + 8, 0x12345678);
  assert(inspect(badDesc, info) == Error::BadApp);

  // Tabela de particoes a apontar para fora do ficheiro.
  std::vector<uint8_t> missing = makeMerged(app);
  missing.resize(0x10000);
  assert(inspect(missing, info) == Error::NoApp);
  assert(std::strlen(FirmwareImage::describe(Error::WrongChip)) > 0);
}

const char* CATALOG_JSON =
    "[{\"_id\":\"1\",\"name\":\"Bruce for Cardputer & ADV\",\"description\":\"Linha\\n\\\"aspas\\\" "
    "\\u00e9 longa demais para o buffer de texto do leitor, tem de ser cortada\","
    "\"category\":\"cardputer\",\"tags\":[\"a\",\"b\"],\"author\":\"owner\",\"download\":119181,"
    "\"versions\":[{\"version\":\"1.15\",\"file\":\"aaa.bin\",\"published\":true},"
    "{\"version\":\"1.16.1\",\"published_at\":\"2025\",\"file\":\"e69.bin\",\"published\":true,"
    "\"change_log\":\"{nao [e json]}\"},"
    "{\"version\":\"1.17-beta\",\"file\":\"bbb.bin\",\"published\":false}],"
    "\"odevice\":{\"x\":[1,2,{\"y\":null}]},\"network\":false},"
    "{\"name\":\"Para outro aparelho\",\"category\":\"stickc\",\"author\":\"x\",\"download\":999999,"
    "\"versions\":[{\"version\":\"1\",\"file\":\"zzz.bin\",\"published\":true}]},"
    "{\"name\":\"Doom\",\"category\":\"cardputer\",\"author\":\"romalik\",\"download\":39228,"
    "\"versions\":[{\"version\":\"0.1\",\"file\":\"a60.bin\",\"published\":true}]},"
    "{\"name\":\"Antigo\",\"category\":\"cardputer\",\"author\":\"y\",\"download\":5,"
    "\"versions\":[{\"version\":\"0.1\",\"file\":\"0409file\",\"published\":true}]},"
    "{\"name\":\"Pequeno\",\"category\":\"cardputer\",\"author\":\"z\",\"download\":40000,"
    "\"versions\":[{\"version\":\"2\",\"file\":\"p.bin\",\"published\":true}]}]";

void testCatalog(size_t piece) {
  AppCatalog::Entry entries[2];
  AppCatalog::Reader reader("cardputer", entries, 2);
  const size_t length = std::strlen(CATALOG_JSON);
  for (size_t at = 0; at < length; at += piece) {
    reader.feed(CATALOG_JSON + at, at + piece > length ? length - at : piece);
  }
  assert(!reader.failed());
  assert(reader.seen() == 4);   // 4 da categoria (inclui o "Antigo" sem .bin)
  assert(reader.count() == 2);  // capacidade 2: as mais descarregadas
  assert(std::strcmp(entries[0].name, "Bruce for Cardputer & ADV") == 0);
  assert(std::strcmp(entries[0].author, "owner") == 0);
  assert(std::strcmp(entries[0].version, "1.16.1") == 0);  // ultima publicada
  assert(std::strcmp(entries[0].file, "e69.bin") == 0);
  assert(entries[0].downloads == 119181);
  assert(std::strcmp(entries[1].name, "Pequeno") == 0);   // 40000 > 39228 (Doom)

  char file[40];
  AppCatalog::fileNameFor(entries[0], file, sizeof(file));
  assert(std::strcmp(file, "Bruce_for_Cardputer_ADV.bin") == 0);
}

void testCatalogBroken() {
  AppCatalog::Entry entries[4];
  AppCatalog::Reader reader("cardputer", entries, 4);
  reader.feed("]]", 2);
  assert(reader.failed());
}
}  // namespace

int main() {
  testFirmwareImage();
  testCatalog(1);
  testCatalog(7);
  testCatalog(4096);
  testCatalogBroken();
  std::puts("PASS apps: imagens de firmware (app/completa) e catalogo M5Burner");
  return 0;
}
