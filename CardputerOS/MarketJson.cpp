#include "MarketJson.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace CardputerOS {
namespace MarketJson {
namespace {

const char* locate(const char* json, const char* key) {
  if (!json || !key) return nullptr;
  char needle[48];
  const int written = std::snprintf(needle, sizeof(needle), "\"%s\":", key);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(needle)) return nullptr;
  const char* at = std::strstr(json, needle);
  if (!at) return nullptr;
  return at + written;
}

const char* skipSpace(const char* text) {
  while (text && (*text == ' ' || *text == '\t' || *text == '\n' || *text == '\r')) ++text;
  return text;
}

}

bool findNumber(const char* json, const char* key, double* out) {
  const char* value = skipSpace(locate(json, key));
  if (!value || !out) return false;
  if (std::strncmp(value, "null", 4) == 0) return false;
  char* end = nullptr;
  const double parsed = std::strtod(value, &end);
  if (end == value) return false;
  *out = parsed;
  return true;
}

bool findBool(const char* json, const char* key, bool* out) {
  const char* value = skipSpace(locate(json, key));
  if (!value || !out) return false;
  if (std::strncmp(value, "true", 4) == 0) { *out = true; return true; }
  if (std::strncmp(value, "false", 5) == 0) { *out = false; return true; }
  return false;
}

bool findString(const char* json, const char* key, char* out, size_t capacity) {
  const char* value = skipSpace(locate(json, key));
  if (!value || !out || capacity == 0) return false;
  if (*value != '"') return false;
  ++value;
  size_t written = 0;
  while (*value && *value != '"' && written + 1 < capacity) {
    if (*value != '\\') {
      out[written++] = *value++;
      continue;
    }
    ++value;
    if (!*value) break;
    switch (*value) {
      case '"': out[written++] = '"'; ++value; break;
      case '\\': out[written++] = '\\'; ++value; break;
      case '/': out[written++] = '/'; ++value; break;
      case 'n':
      case 't':
      case 'r':
        out[written++] = ' ';
        ++value;
        break;
      case 'u': {
        ++value;
        uint32_t codepoint = 0;
        for (int i = 0; i < 4 && *value; ++i, ++value) {
          const char c = *value;
          unsigned digit = 0;
          if (c >= '0' && c <= '9') digit = static_cast<unsigned>(c - '0');
          else if (c >= 'a' && c <= 'f') digit = static_cast<unsigned>(c - 'a' + 10);
          else if (c >= 'A' && c <= 'F') digit = static_cast<unsigned>(c - 'A' + 10);
          codepoint = (codepoint << 4) | digit;
        }
        out[written++] = codepoint < 0x80 ? static_cast<char>(codepoint) : ' ';
        break;
      }
      default:
        out[written++] = *value;
        ++value;
        break;
    }
  }
  out[written] = '\0';
  return true;
}

size_t findNumberArray(const char* json, const char* key, double* out, size_t capacity) {
  const char* value = skipSpace(locate(json, key));
  if (!value || !out || capacity == 0 || *value != '[') return 0;
  ++value;
  size_t count = 0;
  while (count < capacity) {
    value = skipSpace(value);
    if (!*value || *value == ']') break;
    if (std::strncmp(value, "null", 4) == 0) {
      value += 4;
    } else {
      char* end = nullptr;
      const double parsed = std::strtod(value, &end);
      if (end == value) break;
      out[count++] = parsed;
      value = end;
    }
    value = skipSpace(value);
    if (*value == ',') { ++value; continue; }
    break;
  }
  return count;
}

const char* nthObject(const char* json, const char* key, size_t index, size_t* outLength) {
  const char* value = skipSpace(locate(json, key));
  if (!value || *value != '[') return nullptr;
  ++value;
  int depth = 0;
  bool inString = false;
  const char* objectStart = nullptr;
  size_t seen = 0;
  for (const char* p = value; *p; ++p) {
    const char c = *p;
    if (inString) {
      if (c == '\\' && p[1]) { ++p; continue; }
      if (c == '"') inString = false;
      continue;
    }
    if (c == '"') { inString = true; continue; }
    if (c == '{') {
      if (depth == 0) objectStart = p;
      ++depth;
    } else if (c == '}') {
      --depth;
      if (depth == 0 && objectStart) {
        if (seen == index) {
          if (outLength) *outLength = static_cast<size_t>(p - objectStart + 1);
          return objectStart;
        }
        ++seen;
        objectStart = nullptr;
      }
    } else if (c == ']' && depth == 0) {
      break;
    }
  }
  return nullptr;
}

}
}
