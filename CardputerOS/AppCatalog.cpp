#include "AppCatalog.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace CardputerOS {
namespace AppCatalog {
namespace {
void copy(char* out, size_t capacity, const char* in) {
  std::snprintf(out, capacity, "%s", in);
}
}  // namespace

Reader::Reader(const char* category, Entry* out, size_t capacity)
    : category_(category), out_(out), capacity_(capacity < MAX_ENTRIES ? capacity : MAX_ENTRIES) {}

void Reader::feed(const char* data, size_t length) {
  for (size_t i = 0; i < length && !failed_; ++i) character(data[i]);
}

void Reader::character(char c) {
  if (inString_) {
    if (escape_) {
      escape_ = false;
      // \uXXXX: guarda '?' e salta os 4 digitos (contados em textLength_).
      if (c == 'u') {
        if (textLength_ + 1 < sizeof(text_)) text_[textLength_++] = '?';
        unicodeSkip_ = 4;
        return;
      }
      c = (c == 'n' || c == 't' || c == 'r') ? ' ' : c;
    } else if (unicodeSkip_) {
      --unicodeSkip_;
      return;
    } else if (c == '\\') {
      escape_ = true;
      return;
    } else if (c == '"') {
      inString_ = false;
      endString();
      return;
    }
    const unsigned char u = static_cast<unsigned char>(c);
    if (u >= 0x80 && u < 0xC0) return;  // continuacao UTF-8
    if (u >= 0xC0) c = '?';
    if (textLength_ + 1 < sizeof(text_)) text_[textLength_++] = c;
    return;
  }

  if (inScalar_) {
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c == '-' || c == '+' || c == '.' ||
        c == 'E') {
      if (textLength_ + 1 < sizeof(text_)) text_[textLength_++] = c;
      return;
    }
    endScalar();
  }

  switch (c) {
    case '"':
      inString_ = true;
      textLength_ = 0;
      return;
    case '{':
    case '[':
      if (depth_ >= MAX_DEPTH) {
        failed_ = true;
        return;
      }
      if (depth_ == 1 && c == '{') beginEntry();
      if (depth_ == 2) copy(entryKey_, sizeof(entryKey_), key_);
      if (depth_ == 3 && c == '{' && std::strcmp(entryKey_, "versions") == 0) {
        versionName_[0] = versionFile_[0] = '\0';
        versionPublished_ = false;
      }
      if (c == '{') objectMask_ |= static_cast<uint16_t>(1u << depth_);
      else objectMask_ &= static_cast<uint16_t>(~(1u << depth_));
      ++depth_;
      expectKey_ = c == '{';
      return;
    case '}':
    case ']':
      if (depth_ == 0) {
        failed_ = true;
        return;
      }
      --depth_;
      if (depth_ == 3 && c == '}' && std::strcmp(entryKey_, "versions") == 0 &&
          versionPublished_ && versionFile_[0]) {
        copy(entry_.version, sizeof(entry_.version), versionName_);
        copy(entry_.file, sizeof(entry_.file), versionFile_);
      }
      if (depth_ == 2) entryKey_[0] = '\0';
      if (depth_ == 1 && c == '}') endEntry();
      expectKey_ = false;
      return;
    case ',':
      expectKey_ = depth_ > 0 && (objectMask_ & (1u << (depth_ - 1)));
      return;
    case ':':
      expectKey_ = false;
      return;
    case ' ': case '\n': case '\r': case '\t':
      return;
    default:
      inScalar_ = true;
      textLength_ = 0;
      text_[textLength_++] = c;
      return;
  }
}

void Reader::endString() {
  text_[textLength_] = '\0';
  if (expectKey_) {
    copy(key_, sizeof(key_), text_);
    return;
  }
  value(text_, true);
}

void Reader::endScalar() {
  inScalar_ = false;
  text_[textLength_] = '\0';
  value(text_, false);
}

void Reader::value(const char* text, bool isString) {
  if (depth_ == 2) {
    if (isString && std::strcmp(key_, "name") == 0) copy(entry_.name, sizeof(entry_.name), text);
    else if (isString && std::strcmp(key_, "author") == 0)
      copy(entry_.author, sizeof(entry_.author), text);
    else if (isString && std::strcmp(key_, "cover") == 0)
      copy(entry_.cover, sizeof(entry_.cover), text);
    else if (isString && std::strcmp(key_, "category") == 0)
      copy(entryCategory_, sizeof(entryCategory_), text);
    else if (!isString && std::strcmp(key_, "download") == 0)
      entry_.downloads = static_cast<uint32_t>(std::strtoul(text, nullptr, 10));
  } else if (depth_ == 4 && std::strcmp(entryKey_, "versions") == 0) {
    if (isString && std::strcmp(key_, "version") == 0) copy(versionName_, sizeof(versionName_), text);
    else if (isString && std::strcmp(key_, "file") == 0) copy(versionFile_, sizeof(versionFile_), text);
    else if (!isString && std::strcmp(key_, "published") == 0)
      versionPublished_ = std::strcmp(text, "true") == 0;
  }
}

void Reader::beginEntry() {
  entry_ = Entry{};
  entryCategory_[0] = '\0';
  entryKey_[0] = '\0';
}

void Reader::endEntry() {
  if (std::strcmp(entryCategory_, category_) != 0) return;
  ++seen_;
  // So ficheiros .bin do CDN (alguns registos antigos terminam em "file").
  const size_t length = std::strlen(entry_.file);
  if (length < 5 || std::strcmp(entry_.file + length - 4, ".bin") != 0 || !entry_.name[0]) return;
  // Insercao ordenada por descargas (decrescente); a mais fraca sai.
  size_t at = count_;
  while (at > 0 && out_[at - 1].downloads < entry_.downloads) --at;
  if (at >= capacity_) return;
  const size_t last = count_ < capacity_ ? count_ : capacity_ - 1;
  for (size_t i = last; i > at; --i) out_[i] = out_[i - 1];
  out_[at] = entry_;
  if (count_ < capacity_) ++count_;
}

void fileNameFor(const Entry& entry, char* out, size_t capacity) {
  if (!capacity) return;
  size_t n = 0;
  bool underscore = false;
  for (const char* p = entry.name; *p && n + 5 < capacity && n < 28; ++p) {
    const char c = *p;
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    c == '-';
    if (ok) {
      out[n++] = c;
      underscore = false;
    } else if (!underscore && n) {
      out[n++] = '_';
      underscore = true;
    }
  }
  while (n && out[n - 1] == '_') --n;
  if (!n) {
    std::snprintf(out, capacity, "app.bin");
    return;
  }
  std::snprintf(out + n, capacity - n, ".bin");
}

}  // namespace AppCatalog
}  // namespace CardputerOS
