#include "SabemosFeed.h"
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace CardputerOS {
namespace Sabemos {
namespace {
char* feedCodepoint(uint32_t codepoint) {
  static char character[4];
  character[0] = '\0';
  if (codepoint >= ' ' && codepoint <= '~') {
    character[0] = static_cast<char>(codepoint);
  } else if ((codepoint >= 0x00C0 && codepoint <= 0x00C5) ||
             (codepoint >= 0x00E0 && codepoint <= 0x00E5)) {
    character[0] = codepoint < 0x00D0 ? 'A' : 'a';
  } else if (codepoint == 0x00C7 || codepoint == 0x00E7) {
    character[0] = codepoint == 0x00C7 ? 'C' : 'c';
  } else if ((codepoint >= 0x00C8 && codepoint <= 0x00CB) ||
             (codepoint >= 0x00E8 && codepoint <= 0x00EB)) {
    character[0] = codepoint < 0x00D0 ? 'E' : 'e';
  } else if ((codepoint >= 0x00CC && codepoint <= 0x00CF) ||
             (codepoint >= 0x00EC && codepoint <= 0x00EF)) {
    character[0] = codepoint < 0x00D0 ? 'I' : 'i';
  } else if (codepoint == 0x00D1 || codepoint == 0x00F1) {
    character[0] = codepoint == 0x00D1 ? 'N' : 'n';
  } else if ((codepoint >= 0x00D2 && codepoint <= 0x00D6) ||
             (codepoint >= 0x00F2 && codepoint <= 0x00F6)) {
    character[0] = codepoint < 0x00E0 ? 'O' : 'o';
  } else if ((codepoint >= 0x00D9 && codepoint <= 0x00DC) ||
             (codepoint >= 0x00F9 && codepoint <= 0x00FC)) {
    character[0] = codepoint < 0x00E0 ? 'U' : 'u';
  } else if (codepoint == 0x00DD || codepoint == 0x00FD ||
             codepoint == 0x00FF) {
    character[0] = codepoint == 0x00DD ? 'Y' : 'y';
  } else if (codepoint == 0x2018 || codepoint == 0x2019 ||
             codepoint == 0x201A || codepoint == 0x2032) {
    character[0] = '\'';
  } else if (codepoint == 0x201C || codepoint == 0x201D ||
             codepoint == 0x201E || codepoint == 0x2033) {
    character[0] = '"';
  } else if (codepoint == 0x2013 || codepoint == 0x2014 ||
             codepoint == 0x2212) {
    character[0] = '-';
  } else if (codepoint == 0x2026) {
    character[0] = '.';
    character[1] = '.';
    character[2] = '.';
  } else if (codepoint == 0x20AC) {
    character[0] = 'E';
    character[1] = 'U';
    character[2] = 'R';
  } else {
    character[0] = ' ';
  }
  return character;
}

bool decodeFeedEntity(const char* text, size_t length, size_t& consumed,
                      char* output) {
  consumed = 0;
  const struct Entity {
    const char* encoded;
    const char* decoded;
  } entities[] = {
    {"&amp;", "&"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&#39;", "'"},
    {"&lt;", "<"}, {"&gt;", ">"}, {"&nbsp;", " "}, {"&ndash;", "-"},
    {"&mdash;", "-"}, {"&hellip;", "..."}, {"&agrave;", "a"},
    {"&aacute;", "a"}, {"&acirc;", "a"}, {"&atilde;", "a"},
    {"&auml;", "a"}, {"&ccedil;", "c"}, {"&egrave;", "e"},
    {"&eacute;", "e"}, {"&ecirc;", "e"}, {"&euml;", "e"},
    {"&igrave;", "i"}, {"&iacute;", "i"}, {"&icirc;", "i"},
    {"&iuml;", "i"}, {"&ntilde;", "n"}, {"&ograve;", "o"},
    {"&oacute;", "o"}, {"&ocirc;", "o"}, {"&otilde;", "o"},
    {"&ouml;", "o"}, {"&ugrave;", "u"}, {"&uacute;", "u"},
    {"&ucirc;", "u"}, {"&uuml;", "u"}, {"&Agrave;", "A"},
    {"&Aacute;", "A"}, {"&Acirc;", "A"}, {"&Atilde;", "A"},
    {"&Ccedil;", "C"}, {"&Egrave;", "E"}, {"&Eacute;", "E"},
    {"&Ecirc;", "E"}, {"&Iacute;", "I"}, {"&Oacute;", "O"},
    {"&Ocirc;", "O"}, {"&Otilde;", "O"}, {"&Uacute;", "U"},
  };
  for (const Entity& entity : entities) {
    const size_t size = std::strlen(entity.encoded);
    if (length >= size && std::memcmp(text, entity.encoded, size) == 0) {
      std::strcpy(output, entity.decoded);
      consumed = size;
      return true;
    }
  }

  if (length < 4 || text[0] != '&' || text[1] != '#') return false;
  size_t end = 2;
  bool hexadecimal = false;
  if (end < length && (text[end] == 'x' || text[end] == 'X')) {
    hexadecimal = true;
    ++end;
  }
  const size_t digits = end;
  uint32_t codepoint = 0;
  while (end < length && text[end] != ';') {
    const char c = text[end];
    unsigned digit;
    if (c >= '0' && c <= '9') digit = c - '0';
    else if (hexadecimal && c >= 'a' && c <= 'f') digit = c - 'a' + 10;
    else if (hexadecimal && c >= 'A' && c <= 'F') digit = c - 'A' + 10;
    else return false;
    const uint32_t base = hexadecimal ? 16 : 10;
    if (codepoint > (0x10FFFF - digit) / base) return false;
    codepoint = codepoint * base + digit;
    ++end;
  }
  if (end == digits || end >= length || text[end] != ';') return false;
  std::strcpy(output, feedCodepoint(codepoint));
  consumed = end + 1;
  return true;
}

void copyFeedText(const char* source, size_t length, char* destination,
                  size_t capacity) {
  size_t written = 0;
  for (size_t i = 0; i < length && written + 1 < capacity;) {
    char mapped[4] = {};
    size_t consumed = 1;
    const unsigned char first = static_cast<unsigned char>(source[i]);
    if (first == '&' &&
        decodeFeedEntity(source + i, length - i, consumed, mapped)) {
      i += consumed;
    } else if (first < 0x80) {
      mapped[0] = first >= 32 && first <= 126 ? static_cast<char>(first) : ' ';
      ++i;
    } else {
      uint32_t codepoint = 0;
      if ((first & 0xE0) == 0xC0 && i + 1 < length) {
        codepoint = ((first & 0x1F) << 6) |
                    (static_cast<unsigned char>(source[i + 1]) & 0x3F);
        consumed = 2;
      } else if ((first & 0xF0) == 0xE0 && i + 2 < length) {
        codepoint = ((first & 0x0F) << 12) |
                    ((static_cast<unsigned char>(source[i + 1]) & 0x3F) << 6) |
                    (static_cast<unsigned char>(source[i + 2]) & 0x3F);
        consumed = 3;
      } else {
        codepoint = ' ';
      }
      std::strcpy(mapped, feedCodepoint(codepoint));
      i += consumed;
    }

    for (size_t j = 0; mapped[j] && written + 1 < capacity; ++j) {
      if (mapped[j] == ' ' && (written == 0 || destination[written - 1] == ' ')) {
        continue;
      }
      destination[written++] = mapped[j];
    }
  }
  while (written && destination[written - 1] == ' ') --written;
  destination[written] = '\0';
}

bool extractFeedTag(const char* start, const char* end, const char* tag,
                    char* destination, size_t capacity) {
  char opening[32];
  char closing[36];
  std::snprintf(opening, sizeof(opening), "<%s>", tag);
  std::snprintf(closing, sizeof(closing), "</%s>", tag);
  const char* content = std::strstr(start, opening);
  if (!content || content >= end) return false;
  content += std::strlen(opening);
  const char* contentEnd = std::strstr(content, closing);
  if (!contentEnd || contentEnd > end) return false;
  // CDATA (<title><![CDATA[texto]]></title>, usado pelo BBC): tira o envelope.
  static const char cdataOpen[] = "<![CDATA[";
  const size_t cdataOpenLength = sizeof(cdataOpen) - 1;
  if (static_cast<size_t>(contentEnd - content) >= cdataOpenLength &&
      std::strncmp(content, cdataOpen, cdataOpenLength) == 0) {
    content += cdataOpenLength;
    const char* cdataClose = std::strstr(content, "]]>");
    if (cdataClose && cdataClose <= contentEnd) contentEnd = cdataClose;
  }
  copyFeedText(content, static_cast<size_t>(contentEnd - content), destination,
               capacity);
  return true;
}

// Valor de um atributo (name="valor") no elemento que comeca em start e acaba
// antes de end. false se nao existir ou se nao couber.
bool extractAttribute(const char* start, const char* end, const char* name,
                      char* destination, size_t capacity) {
  char key[24];
  std::snprintf(key, sizeof(key), " %s=\"", name);
  const char* value = std::strstr(start, key);
  if (!value || value >= end) return false;
  value += std::strlen(key);
  const char* close = std::strchr(value, '"');
  if (!close || close > end) return false;
  const size_t length = static_cast<size_t>(close - value);
  if (length == 0 || length >= capacity) return false;
  std::memcpy(destination, value, length);
  destination[length] = '\0';
  return true;
}

// URL de imagem do item: media:thumbnail, media:content (se for imagem) ou
// enclosure (se for imagem). Ignora video e audio.
bool extractImage(const char* start, const char* end, char* destination,
                  size_t capacity) {
  const char* tags[] = {"<media:thumbnail", "<media:content", "<enclosure"};
  for (size_t t = 0; t < 3; ++t) {
    const char* element = start;
    while ((element = std::strstr(element, tags[t])) != nullptr && element < end) {
      const char* elementEnd = std::strchr(element, '>');
      if (!elementEnd || elementEnd > end) break;
      char type[32] = {};
      const bool hasType = extractAttribute(element, elementEnd, "type", type, sizeof(type));
      const bool isImage = hasType && std::strncmp(type, "image/", 6) == 0;
      // Thumbnails sao imagens por definicao; os outros tem de declarar image/.
      const bool accepted = t == 0 ? (!hasType || isImage) : isImage;
      if (accepted && extractAttribute(element, elementEnd, "url", destination, capacity)) {
        return true;
      }
      element = elementEnd;
    }
  }
  return false;
}
}
// Quebra o texto por palavras em linhas de ate 39 caracteres (ecra de 240 px
// com letra de 6 px). Devolve o numero de linhas usadas (no maximo capacity).
int wrapSabemosText(const char* text, char lines[][40], int capacity) {
  if (!text || !text[0] || capacity <= 0) return 0;
  int lineCount = 1;
  int column = 0;
  lines[0][0] = '\0';
  const char* cursor = text;
  while (*cursor && lineCount <= capacity) {
    while (*cursor == ' ') ++cursor;
    if (!*cursor) break;
    const char* word = cursor;
    while (*cursor && *cursor != ' ') ++cursor;
    const int wordLength = static_cast<int>(cursor - word);
    if (wordLength > 39) {
      for (int i = 0; i < wordLength; ++i) {
        if (column == 39) {
          ++lineCount;
          if (lineCount > capacity) return capacity;
          column = 0;
          lines[lineCount - 1][0] = '\0';
        }
        lines[lineCount - 1][column++] = word[i];
        lines[lineCount - 1][column] = '\0';
      }
      continue;
    }
    const int required = wordLength + (column ? 1 : 0);
    if (column && column + required > 39) {
      ++lineCount;
      if (lineCount > capacity) return capacity;
      column = 0;
      lines[lineCount - 1][0] = '\0';
    }
    if (column) lines[lineCount - 1][column++] = ' ';
    for (int i = 0; i < wordLength; ++i) {
      lines[lineCount - 1][column++] = word[i];
    }
    lines[lineCount - 1][column] = '\0';
  }
  return lineCount > capacity ? capacity : lineCount;
}

size_t parseSabemosRss(const char* xml, SabemosItem* items, size_t capacity) {
  if (!xml || !items || capacity == 0) return 0;
  size_t count = 0;
  const char* item = xml;
  while (count < capacity && (item = std::strstr(item, "<item>")) != nullptr) {
    const char* end = std::strstr(item, "</item>");
    if (!end) break;
    SabemosItem parsed = {};
    const bool hasTitle = extractFeedTag(item, end, "title", parsed.title,
                                         sizeof(parsed.title));
    if (hasTitle && parsed.title[0]) {
      extractFeedTag(item, end, "description", parsed.description,
                     sizeof(parsed.description));
      extractFeedTag(item, end, "category", parsed.category,
                     sizeof(parsed.category));
      extractFeedTag(item, end, "dc:creator", parsed.author,
                     sizeof(parsed.author));
      extractImage(item, end, parsed.image, sizeof(parsed.image));
      items[count++] = parsed;
    }
    item = end + std::strlen("</item>");
  }
  return count;
}
}
}
