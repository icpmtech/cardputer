#include "CsiPlaces.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "DebugLog.h"
#include "SdBus.h"

namespace CardputerOS {
namespace CsiPlaces {
namespace {
Place places[MAX_PLACES];
size_t placeCount = 0;
constexpr size_t FILE_CAPACITY = 64 + MAX_PLACES * (NAME_CAPACITY + 2 + BINS * 10);

void copyName(char* out, const char* name) {
  size_t length = 0;
  for (; name && name[length] && length < NAME_CAPACITY; ++length) {
    const char c = name[length];
    // ';' ',' e mudancas de linha partiriam o formato do ficheiro.
    out[length] = (c == ';' || c == ',' || c == '\n' || c == '\r') ? '_' : c;
  }
  out[length] = '\0';
}
}

void Learner::begin(const char* name) {
  *this = Learner{};
  copyName(place_.name, name);
}

void Learner::add(const float* profile) {
  if (!profile) return;
  for (size_t i = 0; i < BINS; ++i) sum_[i] += profile[i];
  ++samples_;
}

bool Learner::finish(Place& out) const {
  if (samples_ < MIN_SAMPLES || !place_.name[0]) return false;
  out = place_;
  for (size_t i = 0; i < BINS; ++i) {
    out.mean[i] = static_cast<float>(sum_[i] / static_cast<double>(samples_));
  }
  return true;
}

float distance(const float* a, const float* b) {
  float total = 0;
  for (size_t i = 0; i < BINS; ++i) total += std::fabs(a[i] - b[i]);
  return total;
}

Match match(const float* profile, const float* reference, const Place* list,
            size_t count) {
  Match result;
  if (!profile) return result;
  if (count > MAX_PLACES) count = MAX_PLACES;
  float best = reference ? distance(profile, reference) : 1e9f;
  float second = 1e9f;
  for (size_t i = 0; i < count; ++i) {
    const float d = distance(profile, list[i].mean);
    result.distances[i] = d;
    if (d < best) {
      second = best;
      best = d;
      result.index = static_cast<int>(i);
    } else if (d < second) {
      second = d;
    }
  }
  if (second >= 1e8f || second <= 0) {
    // So um candidato: sem termo de comparacao, a confianca e baixa.
    result.confidence = result.index >= 0 ? 0.5f : 0.0f;
  } else {
    float confidence = (second - best) / second;
    if (confidence < 0) confidence = 0;
    if (confidence > 1) confidence = 1;
    result.confidence = confidence;
  }
  return result;
}

size_t count() { return placeCount; }

const Place& at(size_t index) {
  static const Place empty;
  return index < placeCount ? places[index] : empty;
}

const Place* all() { return places; }

bool add(const Place& place) {
  for (size_t i = 0; i < placeCount; ++i) {
    if (std::strcmp(places[i].name, place.name) == 0) {
      places[i] = place;
      return true;
    }
  }
  if (placeCount >= MAX_PLACES) return false;
  places[placeCount++] = place;
  return true;
}

void clear() {
  for (Place& place : places) place = Place{};
  placeCount = 0;
}

size_t serialize(const Place* list, size_t count, const char* bssid, char* out,
                 size_t capacity) {
  if (!out || capacity == 0) return 0;
  size_t used = 0;
  auto advance = [&](int n) {
    if (n > 0) used += static_cast<size_t>(n) < capacity - used ? static_cast<size_t>(n)
                                                                 : capacity - used - 1;
  };
  advance(std::snprintf(out, capacity, "cardputer-lugares v1 %s\n",
                        bssid && bssid[0] ? bssid : "-"));
  for (size_t i = 0; i < count && i < MAX_PLACES; ++i) {
    advance(std::snprintf(out + used, capacity - used, "%s;", list[i].name));
    for (size_t bin = 0; bin < BINS; ++bin) {
      advance(std::snprintf(out + used, capacity - used, bin + 1 < BINS ? "%.6f," : "%.6f\n",
                            static_cast<double>(list[i].mean[bin])));
    }
  }
  return used;
}

size_t parse(const char* text, Place* out, size_t capacity, char* bssidOut,
             size_t bssidCapacity) {
  if (bssidOut && bssidCapacity) bssidOut[0] = '\0';
  if (!text) return 0;
  static const char HEADER[] = "cardputer-lugares v1 ";
  if (std::strncmp(text, HEADER, sizeof(HEADER) - 1) != 0) return 0;
  const char* cursor = text + sizeof(HEADER) - 1;
  const char* lineEnd = std::strchr(cursor, '\n');
  if (!lineEnd) return 0;
  if (bssidOut && bssidCapacity) {
    size_t length = static_cast<size_t>(lineEnd - cursor);
    if (length >= bssidCapacity) length = bssidCapacity - 1;
    std::memcpy(bssidOut, cursor, length);
    bssidOut[length] = '\0';
    if (length && bssidOut[length - 1] == '\r') bssidOut[length - 1] = '\0';
  }
  cursor = lineEnd + 1;
  size_t parsed = 0;
  while (*cursor && parsed < capacity) {
    const char* end = std::strchr(cursor, '\n');
    if (!end) end = cursor + std::strlen(cursor);
    const char* separator = static_cast<const char*>(
      std::memchr(cursor, ';', static_cast<size_t>(end - cursor)));
    if (separator && separator > cursor) {
      Place place;
      char name[NAME_CAPACITY + 1] = {};
      size_t nameLength = static_cast<size_t>(separator - cursor);
      if (nameLength > NAME_CAPACITY) nameLength = NAME_CAPACITY;
      std::memcpy(name, cursor, nameLength);
      copyName(place.name, name);
      const char* value = separator + 1;
      size_t bin = 0;
      while (bin < BINS && value < end) {
        char* next = nullptr;
        const float number = std::strtof(value, &next);
        if (next == value) break;
        place.mean[bin++] = number;
        value = next;
        if (value < end && *value == ',') ++value;
      }
      if (bin == BINS) out[parsed++] = place;
    }
    cursor = *end ? end + 1 : end;
  }
  return parsed;
}

namespace {
// Buffers de leitura/gravacao so durante load/save (~6 KB): fora disso a RAM
// fica livre para o Wi-Fi e o HTTPS.
template <typename T>
struct HeapArray {
  explicit HeapArray(size_t count) : data(static_cast<T*>(std::calloc(count, sizeof(T)))) {}
  ~HeapArray() { std::free(data); }
  HeapArray(const HeapArray&) = delete;
  HeapArray& operator=(const HeapArray&) = delete;
  T* data;
};
}  // namespace

LoadResult load(const char* bssid) {
  clear();
  if (!SdBus::mount()) return LoadResult::NoCard;
  if (!SD.exists(PLACES_PATH)) return LoadResult::NoFile;
  File file = SD.open(PLACES_PATH, FILE_READ);
  if (!file || file.isDirectory()) return LoadResult::Corrupt;
  HeapArray<char> buffer(FILE_CAPACITY);
  HeapArray<Place> loadedBuffer(MAX_PLACES);
  if (!buffer.data || !loadedBuffer.data) {
    file.close();
    CPOS_LOGW("csi", "sem memoria para ler os lugares");
    return LoadResult::Corrupt;
  }
  char* text = buffer.data;
  Place* loaded = loadedBuffer.data;
  size_t length = 0;
  while (length + 1 < FILE_CAPACITY && file.available()) {
    const int character = file.read();
    if (character < 0) break;
    text[length++] = static_cast<char>(character);
  }
  file.close();
  text[length] = '\0';
  char fileBssid[24];
  const size_t parsed = parse(text, loaded, MAX_PLACES, fileBssid, sizeof(fileBssid));
  if (std::strncmp(text, "cardputer-lugares v1 ", 21) != 0) return LoadResult::Corrupt;
  if (bssid && bssid[0] && std::strcmp(fileBssid, bssid) != 0) {
    CPOS_LOGW("csi", "lugares de outra rede (%s) ignorados", fileBssid);
    return LoadResult::OtherNetwork;
  }
  for (size_t i = 0; i < parsed; ++i) places[i] = loaded[i];
  placeCount = parsed;
  CPOS_LOGI("csi", "%u lugares carregados", static_cast<unsigned>(placeCount));
  return LoadResult::Ok;
}

bool save(const char* bssid) {
  if (!SdBus::mount()) {
    CPOS_LOGW("csi", "microSD indisponivel: lugares so em memoria");
    return false;
  }
  HeapArray<char> buffer(FILE_CAPACITY);
  if (!buffer.data) {
    CPOS_LOGW("csi", "sem memoria para gravar os lugares");
    return false;
  }
  char* text = buffer.data;
  const size_t length = serialize(places, placeCount, bssid, text, FILE_CAPACITY);
  File file = SD.open(PLACES_PATH, FILE_WRITE);
  if (!file || file.isDirectory()) {
    CPOS_LOGE("csi", "nao foi possivel gravar %s", PLACES_PATH);
    return false;
  }
  const size_t written = file.write(reinterpret_cast<const uint8_t*>(text), length);
  file.flush();
  const bool writeError = file.getWriteError() != 0;
  file.close();
  if (written != length || writeError) {
    CPOS_LOGE("csi", "escrita incompleta em %s", PLACES_PATH);
    return false;
  }
  return true;
}

bool forget() {
  clear();
  if (!SdBus::mount()) return false;
  if (SD.exists(PLACES_PATH)) return SD.remove(PLACES_PATH);
  return true;
}

}
}
