#include <cassert>
#include <cstdarg>
#include <cstring>
#include <string>

struct TestSerial {
  void printf(const char*, ...) {}
};
struct TestEsp {
  int restarts = 0;
  void restart() { ++restarts; }
};
inline TestSerial Serial;
inline TestEsp ESP;

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/FirmwareInstall.cpp"

namespace CardputerOS {
namespace {
Screen testScreen = Screen::Menu;
}
Screen currentScreen() { return testScreen; }
void setScreen(Screen value) { testScreen = value; }
void showMenu() { testScreen = Screen::Menu; }
namespace Storage {
void returnToExplorer() { setScreen(Screen::Explorer); }
}
}

std::string appImage() {
  esp_image_header_t header = {ESP_IMAGE_HEADER_MAGIC, 1, ESP_CHIP_ID_ESP32S3};
  esp_image_segment_header_t segment = {sizeof(esp_app_desc_t)};
  esp_app_desc_t desc = {ESP_APP_DESC_MAGIC_WORD};
  std::string image;
  image.append(reinterpret_cast<const char*>(&header), sizeof(header));
  image.append(reinterpret_cast<const char*>(&segment), sizeof(segment));
  image.append(reinterpret_cast<const char*>(&desc), sizeof(desc));
  image.resize(2200, 'x');
  return image;
}

int main() {
  using namespace CardputerOS;
  SD.present = true;
  SD.add("/", true);
  SD.add("/app.bin", false, appImage());
  SD.add("/bad.bin", false, "bad");
  SD.add("/large.bin", false, std::string(0x330001, 'x'));

  testHashMatches = false;
  FirmwareInstall::open("/app.bin");
  assert(M5Cardputer.Display.lines[57].find("Bootloader") != std::string::npos);
  FirmwareInstall::handleKey('y');
  assert(testBeginCalls == 0);
  testHashMatches = true;

  testTargetPartition.address = 0x20000;
  FirmwareInstall::open("/app.bin");
  assert(M5Cardputer.Display.lines[57].find("Particoes") != std::string::npos);
  testTargetPartition.address = 0x340000;

  FirmwareInstall::open("/bad.bin");
  assert(M5Cardputer.Display.lines[57].find("invalido") != std::string::npos);
  FirmwareInstall::open("/large.bin");
  assert(M5Cardputer.Display.lines[57].find("invalido") != std::string::npos);
  assert(testBeginCalls == 0);

  FirmwareInstall::open("/app.bin");
  FirmwareInstall::handleKey('n');
  assert(currentScreen() == Screen::Explorer);
  assert(testBeginCalls == 0);

  FirmwareInstall::open("/app.bin");
  FirmwareInstall::handleKey('y');
  SD.files["/app.bin"]->failReads = true;
  FirmwareInstall::update();
  assert(testAbortCalls == 1 && testEndCalls == 0);
  assert(M5Cardputer.Display.lines[57].find("microSD") != std::string::npos);
  SD.files["/app.bin"]->failReads = false;

  FirmwareInstall::open("/app.bin");
  FirmwareInstall::handleKey('y');
  testWriteResult = ESP_FAIL;
  FirmwareInstall::update();
  assert(testAbortCalls == 2 && testEndCalls == 0);
  assert(M5Cardputer.Display.lines[57].find("gravar") != std::string::npos);
  testWriteResult = ESP_OK;

  FirmwareInstall::open("/app.bin");
  FirmwareInstall::handleKey('y');
  testEndResult = ESP_FAIL;
  for (int i = 0; i < 4; ++i) FirmwareInstall::update();
  assert(testEndCalls == 1 && testBootCalls == 0);
  assert(M5Cardputer.Display.lines[57].find("Validacao") != std::string::npos);
  testEndResult = ESP_OK;

  FirmwareInstall::open("/app.bin");
  FirmwareInstall::handleKey('y');
  for (int i = 0; i < 4; ++i) FirmwareInstall::update();
  const std::string original = appImage();
  assert(testWritten.size() == original.size());
  assert(std::memcmp(testWritten.data(), original.data(), original.size()) == 0);
  assert(testEndCalls == 2 && testBootCalls == 0);
  testBootResult = ESP_FAIL;
  FirmwareInstall::handleEnter();
  assert(testBootCalls == 1 && ESP.restarts == 0);
  testBootResult = ESP_OK;
  FirmwareInstall::openInstalled();
  FirmwareInstall::handleEnter();
  assert(testBootCalls == 2 && ESP.restarts == 1);
}
