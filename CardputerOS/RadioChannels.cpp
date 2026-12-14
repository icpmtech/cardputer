#include "RadioChannels.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace CardputerOS {
namespace RadioChannels {
namespace {

struct Seed {
  const char* name;
  uint32_t hz;
  const char* note;
};

// Repetidores FM de 70 cm (frequencia de SAIDA, a que se ouve) segundo a
// RepeaterBook, Portugal, 70 cm, consultada em dezembro de 2026. Os dados
// sao mantidos por voluntarios: confirme em https://www.repetidores.rep.pt.
// O tom CTCSS so serve para transmitir; para ouvir nao e preciso.
// Primeiro Porto e Gaia e o Norte, depois o resto do pais.
constexpr Seed SEEDS[] = {
  {"CQ0UPRT Gaia", 439425000, "Monte da Virgem T123.0"},
  {"CQ0URTD Porto", 438700000, "Amarante T123.0"},
  {"CQ0UGMR Guimaraes", 439100000, "Serra da Penha T67.0"},
  {"CQ0UBRG Braga", 438800000, "Sta Marta T67.0"},
  {"CQ0UCVM Braga", 439025000, "Serra da Cabreira T67.0"},
  {"CQ0DBO Chaves", 438400000, "Brunheiro T67.0 FM/DMR"},
  {"CQ0UARS Aveiro", 439100000, "Serra do Arestal T123.0"},
  {"CQ0UMU Viseu", 438975000, "Sta Luzia T114.8"},
  {"CQ0UARC Coimbra", 438775000, "Sta Clara T131.8"},
  {"CQ0UCP Figueira", 438900000, "Serra da Brenha T82.5"},
  {"CQ0UCD Alcanede", 438725000, "Candeeiros T131.8"},
  {"CQ0USR Santarem", 439075000, "T74.4"},
  {"CQ0UP Portalegre", 439275000, "S. Mamede T67.0"},
  {"CQ0UMST Lisboa", 438650000, "Monsanto T74.4"},
  {"CQ0DRLX Lisboa", 438237500, "Areeiro T74.4 FM/C4FM"},
  {"CQ0UEC Odivelas", 438875000, "Amoreira T74.4"},
  {"CQ0USI Sintra", 439125000, "Sta Eufemia T74.4"},
  {"CQ0UMC Loures", 439175000, "Montachique T74.4"},
  {"CQ0URVM Vialonga", 439325000, "T74.4"},
  {"CQ0UREP Almada", 439025000, "Pragal T74.4"},
  {"CQ0UARB Setubal", 439400000, "Arrabida T74.4"},
  {"CQ0USM Faro", 438700000, "S. Miguel T131.8"},
  {"CQ0UMM Olhao", 438925000, "S. Miguel T131.8"},
  {"CQ2UFX Funchal", 438700000, "Pico Alto T67.0"},
  {"CQ1UCM Terceira", 438725000, "Sta Barbara T88.5"},
};
constexpr size_t SEED_COUNT = sizeof(SEEDS) / sizeof(SEEDS[0]);
constexpr size_t PMR_COUNT = 16;  // PMR446: 446,00625 + n x 12,5 kHz

void copy(char* out, size_t capacity, const char* text, size_t length) {
  if (length >= capacity) length = capacity - 1;
  std::memcpy(out, text, length);
  out[length] = '\0';
}
}  // namespace

uint32_t parseMhz(const char* text) {
  if (!text) return 0;
  char buffer[24];
  size_t length = 0;
  while (*text == ' ') ++text;
  for (; *text && length + 1 < sizeof(buffer); ++text) {
    char c = *text == ',' ? '.' : *text;
    if ((c < '0' || c > '9') && c != '.') break;
    buffer[length++] = c;
  }
  buffer[length] = '\0';
  if (length == 0) return 0;
  // Inteiros e decimais a parte: sem erros de virgula flutuante nos Hz.
  const char* dot = std::strchr(buffer, '.');
  const unsigned long whole = std::strtoul(buffer, nullptr, 10);
  if (whole < 100 || whole > 1000) return 0;
  uint32_t hz = static_cast<uint32_t>(whole) * 1000000u;
  if (dot) {
    uint32_t scale = 100000;
    for (const char* p = dot + 1; *p && scale > 0; ++p, scale /= 10) {
      if (*p < '0' || *p > '9') return 0;
      hz += static_cast<uint32_t>(*p - '0') * scale;
    }
  }
  return hz;
}

void formatMhz(uint32_t hz, char* out, size_t capacity) {
  const unsigned long whole = hz / 1000000u;
  const unsigned long fraction = hz % 1000000u;  // Hz
  if (fraction % 100 == 0) {
    std::snprintf(out, capacity, "%lu.%04lu", whole, fraction / 100);
  } else {
    std::snprintf(out, capacity, "%lu.%05lu", whole, fraction / 10);
  }
}

bool parseLine(const char* line, Channel& out) {
  if (!line) return false;
  while (*line == ' ') ++line;
  if (*line == '\0' || *line == '#' || *line == '\r' || *line == '\n') return false;
  const char* tab1 = std::strchr(line, '\t');
  if (!tab1 || tab1 == line) return false;
  const char* tab2 = std::strchr(tab1 + 1, '\t');
  const uint32_t hz = parseMhz(tab1 + 1);
  if (hz == 0) return false;
  copy(out.name, sizeof(out.name), line, static_cast<size_t>(tab1 - line));
  out.hz = hz;
  out.note[0] = '\0';
  if (tab2) {
    size_t length = std::strcspn(tab2 + 1, "\r\n");
    copy(out.note, sizeof(out.note), tab2 + 1, length);
  }
  out.rssi = 0;
  return true;
}

size_t formatLine(const Channel& channel, char* out, size_t capacity) {
  char mhz[16];
  formatMhz(channel.hz, mhz, sizeof(mhz));
  const int length = std::snprintf(out, capacity, "%s\t%s\t%s\n", channel.name, mhz, channel.note);
  if (length <= 0 || static_cast<size_t>(length) >= capacity) return 0;
  return static_cast<size_t>(length);
}

size_t defaults(Channel* out, size_t capacity) {
  size_t count = 0;
  for (size_t i = 0; i < SEED_COUNT && count < capacity; ++i, ++count) {
    Channel& c = out[count];
    copy(c.name, sizeof(c.name), SEEDS[i].name, std::strlen(SEEDS[i].name));
    c.hz = SEEDS[i].hz;
    copy(c.note, sizeof(c.note), SEEDS[i].note, std::strlen(SEEDS[i].note));
    c.rssi = 0;
  }
  for (size_t i = 0; i < PMR_COUNT && count < capacity; ++i, ++count) {
    Channel& c = out[count];
    std::snprintf(c.name, sizeof(c.name), "PMR446 %u", static_cast<unsigned>(i + 1));
    c.hz = 446006250u + static_cast<uint32_t>(i) * 12500u;
    std::snprintf(c.note, sizeof(c.note), "%s", "uso livre, sem licenca");
    c.rssi = 0;
  }
  return count;
}

const char* fileHeader() {
  return "# Canais da app Sub-GHz (vista Canais): nome<TAB>MHz<TAB>nota\n"
         "# Repetidores 70 cm: RepeaterBook Portugal, dez 2026 (saida; o tom\n"
         "# CTCSS so e preciso para transmitir). Confirme em repetidores.rep.pt.\n"
         "# O CC1101 recebe 300-348, 387-464 e 779-928 MHz (nao 2 m nem FM 88-108).\n";
}

}  // namespace RadioChannels
}  // namespace CardputerOS
