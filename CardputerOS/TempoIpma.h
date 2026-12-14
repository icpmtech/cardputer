#pragma once
#include <cstddef>
#include <cstdint>

// Dados abertos do IPMA (api.ipma.pt/open-data, sem chave): locais,
// previsao diaria de 5 dias e avisos. So contas e leitura de texto: nada de
// rede nem de ecra, para os testes no PC.
namespace CardputerOS {
namespace TempoIpma {

struct Local {
  uint32_t id;       // globalIdLocal
  const char* area;  // idAreaAviso (codigo dos avisos)
  const char* nome;  // sem acentos (fonte do ecra)
  float latitude;
  float longitude;
};

extern const Local LOCAIS[];
extern const size_t LOCAL_COUNT;
constexpr size_t LISBOA = 11;  // indice em LOCAIS

// Indice de um globalIdLocal em LOCAIS; LISBOA se nao existir.
size_t indexOf(uint32_t id);

struct Dia {
  char data[11];     // AAAA-MM-DD
  float tMin;
  float tMax;
  int chuva;         // probabilidade de precipitacao, %
  int tipo;          // idWeatherType
  char vento[4];     // N, NE, ...
  int ventoClasse;   // 1 fraco ... 4 muito forte
};

constexpr size_t MAX_DIAS = 5;

// Le "data": [ {...}, ... ] da previsao diaria. Devolve quantos dias leu.
// atualizado (opcional) recebe "dataUpdate" (AAAA-MM-DDTHH:MM:SS).
size_t parsePrevisao(const char* json, Dia* out, size_t capacity, char* atualizado,
                     size_t atualizadoCapacity);

// Texto curto do idWeatherType (tabela weather-type-classe do IPMA).
const char* tipoTexto(int tipo);
// Classe do vento (wind-speed-daily-classe): Fraco, Moderado, Forte, Muito forte.
const char* ventoTexto(int classe);
// Dia da semana abreviado ("Seg") de AAAA-MM-DD; "?" se a data for invalida.
const char* diaSemana(const char* data);

enum class Icone : uint8_t { Sol, PoucasNuvens, Nuvens, Chuva, Trovoada, Nevoeiro, Neve };
Icone icone(int tipo);

struct Aviso {
  char tipo[20];   // Precipitacao, Vento, ...
  char nivel[8];   // yellow, orange, red
  char inicio[17]; // AAAA-MM-DDTHH:MM
  char fim[17];
  char texto[96];
};

constexpr size_t MAX_AVISOS = 6;

// Le o array de avisos aos bocados (o ficheiro tem ~37 KB): cada objeto
// {...} e analisado quando fecha, com um buffer de 320 bytes. Guarda so os
// avisos da area escolhida que nao sao verdes.
class LeitorAvisos {
 public:
  explicit LeitorAvisos(const char* area) : area_(area) {}
  void feed(const char* data, size_t length);
  size_t count() const { return count_; }
  const Aviso& aviso(size_t index) const { return avisos_[index]; }

 private:
  void objeto();
  const char* area_;
  char buffer_[320] = {};
  size_t length_ = 0;
  int depth_ = 0;
  bool inString_ = false;
  bool escape_ = false;
  bool overflow_ = false;
  Aviso avisos_[MAX_AVISOS] = {};
  size_t count_ = 0;
};

// Troca letras acentuadas em UTF-8 (a, e, c com cedilha, ...) pela letra
// base e descarta o resto acima de ASCII. Altera o texto no lugar.
void semAcentos(char* text);

}  // namespace TempoIpma
}  // namespace CardputerOS
