#pragma once

#include <Arduino.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <vector>

constexpr int CARD_NONE = 0;
constexpr const char* FILE_READ = "r";
constexpr const char* FILE_WRITE = "w";
constexpr const char* FILE_APPEND = "a";
struct TestFileNode {
  std::string name;
  std::string content;
  bool directory = false;
  bool failReads = false;
  size_t writeLimit = static_cast<size_t>(-1);
  std::vector<std::shared_ptr<TestFileNode>> children;
};
class File {
 public:
  File() = default;
  explicit File(const std::string& text) : node(std::make_shared<TestFileNode>()) {
    node->name = "test.txt";
    node->content = text;
  }
  explicit File(std::shared_ptr<TestFileNode> value) : node(value) {}
  explicit operator bool() const { return static_cast<bool>(node); }
  bool isDirectory() const { return node && node->directory; }
  String name() const { return node ? node->name : ""; }
  File openNextFile() {
    if (!isDirectory() || childIndex >= node->children.size()) return {};
    return File(node->children[childIndex++]);
  }
  void close() { node.reset(); }
  bool seek(uint32_t position) {
    if (!node || position > node->content.length()) return false;
    offset = position;
    return true;
  }
  uint32_t position() const { return static_cast<uint32_t>(offset); }
  int available() const { return node && offset < node->content.length(); }
  int read() {
    return available() ? static_cast<unsigned char>(node->content[offset++]) : -1;
  }
  size_t size() const { return node ? node->content.size() : 0; }
  size_t read(uint8_t* output, size_t count) {
    if (!node || node->failReads) return 0;
    size_t readCount = 0;
    while (readCount < count && available()) {
      output[readCount++] = static_cast<uint8_t>(read());
    }
    return readCount;
  }
  size_t write(const uint8_t* input, size_t count) {
    if (!node || node->directory) return 0;
    const size_t written = std::min(count, node->writeLimit);
    node->content.append(reinterpret_cast<const char*>(input), written);
    return written;
  }
  size_t print(const char* text) {
    return write(reinterpret_cast<const uint8_t*>(text), std::strlen(text));
  }
  size_t printf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    va_list copy;
    va_copy(copy, args);
    const int length = std::vsnprintf(nullptr, 0, format, copy);
    va_end(copy);
    if (length < 0) { va_end(args); return 0; }
    std::vector<char> buffer(static_cast<size_t>(length) + 1);
    std::vsnprintf(buffer.data(), buffer.size(), format, args);
    va_end(args);
    return write(reinterpret_cast<const uint8_t*>(buffer.data()), static_cast<size_t>(length));
  }
  void flush() {}
  int getWriteError() const { return 0; }

 private:
  std::shared_ptr<TestFileNode> node;
  size_t offset = 0;
  size_t childIndex = 0;
};

struct TestSD {
  bool present = false;
  bool failAppendOpen = false;
  bool failWriteOpen = false;
  bool failRootOpen = false;
  int beginCalls = 0;
  int endCalls = 0;
  int failBegins = 0;
  size_t writeLimit = static_cast<size_t>(-1);
  std::map<std::string, std::shared_ptr<TestFileNode>> files;
  void end() { ++endCalls; }
  template <class SPIType>
  bool begin(int, SPIType&, int, const char* = "/sd", uint8_t = 5) {
    ++beginCalls;
    if (failBegins > 0) { --failBegins; return false; }
    return present;
  }
  int cardType() const { return present ? 1 : CARD_NONE; }
  bool exists(const char* path) const { return present && files.count(path) > 0; }
  bool remove(const char* path) {
    if (!present || !files.count(path)) return false;
    detach(path);
    return files.erase(path) > 0;
  }
  bool mkdir(const char* path) {
    if (!present || files.count(path)) return false;
    add(path, true);
    return true;
  }
  bool rmdir(const char* path) {
    auto it = files.find(path);
    if (!present || it == files.end() || !it->second->directory || !it->second->children.empty()) {
      return false;
    }
    detach(path);
    files.erase(it);
    return true;
  }
  bool rename(const char* from, const char* to) {
    auto it = files.find(from);
    if (!present || it == files.end() || files.count(to)) return false;
    const std::string content = it->second->content;
    const bool directory = it->second->directory;
    remove(from);
    add(to, directory, content);
    return true;
  }
  void detach(const std::string& path) {
    const auto slash = path.find_last_of('/');
    if (path == "/" || slash == std::string::npos) return;
    const auto parent = slash == 0 ? std::string("/") : path.substr(0, slash);
    auto it = files.find(parent);
    auto node = files.find(path);
    if (it == files.end() || node == files.end()) return;
    auto& children = it->second->children;
    children.erase(std::remove(children.begin(), children.end(), node->second), children.end());
  }
  File open(const char* path, const char* mode = "r") {
    if (!present) return {};
    if (failRootOpen && std::strcmp(path, "/") == 0) return {};
    auto it = files.find(path);
    if (std::string(mode) == FILE_APPEND) {
      if (failAppendOpen) return {};
      if (it == files.end()) {
        auto node = std::make_shared<TestFileNode>();
        node->name = path;
        it = files.emplace(path, node).first;
      }
    } else if (std::string(mode) == FILE_WRITE) {
      if (failWriteOpen) return {};
      // "w" mode truncates an existing file or creates a new, empty one.
      auto node = std::make_shared<TestFileNode>();
      node->name = path;
      node->writeLimit = writeLimit;
      it = files.emplace(path, node).first;
      it->second = node;
    }
    return it != files.end() ? File(it->second) : File();
  }
  void add(const std::string& path, bool directory, const std::string& content = "") {
    auto node = std::make_shared<TestFileNode>();
    auto slash = path.find_last_of('/');
    node->name = path == "/" ? "/" : path.substr(slash + 1);
    node->directory = directory;
    node->content = content;
    files[path] = node;
    if (path != "/") {
      const auto parent = slash == 0 ? "/" : path.substr(0, slash);
      files.at(parent)->children.push_back(node);
    }
  }
};
inline TestSD SD;
