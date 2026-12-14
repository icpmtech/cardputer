#include <cassert>
#include <cstring>
#include <string>
#include <SD.h>

#include "../../CardputerOS/CsiSignal.cpp"
#include "../../CardputerOS/CsiPlaces.cpp"

using namespace CardputerOS::CsiPlaces;

// Perfil normalizado (soma 1) com um "relevo" num grupo de subportadoras,
// como uma pessoa parada num sitio da sala.
void makeProfile(float* out, size_t bumpStart, float bump) {
  float sum = 0;
  for (size_t i = 0; i < BINS; ++i) {
    out[i] = 1.0f + ((i >= bumpStart && i < bumpStart + 8) ? bump : 0.0f);
    sum += out[i];
  }
  for (size_t i = 0; i < BINS; ++i) out[i] /= sum;
}

int main() {
  float empty[BINS], sofa[BINS], door[BINS], nearSofa[BINS];
  makeProfile(empty, 0, 0.0f);
  makeProfile(sofa, 5, 0.6f);
  makeProfile(door, 30, 0.6f);
  makeProfile(nearSofa, 5, 0.5f);

  // Aprender: poucas amostras nao chegam.
  Learner learner;
  learner.begin("so;fa");
  Place place;
  for (unsigned i = 0; i < MIN_SAMPLES - 1; ++i) learner.add(sofa);
  assert(!learner.finish(place));
  learner.add(sofa);
  assert(learner.finish(place));
  assert(std::strcmp(place.name, "so_fa") == 0);  // ';' partiria o ficheiro
  assert(distance(place.mean, sofa) < 1e-5f);

  clear();
  Place sofaPlace = place;
  std::strcpy(sofaPlace.name, "sofa");
  Place doorPlace;
  std::strcpy(doorPlace.name, "porta");
  std::memcpy(doorPlace.mean, door, sizeof(door));
  assert(add(sofaPlace) && add(doorPlace) && count() == 2);
  // Mesmo nome substitui.
  assert(add(doorPlace) && count() == 2);

  // Reconhecer: perfil parecido com o sofa ganha com confianca.
  Match result = match(nearSofa, empty, all(), count());
  assert(result.index == 0);
  assert(result.confidence > 0.3f);
  result = match(door, empty, all(), count());
  assert(result.index == 1 && result.confidence > 0.9f);
  // Sala vazia: ganha a referencia da calibracao.
  result = match(empty, empty, all(), count());
  assert(result.index == -1);

  // Ficheiro: ida e volta, com a rede.
  static char text[8192];
  const size_t length = serialize(all(), count(), "02:11:22:33:44:55", text, sizeof(text));
  assert(length > 0 && std::strncmp(text, "cardputer-lugares v1 02:11:22:33:44:55\n", 39) == 0);
  Place parsed[MAX_PLACES];
  char bssid[24];
  assert(parse(text, parsed, MAX_PLACES, bssid, sizeof(bssid)) == 2);
  assert(std::strcmp(bssid, "02:11:22:33:44:55") == 0);
  assert(std::strcmp(parsed[1].name, "porta") == 0);
  assert(distance(parsed[1].mean, door) < 1e-4f);
  assert(parse("lixo", parsed, MAX_PLACES, bssid, sizeof(bssid)) == 0);

  // microSD: grava, recarrega, recusa outro router, apaga.
  SD.present = true;
  assert(save("02:11:22:33:44:55"));
  clear();
  assert(load("02:11:22:33:44:55") == LoadResult::Ok && count() == 2);
  assert(load("aa:bb:cc:dd:ee:ff") == LoadResult::OtherNetwork && count() == 0);
  assert(load("02:11:22:33:44:55") == LoadResult::Ok && count() == 2);
  assert(forget() && count() == 0);
  assert(load("02:11:22:33:44:55") == LoadResult::NoFile);

  // Maximo de lugares.
  for (size_t i = 0; i < MAX_PLACES; ++i) {
    Place extra;
    std::snprintf(extra.name, sizeof(extra.name), "l%u", static_cast<unsigned>(i));
    assert(add(extra));
  }
  Place overflow;
  std::strcpy(overflow.name, "a-mais");
  assert(!add(overflow));
  return 0;
}
