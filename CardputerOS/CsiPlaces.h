#pragma once

#include <cstddef>
#include <cstdint>

#include "CsiSignal.h"

// "Aprender lugares": impressao digital do CSI.
//
// Uma pessoa num sitio fixo deforma o canal Wi-Fi sempre da mesma maneira.
// Gravando durante uns segundos o perfil medio das subportadoras com a
// pessoa num sitio ("sofa", "porta"), o aparelho pode depois reconhecer esse
// sitio comparando o perfil atual com os guardados. Nao mede angulo nem
// distancia: so reconhece sitios que lhe foram ensinados, com este router e
// esta disposicao da sala.
namespace CardputerOS {
namespace CsiPlaces {

constexpr size_t BINS = CsiSignal::Detector::BINS;
constexpr size_t MAX_PLACES = 8;
constexpr size_t NAME_CAPACITY = 15;
constexpr const char* PLACES_PATH = "/csi-lugares.txt";
// Amostras minimas para um lugar valido (cerca de 3 s a 20/s).
constexpr unsigned MIN_SAMPLES = 60;

struct Place {
  char name[NAME_CAPACITY + 1] = {};
  float mean[BINS] = {};
};

// Acumula a media dos perfis enquanto a pessoa esta no sitio.
class Learner {
 public:
  void begin(const char* name);
  void add(const float* profile);
  unsigned samples() const { return samples_; }
  const char* name() const { return place_.name; }
  // Devolve false se houver poucas amostras.
  bool finish(Place& out) const;

 private:
  Place place_;
  double sum_[BINS] = {};
  unsigned samples_ = 0;
};

// Distancia entre perfis (soma das diferencas, a mesma medida do detetor).
float distance(const float* a, const float* b);

struct Match {
  int index = -1;          // lugar mais parecido; -1 = a sala da calibracao
  float confidence = 0;    // 0..1: quanto o melhor se destaca do segundo
  float distances[MAX_PLACES] = {};
};

// Compara o perfil com os lugares e com a sala da calibracao (reference;
// pode ser nullptr). O mais proximo ganha; a confianca e (d2 - d1) / d2.
Match match(const float* profile, const float* reference, const Place* places,
            size_t count);

// Lista em memoria (a mesma rede).
size_t count();
const Place& at(size_t index);
// Acrescenta ou substitui (mesmo nome). False se a lista estiver cheia.
bool add(const Place& place);
void clear();
const Place* all();

// Formato do ficheiro (texto, uma linha por lugar):
//   cardputer-lugares v1 <bssid>
//   nome;v0,v1,...,v50
size_t serialize(const Place* places, size_t count, const char* bssid, char* out,
                 size_t capacity);
// Devolve o numero de lugares; bssidOut recebe a rede do ficheiro.
size_t parse(const char* text, Place* out, size_t capacity, char* bssidOut,
             size_t bssidCapacity);

enum class LoadResult { Ok, NoCard, NoFile, OtherNetwork, Corrupt };
LoadResult load(const char* bssid);
bool save(const char* bssid);
bool forget();

}
}
