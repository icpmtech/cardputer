#pragma once

#include <Arduino.h>
#include <memory>

constexpr int CARD_NONE = 0;
constexpr const char* FILE_READ = "r";
class File {
 public:
  File() = default;
  explicit File(const std::string& text) : content(std::make_shared<std::string>(text)) {}
  explicit operator bool() const { return static_cast<bool>(content); }
  bool isDirectory() const { return false; }
  String name() const { return "test.txt"; }
  File openNextFile() const { return {}; }
  void close() { content.reset(); }
  bool seek(uint32_t position) {
    if (!content || position > content->length()) return false;
    offset = position;
    return true;
  }
  uint32_t position() const { return static_cast<uint32_t>(offset); }
  int available() const { return content && offset < content->length(); }
  int read() {
    return available() ? static_cast<unsigned char>((*content)[offset++]) : -1;
  }

 private:
  std::shared_ptr<std::string> content;
  size_t offset = 0;
};

struct TestSD {
  void end() {}
  template <class SPIType>
  bool begin(int, SPIType&, int) { return false; }
  int cardType() const { return CARD_NONE; }
  File open(const char*, const char* = "r") const { return {}; }
};
inline TestSD SD;
