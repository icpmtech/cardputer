#pragma once

#include <Arduino.h>
#include <map>
#include <memory>
#include <vector>

constexpr int CARD_NONE = 0;
constexpr const char* FILE_READ = "r";
struct TestFileNode {
  std::string name;
  std::string content;
  bool directory = false;
  bool failReads = false;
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

 private:
  std::shared_ptr<TestFileNode> node;
  size_t offset = 0;
  size_t childIndex = 0;
};

struct TestSD {
  bool present = false;
  std::map<std::string, std::shared_ptr<TestFileNode>> files;
  void end() {}
  template <class SPIType>
  bool begin(int, SPIType&, int) { return present; }
  int cardType() const { return present ? 1 : CARD_NONE; }
  File open(const char* path, const char* = "r") const {
    auto it = files.find(path);
    return present && it != files.end() ? File(it->second) : File();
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
