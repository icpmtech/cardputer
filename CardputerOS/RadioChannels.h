#pragma once
#include <cstddef>
#include <cstdint>

// Canais para ouvir na app Sub-GHz (vista Canais): repetidores de
// radioamador de 70 cm em Portugal, PMR446 e os que o utilizador juntar.
// Ficam no microSD em /radio/canais.tsv, uma linha por canal:
//   nome<TAB>frequencia em MHz<TAB>nota
// Linhas vazias ou comecadas por '#' sao comentarios. Sem o ficheiro, a app
// cria-o com a lista base (defaults()).
namespace CardputerOS {
namespace RadioChannels {

constexpr size_t MAX_CHANNELS = 80;
constexpr const char* DIR = "/radio";
constexpr const char* PATH = "/radio/canais.tsv";

struct Channel {
  char name[20];
  uint32_t hz;      // frequencia em Hz (438.2375 MHz = 438237500)
  char note[32];
  int16_t rssi;     // ultimo varrimento, dBm; 0 = nao medido
};

// Le uma linha "nome\tMHz\tnota". false para comentarios e linhas invalidas.
bool parseLine(const char* line, Channel& out);
// Escreve a linha (com '\n'); devolve o comprimento ou 0 se nao couber.
size_t formatLine(const Channel& channel, char* out, size_t capacity);
// "438.6500" (4 casas; 5 se for preciso, como 446.00625).
void formatMhz(uint32_t hz, char* out, size_t capacity);
// MHz em texto ("439.425" ou "439,425") para Hz; 0 se invalido.
uint32_t parseMhz(const char* text);

// Lista base: preenche `out` e devolve quantos (<= capacity).
size_t defaults(Channel* out, size_t capacity);
// Cabecalho do ficheiro (comentarios com a origem dos dados).
const char* fileHeader();

}  // namespace RadioChannels
}  // namespace CardputerOS
