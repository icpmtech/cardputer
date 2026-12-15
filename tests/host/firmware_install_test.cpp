#include <cassert>
#include <cstdarg>
#include <cstdio>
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
#include "../../CardputerOS/FirmwareImage.cpp"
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

namespace CardputerOS {
namespace AppStore {
bool busy() { return false; }
int returns = 0;
void returnHere() {
  ++returns;
  setScreen(Screen::Apps);
}
}
}

void put32(std::string& image, size_t at, uint32_t value) {
  for (int i = 0; i < 4; ++i) image[at + i] = static_cast<char>(value >> (8 * i));
}

// App ESP32-S3 real (bytes como no aparelho): cabecalho de 24 bytes, um
// segmento com a descricao da app, checksum e SHA-256 anexo. `segment`
// controla o tamanho total.
std::string appImage(uint32_t segment = 0x800) {
  std::string image(24, '\0');
  image[0] = static_cast<char>(0xE9);
  image[1] = 1;
  image[12] = 9;
  image[23] = 1;
  image.resize(24 + 8 + segment, 'x');
  put32(image, 24, 0x3C000020);
  put32(image, 28, segment);
  std::memset(&image[32], 0, 80);
  put32(image, 32, 0xABCD5432);
  std::memcpy(&image[32 + 16], "2.0", 3);
  std::memcpy(&image[32 + 48], "teste", 5);
  size_t end = (image.size() + 1 + 15) & ~static_cast<size_t>(15);
  image.resize(end + 32, 'h');
  return image;
}

// Imagem completa (bootloader + tabela + app em 0x10000) com dados a seguir.
std::string mergedImage(const std::string& app) {
  std::string image(0x10000, static_cast<char>(0xFF));
  image[0] = static_cast<char>(0xE9);
  image[0x8000] = static_cast<char>(0xAA);
  image[0x8001] = 0x50;
  image[0x8002] = 0;     // app
  image[0x8003] = 0;     // factory
  put32(image, 0x8004, 0x10000);
  put32(image, 0x8008, 0x400000);
  return image + app + std::string(5000, 'd');
}

int main() {
  using namespace CardputerOS;
  SD.present = true;
  SD.add("/", true);
  const std::string app = appImage();
  SD.add("/app.bin", false, app);
  SD.add("/merged.bin", false, mergedImage(app));
  SD.add("/bad.bin", false, "bad");
  SD.add("/text.bin", false, std::string(5000, 'x'));
  SD.add("/large.bin", false, appImage(0x340000));

  testHashMatches = false;
  FirmwareInstall::open("/app.bin");
  assert(M5Cardputer.Display.lines[57].find("bootloader") != std::string::npos);
  FirmwareInstall::handleKey('y');
  assert(testBeginCalls == 0);
  testHashMatches = true;

  testRunningPartition.address = 0x20000;
  FirmwareInstall::open("/app.bin");
  assert(M5Cardputer.Display.lines[57].find("Particoes") != std::string::npos);
  testRunningPartition.address = 0x10000;

  FirmwareInstall::open("/bad.bin");
  assert(M5Cardputer.Display.lines[57].find("firmware") != std::string::npos);
  FirmwareInstall::open("/text.bin");
  assert(M5Cardputer.Display.lines[57].find("firmware") != std::string::npos);
  // App maior do que a particao ota_1 (0x330000): recusada antes de gravar.
  FirmwareInstall::open("/large.bin");
  assert(M5Cardputer.Display.lines[57].find("cabem") != std::string::npos);
  assert(testBeginCalls == 0);

  FirmwareInstall::open("/app.bin");
  assert(M5Cardputer.Display.lines[40].find("teste 2.0") != std::string::npos);
  FirmwareInstall::handleKey('n');
  assert(currentScreen() == Screen::Explorer);
  assert(testBeginCalls == 0);

  // Aberto pela app Apps: N volta a Apps.
  FirmwareInstall::open("/app.bin", Screen::Apps);
  FirmwareInstall::handleKey('n');
  assert(currentScreen() == Screen::Apps && AppStore::returns == 1);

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
  assert(testWritten.size() == app.size());
  assert(std::memcmp(testWritten.data(), app.data(), app.size()) == 0);
  assert(testEndCalls == 2 && testBootCalls == 0);

  // Imagem completa: so a app em 0x10000 e gravada (sem bootloader nem dados).
  FirmwareInstall::open("/merged.bin");
  assert(M5Cardputer.Display.lines[55].find("Imagem completa") != std::string::npos);
  FirmwareInstall::handleKey('y');
  for (int i = 0; i < 4; ++i) FirmwareInstall::update();
  assert(testWritten.size() == app.size());
  assert(std::memcmp(testWritten.data(), app.data(), app.size()) == 0);
  assert(testEndCalls == 3);

  testBootResult = ESP_FAIL;
  FirmwareInstall::handleEnter();
  assert(testBootCalls == 1 && ESP.restarts == 0);
  testBootResult = ESP_OK;
  FirmwareInstall::openInstalled();
  assert(M5Cardputer.Display.lines[40].find("instalada 9.9") != std::string::npos);
  FirmwareInstall::handleEnter();
  assert(testBootCalls == 2 && ESP.restarts == 1);

  char name[48];
  assert(FirmwareInstall::installedName(name, sizeof(name)) &&
         std::strcmp(name, "instalada 9.9") == 0);
  testDescriptionResult = ESP_FAIL;
  assert(!FirmwareInstall::installedName(name, sizeof(name)));
  FirmwareInstall::openInstalled();
  assert(M5Cardputer.Display.lines[57].find("Nao ha app") != std::string::npos);
  std::puts("PASS instalador: app, imagem completa, tamanho, erros e arranque");
}
