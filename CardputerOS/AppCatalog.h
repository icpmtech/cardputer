#pragma once
#include <cstddef>
#include <cstdint>

// Catalogo de firmwares para o Cardputer, lido em fluxo da API publica do
// M5Burner (https://m5burner-api.m5stack.com/api/firmware, ~3 MB em JSON).
// O aparelho nao tem memoria para o ficheiro inteiro: o leitor recebe os
// bytes aos bocados, guarda so os campos que interessam e mantem as
// MAX_ENTRIES apps mais descarregadas da categoria pedida.
//
// Cada entrada do JSON:
//   {"name":..,"category":"cardputer","author":..,"download":123,
//    "versions":[{"version":"1.2","file":"<md5>.bin","published":true,..},..],..}
// A versao usada e a ultima publicada; o ficheiro descarrega-se de
// https://m5burner-cdn.m5stack.com/firmware/<file>.
namespace CardputerOS {
namespace AppCatalog {

constexpr size_t MAX_ENTRIES = 40;

struct Entry {
  char name[36];
  char author[20];
  char version[20];
  char file[44];
  // Imagem da app no M5Burner (".../cover/<cover>"): PNG, JPG, GIF ou WebP.
  char cover[40];
  uint32_t downloads;
};

class Reader {
 public:
  // `out` com espaco para `capacity` entradas (ate MAX_ENTRIES).
  Reader(const char* category, Entry* out, size_t capacity);
  void feed(const char* data, size_t length);
  size_t count() const { return count_; }
  uint32_t seen() const { return seen_; }    // entradas da categoria vistas
  bool failed() const { return failed_; }    // JSON mal formado

 private:
  void character(char c);
  void endString();
  void endScalar();
  void value(const char* text, bool isString);
  void beginEntry();
  void endEntry();

  static constexpr int MAX_DEPTH = 12;
  const char* category_;
  Entry* out_;
  size_t capacity_;
  size_t count_ = 0;
  uint32_t seen_ = 0;
  bool failed_ = false;

  // Estado do analisador.
  int depth_ = 0;
  uint16_t objectMask_ = 0;  // bit d: o contentor na profundidade d e objeto
  bool inString_ = false;
  bool escape_ = false;
  bool expectKey_ = false;
  bool inScalar_ = false;
  uint8_t unicodeSkip_ = 0;
  char key_[16] = {};         // ultima chave lida (truncada)
  char entryKey_[16] = {};    // chave na profundidade 2 que abriu o contentor
  char text_[48] = {};
  size_t textLength_ = 0;

  // Entrada atual.
  Entry entry_ = {};
  char entryCategory_[24] = {};
  char versionName_[20] = {};
  char versionFile_[44] = {};
  bool versionPublished_ = false;
};

// Formata "Bruce_for_Cardputer.bin" a partir do nome (so [A-Za-z0-9_-]).
void fileNameFor(const Entry& entry, char* out, size_t capacity);

}  // namespace AppCatalog
}  // namespace CardputerOS
