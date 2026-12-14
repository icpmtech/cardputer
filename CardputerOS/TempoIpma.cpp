#include "TempoIpma.h"

#include "MarketJson.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace CardputerOS {
namespace TempoIpma {

// De https://api.ipma.pt/open-data/distrits-islands.json: continente por
// ordem alfabetica, depois Madeira e Acores.
const Local LOCAIS[] = {
  {1010500, "AVR", "Aveiro", 40.6413f, -8.6535f},
  {1020500, "BJA", "Beja", 38.0200f, -7.8700f},
  {1030300, "BRG", "Braga", 41.5475f, -8.4227f},
  {1040200, "BGC", "Braganca", 41.8076f, -6.7606f},
  {1050200, "CBO", "Castelo Branco", 39.8217f, -7.4957f},
  {1060300, "CBR", "Coimbra", 40.2081f, -8.4194f},
  {1070500, "EVR", "Evora", 38.5701f, -7.9104f},
  {1080500, "FAR", "Faro", 37.0146f, -7.9331f},
  {1090700, "GDA", "Guarda", 40.5379f, -7.2647f},
  {1030800, "BRG", "Guimaraes", 41.4434f, -8.2938f},
  {1100900, "LRA", "Leiria", 39.7473f, -8.8069f},
  {1110600, "LSB", "Lisboa", 38.7660f, -9.1286f},
  {1080800, "FAR", "Loule", 37.1397f, -8.0202f},
  {1090821, "GDA", "Penhas Douradas", 40.4075f, -7.5665f},
  {1121400, "PTG", "Portalegre", 39.2900f, -7.4200f},
  {1081100, "FAR", "Portimao", 37.1500f, -8.5200f},
  {1131200, "PTO", "Porto", 41.1580f, -8.6294f},
  {1081505, "FAR", "Sagres", 37.0168f, -8.9403f},
  {1141600, "STM", "Santarem", 39.2000f, -8.7400f},
  {1151200, "STB", "Setubal", 38.5246f, -8.8856f},
  {1151300, "STB", "Sines", 37.9560f, -8.8643f},
  {1160900, "VCT", "Viana do Castelo", 41.6952f, -8.8365f},
  {1171400, "VRL", "Vila Real", 41.3053f, -7.7440f},
  {1182300, "VIS", "Viseu", 40.6585f, -7.9120f},
  {2310300, "MCS", "Funchal", 32.6485f, -16.9084f},
  {2320100, "MPS", "Porto Santo", 33.0700f, -16.3400f},
  {3430100, "ACE", "Angra do Heroismo", 38.6700f, -27.2200f},
  {3470100, "ACE", "Horta", 38.5363f, -28.6315f},
  {3460200, "ACE", "Madalena", 38.5325f, -28.5237f},
  {3420300, "AOR", "Ponta Delgada", 37.7415f, -25.6677f},
  {3440100, "ACE", "Santa Cruz da Graciosa", 39.0800f, -28.0000f},
  {3480200, "AOC", "Santa Cruz das Flores", 39.4500f, -31.1300f},
  {3450200, "ACE", "Velas", 38.6842f, -28.2133f},
  {3490100, "AOC", "Vila do Corvo", 39.6700f, -31.1200f},
  {3410100, "AOR", "Vila do Porto", 36.9563f, -25.1409f},
};
const size_t LOCAL_COUNT = sizeof(LOCAIS) / sizeof(LOCAIS[0]);

size_t indexOf(uint32_t id) {
  for (size_t i = 0; i < LOCAL_COUNT; ++i) {
    if (LOCAIS[i].id == id) return i;
  }
  return LISBOA;
}

namespace {

void copy(char* out, size_t capacity, const char* value) {
  std::snprintf(out, capacity, "%s", value);
}

float textNumber(const char* object, const char* key, float fallback) {
  char value[16];
  if (MarketJson::findString(object, key, value, sizeof(value))) {
    return static_cast<float>(std::atof(value));
  }
  double number = 0;
  if (MarketJson::findNumber(object, key, &number)) return static_cast<float>(number);
  return fallback;
}

int intNumber(const char* object, const char* key, int fallback) {
  double number = 0;
  if (MarketJson::findNumber(object, key, &number)) return static_cast<int>(number);
  char value[16];
  if (MarketJson::findString(object, key, value, sizeof(value))) return std::atoi(value);
  return fallback;
}

}  // namespace

size_t parsePrevisao(const char* json, Dia* out, size_t capacity, char* atualizado,
                     size_t atualizadoCapacity) {
  if (!json) return 0;
  if (atualizado && atualizadoCapacity) {
    atualizado[0] = '\0';
    MarketJson::findString(json, "dataUpdate", atualizado, atualizadoCapacity);
  }
  size_t count = 0;
  for (size_t i = 0; i < capacity; ++i) {
    size_t length = 0;
    const char* object = MarketJson::nthObject(json, "data", i, &length);
    if (!object) break;
    // Copia o objeto para um buffer: as procuras por chave nao saem dele.
    char item[400];
    if (length >= sizeof(item)) continue;
    std::memcpy(item, object, length);
    item[length] = '\0';
    Dia& dia = out[count];
    if (!MarketJson::findString(item, "forecastDate", dia.data, sizeof(dia.data))) continue;
    dia.tMin = textNumber(item, "tMin", 0);
    dia.tMax = textNumber(item, "tMax", 0);
    dia.chuva = static_cast<int>(textNumber(item, "precipitaProb", 0) + 0.5f);
    dia.tipo = intNumber(item, "idWeatherType", 0);
    if (!MarketJson::findString(item, "predWindDir", dia.vento, sizeof(dia.vento))) {
      copy(dia.vento, sizeof(dia.vento), "-");
    }
    dia.ventoClasse = intNumber(item, "classWindSpeed", 0);
    ++count;
  }
  return count;
}

const char* tipoTexto(int tipo) {
  switch (tipo) {
    case 0: return "Sem informacao";
    case 1: return "Ceu limpo";
    case 2: return "Pouco nublado";
    case 3: return "Parcialmente nublado";
    case 4: return "Muito nublado";
    case 5: return "Nuvens altas";
    case 6: return "Aguaceiros/chuva";
    case 7: return "Aguaceiros fracos";
    case 8: return "Aguaceiros fortes";
    case 9: return "Chuva/aguaceiros";
    case 10: return "Chuva fraca";
    case 11: return "Chuva forte";
    case 12: return "Periodos de chuva";
    case 13: return "Chuva fraca intermitente";
    case 14: return "Chuva forte intermitente";
    case 15: return "Chuvisco";
    case 16: return "Neblina";
    case 17: return "Nevoeiro ou nuvens baixas";
    case 18: return "Neve";
    case 19: return "Trovoada";
    case 20: return "Aguaceiros e trovoada";
    case 21: return "Granizo";
    case 22: return "Geada";
    case 23: return "Chuva e trovoada";
    case 24: return "Nebulosidade convectiva";
    case 25: return "Periodos muito nublado";
    case 26: return "Nevoeiro";
    case 27: return "Ceu nublado";
    case 28: return "Aguaceiros de neve";
    case 29:
    case 30: return "Chuva e neve";
    default: return "---";
  }
}

const char* ventoTexto(int classe) {
  switch (classe) {
    case 1: return "fraco";
    case 2: return "moderado";
    case 3: return "forte";
    case 4: return "muito forte";
    default: return "---";
  }
}

const char* diaSemana(const char* data) {
  static const char* const NOMES[] = {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sab"};
  int year = 0, month = 0, day = 0;
  if (!data || std::sscanf(data, "%4d-%2d-%2d", &year, &month, &day) != 3 || month < 1 ||
      month > 12 || day < 1 || day > 31) {
    return "?";
  }
  // Algoritmo de Sakamoto (0 = domingo).
  static const int T[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (month < 3) year -= 1;
  const int weekday = (year + year / 4 - year / 100 + year / 400 + T[month - 1] + day) % 7;
  return NOMES[weekday];
}

Icone icone(int tipo) {
  switch (tipo) {
    case 1: return Icone::Sol;
    case 2:
    case 3:
    case 25: return Icone::PoucasNuvens;
    case 4:
    case 5:
    case 24:
    case 27: return Icone::Nuvens;
    case 16:
    case 17:
    case 26: return Icone::Nevoeiro;
    case 18:
    case 21:
    case 22:
    case 28:
    case 29:
    case 30: return Icone::Neve;
    case 19:
    case 20:
    case 23: return Icone::Trovoada;
    case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 13: case 14:
    case 15: return Icone::Chuva;
    default: return Icone::Nuvens;
  }
}

void LeitorAvisos::feed(const char* data, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    const char c = data[i];
    if (depth_ > 0) {
      if (length_ + 1 < sizeof(buffer_)) buffer_[length_++] = c;
      else overflow_ = true;
    }
    if (inString_) {
      if (escape_) escape_ = false;
      else if (c == '\\') escape_ = true;
      else if (c == '"') inString_ = false;
      continue;
    }
    if (c == '"') {
      inString_ = true;
    } else if (c == '{') {
      if (depth_++ == 0) {
        buffer_[0] = '{';
        length_ = 1;
        overflow_ = false;
      }
    } else if (c == '}' && depth_ > 0) {
      if (--depth_ == 0) {
        buffer_[length_] = '\0';
        if (!overflow_) objeto();
        length_ = 0;
      }
    }
  }
}

void LeitorAvisos::objeto() {
  if (count_ >= MAX_AVISOS) return;
  char area[8];
  char nivel[8];
  if (!MarketJson::findString(buffer_, "idAreaAviso", area, sizeof(area))) return;
  if (std::strcmp(area, area_) != 0) return;
  if (!MarketJson::findString(buffer_, "awarenessLevelID", nivel, sizeof(nivel))) return;
  if (std::strcmp(nivel, "green") == 0) return;
  Aviso& aviso = avisos_[count_];
  copy(aviso.nivel, sizeof(aviso.nivel), nivel);
  if (!MarketJson::findString(buffer_, "awarenessTypeName", aviso.tipo, sizeof(aviso.tipo))) {
    copy(aviso.tipo, sizeof(aviso.tipo), "Aviso");
  }
  if (!MarketJson::findString(buffer_, "startTime", aviso.inicio, sizeof(aviso.inicio))) {
    aviso.inicio[0] = '\0';
  }
  if (!MarketJson::findString(buffer_, "endTime", aviso.fim, sizeof(aviso.fim))) aviso.fim[0] = '\0';
  if (!MarketJson::findString(buffer_, "text", aviso.texto, sizeof(aviso.texto))) {
    aviso.texto[0] = '\0';
  }
  semAcentos(aviso.tipo);
  semAcentos(aviso.texto);
  ++count_;
}

void semAcentos(char* text) {
  if (!text) return;
  char* out = text;
  for (const unsigned char* in = reinterpret_cast<const unsigned char*>(text); *in;) {
    if (*in < 0x80) {
      *out++ = static_cast<char>(*in++);
      continue;
    }
    if (*in == 0xC3 && in[1]) {
      const unsigned char c = in[1];
      char base = 0;
      // U+00C0..U+00FF: a seguir ao 0xC3 vem 0x80..0xBF.
      if (c >= 0x80 && c <= 0x85) base = 'A';
      else if (c == 0x87) base = 'C';
      else if (c >= 0x88 && c <= 0x8B) base = 'E';
      else if (c >= 0x8C && c <= 0x8F) base = 'I';
      else if (c == 0x91) base = 'N';
      else if (c >= 0x92 && c <= 0x96) base = 'O';
      else if (c >= 0x99 && c <= 0x9C) base = 'U';
      else if (c >= 0xA0 && c <= 0xA5) base = 'a';
      else if (c == 0xA7) base = 'c';
      else if (c >= 0xA8 && c <= 0xAB) base = 'e';
      else if (c >= 0xAC && c <= 0xAF) base = 'i';
      else if (c == 0xB1) base = 'n';
      else if (c >= 0xB2 && c <= 0xB6) base = 'o';
      else if (c >= 0xB9 && c <= 0xBC) base = 'u';
      if (base) *out++ = base;
      in += 2;
      continue;
    }
    // Outro caracter multibyte: salta-o inteiro.
    ++in;
    while ((*in & 0xC0) == 0x80) ++in;
  }
  *out = '\0';
}

}  // namespace TempoIpma
}  // namespace CardputerOS
