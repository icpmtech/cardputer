#include <cassert>
#include <limits>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Sound.cpp"
#include "../../CardputerOS/Launcher.cpp"
#include "../../CardputerOS/SabemosFeed.cpp"
#include "../../CardputerOS/WifiVault.cpp"
#include "../../CardputerOS/Sabemos.cpp"
#include "../../CardputerOS/Pesquisa.cpp"
#include "../../CardputerOS/KeyboardTest.cpp"
#include "../../CardputerOS/Sensors.cpp"
#include "../../CardputerOS/SensorApps.cpp"
#include "../../CardputerOS/MemoryManager.cpp"
#include "../../CardputerOS/Storage.cpp"
#include "../../CardputerOS/Settings.cpp"
#include "../../CardputerOS/AudioLab.cpp"
#include "../../CardputerOS/AudioLabWifi.cpp"
#include "../../CardputerOS/MeshUi.cpp"
#include "../../CardputerOS/CardputerOS.cpp"

using namespace CardputerOS;
using namespace CardputerOS::Ui;
using namespace CardputerOS::Launcher;
using namespace CardputerOS::Sabemos;
using namespace CardputerOS::KeyboardTest;
using namespace CardputerOS::Sensors;
using namespace CardputerOS::Storage;
using namespace CardputerOS::Settings;
using namespace CardputerOS::MeshUi;
using CardputerOS::handleBack;
using CardputerOS::handleEnter;
using CardputerOS::handleKey;

namespace {
void reset() {
  M5 = TestM5{};
  M5Cardputer = TestCardputer{};
  SD = TestSD{};
  screen = Screen::Menu;
  menuItem = 0;
  readerReturn = Screen::Library;
  brightnessPercent = 100;
  sabemosPhase = SabemosPhase::Idle;
  sabemosItemCount = selectedSabemosItem = 0;
  std::memset(wifiSsid, 0, sizeof(wifiSsid));
  std::memset(wifiPassword, 0, sizeof(wifiPassword));
  std::memset(sabemosInput, 0, sizeof(sabemosInput));
  sabemosInputLength = 0;
  sabemosError[0] = '\0';
  CardputerOS::MeshUi::close();
  lastImuRead = lastBatteryRead = 0;
  testMillis = 0;
  testDelayMs = 0;
  clearKeyboardText();
}

void openSensors() {
  CardputerOS::handleDirection(Direction::Right);
  CardputerOS::handleEnter();
  assert(screen == Screen::Sensors);
}

bool rowContains(int y, const char* text) {
  return M5Cardputer.Display.lines[y].find(text) != std::string::npos;
}

bool hasRoundedRect(int x, int y, int width, int height) {
  for (const auto& rect : M5Cardputer.Display.roundedRects) {
    if (rect.x == x && rect.y == y && rect.width == width && rect.height == height) {
      return true;
    }
  }
  return false;
}

bool hasRect(int x, int y, int width, int height, int color) {
  for (const auto& rect : M5Cardputer.Display.rects) {
    if (rect.x == x && rect.y == y && rect.width == width &&
        rect.height == height && rect.color == color) return true;
  }
  return false;
}

void testLandscapeSetup() {
  reset();
  setup();
  assert(M5Cardputer.Display.width() == 240);
  assert(M5Cardputer.Display.height() == 135);
  assert(M5Cardputer.Display.rotation == 0);
  assert(testDelayMs >= 1500 && M5Cardputer.updates >= 150);
  CardputerOS::drawBoot();
  assert(rowContains(58, "Sabemos OS"));
  assert(rowContains(88, "A iniciar..."));
  assert(hasRoundedRect(108, 24, 24, 24));
  assert(M5Cardputer.Display.textSize == 1);
}

void testLauncherKeyboardShortcuts() {
  reset();
  drawMenu();
  for (int i = 0; i < APP_COUNT; ++i) {
    for (int j = i + 1; j < APP_COUNT; ++j) assert(APPS[i].color != APPS[j].color);
  }
  bool selectedColor = false;
  for (const auto& rect : M5Cardputer.Display.roundedRects) {
    if (rect.x == 4 && rect.y == 33 && rect.width == 76 && rect.height == 32 &&
        rect.color == APPS[0].color) selectedColor = true;
  }
  assert(selectedColor);
  bool nextIconColor = false;
  for (const auto& op : M5Cardputer.Display.ops) {
    if (op.color == APPS[1].color) nextIconColor = true;
  }
  assert(nextIconColor);
  assert(hasRoundedRect(4, 33, 76, 32));
  assert(hasRoundedRect(82, 33, 76, 32));
  assert(hasRoundedRect(160, 33, 76, 32));
  assert(hasRoundedRect(4, 69, 76, 32));
  assert(hasRoundedRect(82, 69, 76, 32));
  assert(hasRoundedRect(160, 69, 76, 32));
  assert(rowContains(54, "Biblioteca") && rowContains(54, "Sensores"));
  assert(rowContains(54, "Sobre"));
  assert(rowContains(90, "Teclado") && rowContains(90, "Sabemos"));
  assert(rowContains(90, "Meshtastic"));
  CardputerOS::handleDirection(Direction::Right);
  assert(menuItem == 1 && screen == Screen::Menu);
  CardputerOS::handleDirection(Direction::Left);
  assert(menuItem == 0 && screen == Screen::Menu);
  CardputerOS::handleDirection(Direction::Down);
  assert(menuItem == 3);
  CardputerOS::handleDirection(Direction::Right);
  assert(menuItem == 4);
  CardputerOS::handleDirection(Direction::Up);
  assert(menuItem == 1);
  CardputerOS::handleDirection(Direction::Left);
  assert(menuItem == 0);
  CardputerOS::handleDirection(Direction::Right);
  CardputerOS::handleDirection(Direction::Down);
  CardputerOS::handleDirection(Direction::Right);
  assert(menuItem == 5);
  CardputerOS::handleDirection(Direction::Up);
  assert(menuItem == 2);
  CardputerOS::handleDirection(Direction::Down);
  assert(menuItem == 5);
  CardputerOS::handleKey('3');
  assert(screen == Screen::About && menuItem == 2);
  CardputerOS::handleBack();
  CardputerOS::handleKey('2');
  assert(screen == Screen::Sensors && menuItem == 1);
  CardputerOS::handleBack();
  CardputerOS::handleKey('4');
  assert(screen == Screen::KeyboardTest && menuItem == 3);
  CardputerOS::handleBack();
  CardputerOS::handleKey('5');
  assert(screen == Screen::Sabemos && menuItem == 4);
  assert(sabemosPhase == SabemosPhase::EnterSsid);
  CardputerOS::handleBack();
  CardputerOS::handleKey('6');
  assert(screen == Screen::Meshtastic && menuItem == 5);
}

void testArrowNavigation() {
  reset();
  setup();
  Keyboard_Class::KeysState keys;
  keys.fn = true;
  keys.word = {'.'};
  CardputerOS::processKeys(keys, true);
  assert(menuItem == 3);
  CardputerOS::processKeys(keys, true);
  assert(menuItem == 3);
  keys = {};
  CardputerOS::processKeys(keys, false);
  keys.fn = true;
  keys.word = {'.'};
  CardputerOS::processKeys(keys, true);
  assert(menuItem == 6);
  keys = {};
  CardputerOS::processKeys(keys, false);
  keys.fn = true;
  keys.word = {';'};
  CardputerOS::processKeys(keys, true);
  assert(menuItem == 3);
  keys = {};
  CardputerOS::processKeys(keys, false);
  CardputerOS::handleKey('5');
  keys.fn = true;
  keys.word = {'/'};
  CardputerOS::processKeys(keys, true);
  assert(sabemosInputLength == 0);
  keys.fn = false;
  CardputerOS::processKeys(keys, true);
  assert(sabemosInputLength == 0);
  keys = {};
  CardputerOS::processKeys(keys, false);
  keys.word = {'/'};
  CardputerOS::processKeys(keys, true);
  assert(sabemosInputLength == 0);

  keys = {};
  CardputerOS::processKeys(keys, false);
  keys.word = {'a'};
  CardputerOS::processKeys(keys, true);
  assert(std::strcmp(sabemosInput, "a") == 0);

  keys = {};
  CardputerOS::processKeys(keys, false);
  CardputerOS::handleBack();
  SD.present = true;
  SD.add("/", true);
  SD.add("/primeiro.txt", false, "um");
  SD.add("/segundo.txt", false, "dois");
  CardputerOS::handleKey('7');
  keys.fn = true;
  keys.word = {'.'};
  CardputerOS::processKeys(keys, true);
  assert(selectedExplorerEntry == 1);
  keys = {};
  CardputerOS::processKeys(keys, false);
  CardputerOS::handleBack();
  CardputerOS::handleKey('8');
  keys.fn = true;
  keys.word = {','};
  CardputerOS::processKeys(keys, true);
  assert(brightnessPercent == 75);
  keys = {};
  CardputerOS::processKeys(keys, false);
}

void testSabemosRssParsing() {
  const char feed[] =
    "<rss><channel>"
    "<item><title>Circula\xC3\xA7\xC3\xA3o &amp; Porto</title>"
    "<description>A viagem foi &quot;confirmada&quot;.</description>"
    "<category>Portugal</category><dc:creator>RTP</dc:creator></item>"
    "<item><title>Opera&#231;&#227;o especial</title>"
    "<description>Servi&#231;o dispon&#237;vel.</description></item>"
    "</channel></rss>";
  SabemosItem items[2] = {};
  const size_t count = parseSabemosRss(feed, items, 2);
  assert(count == 2);
  assert(std::strcmp(items[0].title, "Circulacao & Porto") == 0);
  assert(std::strcmp(items[0].description, "A viagem foi \"confirmada\".") == 0);
  assert(std::strcmp(items[0].category, "Portugal") == 0);
  assert(std::strcmp(items[0].author, "RTP") == 0);
  assert(std::strcmp(items[1].title, "Operacao especial") == 0);
  assert(std::strcmp(items[1].description, "Servico disponivel.") == 0);
}

void testSabemosKeyboardSetup() {
  reset();
  menuItem = 4;
  CardputerOS::handleEnter();
  assert(screen == Screen::Sabemos && sabemosPhase == SabemosPhase::EnterSsid);

  Keyboard_Class::KeysState keys;
  keys.word = {'H', 'o', 'm', 'e'};
  processSabemosKeys(keys);
  assert(std::strcmp(sabemosInput, "Home") == 0);
  keys = {};
  keys.enter = true;
  processSabemosKeys(keys);
  assert(sabemosPhase == SabemosPhase::EnterPassword);
  assert(std::strcmp(wifiSsid, "Home") == 0);

  keys = {};
  keys.word = {'s', 'e', 'c', 'r', 'e', 't'};
  processSabemosKeys(keys);
  assert(std::strcmp(wifiPassword, "") == 0);
  assert(std::strcmp(sabemosInput, "secret") == 0);
  assert(rowContains(43, "******"));
  keys = {};
  keys.del = true;
  processSabemosKeys(keys);
  assert(std::strcmp(sabemosInput, "secre") == 0);
  handleSabemosBack();
  assert(sabemosPhase == SabemosPhase::EnterSsid);
  assert(std::strcmp(sabemosInput, "Home") == 0);
}

void testSabemosNavigation() {
  reset();
  screen = Screen::Sabemos;
  sabemosPhase = SabemosPhase::List;
  sabemosItemCount = 1;
  std::snprintf(sabemosItems[0].title, sizeof(sabemosItems[0].title),
                "Noticia de teste");
  std::snprintf(sabemosItems[0].description,
                sizeof(sabemosItems[0].description), "Resumo da noticia.");
  Keyboard_Class::KeysState keys;
  keys.enter = true;
  processSabemosKeys(keys);
  assert(sabemosPhase == SabemosPhase::Article);
  handleSabemosBack();
  assert(sabemosPhase == SabemosPhase::List && screen == Screen::Sabemos);
  handleSabemosBack();
  assert(screen == Screen::Menu);
}

void testKeyboardTextInput() {
  reset();
  menuItem = 3;
  CardputerOS::handleEnter();
  assert(screen == Screen::KeyboardTest && keyboardTextLength == 0);

  Keyboard_Class::KeysState keys;
  keys.shift = true;
  keys.ctrl = true;
  keys.alt = true;
  keys.fn = true;
  keys.opt = true;
  for (int value = 32; value <= 126; ++value) {
    keys.word.push_back(static_cast<char>(value));
  }
  handleKeyboardTestInput(keys);
  assert(keyboardTextLength == 95);
  assert(keyboardText[0] == ' ' && keyboardText[94] == '~');
  assert(keyboardShift && keyboardCtrl && keyboardAlt && keyboardFn && keyboardOpt);

  keys = {};
  keys.tab = true;
  keys.enter = true;
  handleKeyboardTestInput(keys);
  assert(keyboardTextLength == 97);
  assert(keyboardText[95] == '\t' && keyboardText[96] == '\n');

  keys = {};
  keys.del = true;
  handleKeyboardTestInput(keys);
  assert(keyboardTextLength == 96 && keyboardText[95] == '\t');

  keys = {};
  keys.fn = true;
  keys.del = true;
  processKeyboardTestKeys(keys);
  assert(screen == Screen::Menu);
}

void testKeyboardTextLimit() {
  reset();
  for (size_t i = 0; i <= KEYBOARD_TEXT_CAPACITY; ++i) {
    appendKeyboardCharacter('x');
  }
  assert(keyboardTextLength == KEYBOARD_TEXT_CAPACITY && keyboardTextFull);
  drawKeyboardTest();
  assert(rowContains(104, "limite atingido"));
  eraseKeyboardCharacter();
  assert(keyboardTextLength == KEYBOARD_TEXT_CAPACITY - 1 && !keyboardTextFull);
}

void testAppNavigation() {
  reset();
  drawMenu();
  CardputerOS::handleKey('3');
  assert(screen == Screen::About);
  CardputerOS::handleBack();
  CardputerOS::handleKey('1');
  assert(screen == Screen::Library);
  assert(libraryMessage.length() > 0);
  CardputerOS::handleBack();
  openSensors();
  assert(imuStatus == ImuStatus::Ready);
  assert(rowContains(46, "0.250") && rowContains(46, "2.00"));
  assert(rowContains(84, "3900 mV"));
  assert(rowContains(107, "Microfone MEMS") && rowContains(107, "inativo"));
  assert(rowContains(120, "BACKSPACE"));
  CardputerOS::handleBack();
  testMillis = 5000;
  updateSensors();
  assert(M5.Imu.calls == 1 && M5.Power.voltageCalls == 1);
  CardputerOS::handleKey('3');
  assert(screen == Screen::About);
}

void testSamplingSchedule() {
  reset();
  testMillis = 100;
  openSensors();
  testMillis = 299;
  updateSensors();
  assert(M5.Imu.calls == 1 && M5.Power.voltageCalls == 1);
  testMillis = 300;
  updateSensors();
  assert(M5.Imu.calls == 2 && M5.Power.voltageCalls == 1);
  assert(rowContains(120, "BACKSPACE"));
  testMillis = 1099;
  updateSensors();
  assert(M5.Power.voltageCalls == 1);
  testMillis = 1100;
  updateSensors();
  assert(M5.Power.voltageCalls == 2 && M5.Power.levelCalls == 2);

  reset();
  testMillis = std::numeric_limits<uint32_t>::max() - 50;
  openSensors();
  testMillis = 148;
  updateSensors();
  assert(M5.Imu.calls == 1);
  testMillis = 149;
  updateSensors();
  assert(M5.Imu.calls == 2);
}

void testImuFailuresAndRecovery() {
  reset();
  M5.Imu.enabled = false;
  openSensors();
  assert(imuStatus == ImuStatus::Unavailable && M5.Imu.calls == 0);
  assert(rowContains(34, "nao detetada") && batteryValid);
  M5.Imu.enabled = true;
  testMillis = 200;
  updateSensors();
  assert(imuStatus == ImuStatus::Ready);
  M5.Imu.mask = m5::IMU_Class::sensor_mask_accel;
  testMillis = 400;
  updateSensors();
  assert(imuStatus == ImuStatus::NoData && rowContains(34, "Sem amostra"));
  assert(M5Cardputer.Display.lines.count(58) == 0);
  M5.Imu.mask = m5::IMU_Class::sensor_mask_accel | m5::IMU_Class::sensor_mask_gyro;
  M5.Imu.sample.gyro.z = std::numeric_limits<float>::quiet_NaN();
  testMillis = 600;
  updateSensors();
  assert(imuStatus == ImuStatus::NoData);
  M5.Imu.sample.gyro.z = 4;
  testMillis = 800;
  updateSensors();
  assert(imuStatus == ImuStatus::Ready && rowContains(70, "4.00"));
}

void testBatteryFailuresAndZeroLevel() {
  reset();
  M5.Power.level = 0;
  openSensors();
  assert(batteryValid && rowContains(84, "~0%"));
  M5.Power.voltage = 0;
  testMillis = 1000;
  updateSensors();
  assert(!batteryValid && rowContains(84, "indisponivel"));
  assert(!rowContains(84, "0 mV"));
  M5.Power.voltage = 3900;
  M5.Power.level = -1;
  testMillis = 2000;
  updateSensors();
  assert(!batteryValid);
  M5.Power.level = 101;
  testMillis = 3000;
  updateSensors();
  assert(!batteryValid);
  M5.Power.level = 60;
  testMillis = 4000;
  updateSensors();
  assert(batteryValid && rowContains(84, "~60%"));
}

void testReaderRegression() {
  reset();
  screen = Screen::Reader;
  book = File(std::string(PAGE_COLUMNS * PAGE_ROWS, 'x') + "y");
  pageOffsets = {0};
  pageIndex = 0;
  drawPage();
  assert(hasNextPage && nextOffset == PAGE_COLUMNS * PAGE_ROWS);
  CardputerOS::handleDirection(Direction::Right);
  assert(pageIndex == 1 && rowContains(TEXT_Y, "y") && !hasNextPage);
  CardputerOS::handleDirection(Direction::Left);
  assert(pageIndex == 0 && hasNextPage);
  CardputerOS::handleDirection(Direction::Right);
  assert(pageOffsets.size() == 2);
  CardputerOS::handleBack();
  assert(screen == Screen::Library && !book);
  assert(pageOffsets.empty() && pageOffsets.capacity() == 0);
}

void testExplorerAndSettings() {
  reset();
  CardputerOS::handleKey('7');
  assert(screen == Screen::Explorer && rowContains(105, "microSD nao responde"));
  SD.present = true;
  SD.add("/", true);
  SD.add("/pasta", true);
  SD.add("/pasta/livro.TXT", false, "Texto de teste");
  SD.add("/imagem.png", false, "nao e texto");
  CardputerOS::handleKey('r');
  assert(explorerCount == 2 && rowContains(32, "[D] pasta"));
  CardputerOS::handleDirection(Direction::Down);
  CardputerOS::handleEnter();
  assert(screen == Screen::Explorer && rowContains(105, "apenas TXT"));
  CardputerOS::handleDirection(Direction::Up);
  CardputerOS::handleEnter();
  assert(explorerPath == "/pasta" && explorerCount == 1);
  CardputerOS::handleEnter();
  assert(screen == Screen::Reader && rowContains(TEXT_Y, "Texto de teste"));
  CardputerOS::handleBack();
  assert(screen == Screen::Explorer && explorerPath == "/pasta");
  CardputerOS::handleBack();
  assert(explorerPath == "/" && explorerCount == 2);
  CardputerOS::handleBack();
  assert(screen == Screen::Menu);
  drawMenu();
  assert(hasRoundedRect(36, 37, 12, 12));
  assert(hasRect(41, 38, 1, 3, APPS[menuItem].color));
  assert(rowContains(54, "microSD") && rowContains(54, "Definicoes"));
  CardputerOS::handleDirection(Direction::Right);
  assert(menuItem == 7);
  assert(hasRect(41, 38, 1, 3, UI_TILE));
  CardputerOS::handleEnter();
  assert(screen == Screen::Settings && rowContains(22, "Brilho") && rowContains(22, "100%"));
  for (int i = 0; i < 5; ++i) CardputerOS::handleDirection(Direction::Left);
  assert(brightnessPercent == 25 && M5Cardputer.Display.brightness == 63);
  for (int i = 0; i < 5; ++i) CardputerOS::handleDirection(Direction::Right);
  assert(brightnessPercent == 100 && M5Cardputer.Display.brightness == 255);
  // Som: baixo escolhe a opcao, direita/ENTER liga e desliga.
  assert(rowContains(34, "Som ao navegar") && rowContains(34, "SIM"));
  CardputerOS::handleDirection(Direction::Down);
  CardputerOS::handleDirection(Direction::Right);
  assert(!CardputerOS::Sound::navigationEnabled() && rowContains(34, "NAO"));
  CardputerOS::handleEnter();
  assert(CardputerOS::Sound::navigationEnabled() && rowContains(34, "SIM"));
  CardputerOS::handleDirection(Direction::Down);
  CardputerOS::handleEnter();
  assert(!CardputerOS::Sound::quotesEnabled() && rowContains(46, "NAO"));
  CardputerOS::handleEnter();
  assert(CardputerOS::Sound::quotesEnabled());
  CardputerOS::handleDirection(Direction::Up);
  CardputerOS::handleDirection(Direction::Up);
  CardputerOS::handleBack();
  CardputerOS::handleKey('q');
  assert(menuItem == 0);
  CardputerOS::handleKey('8');
  assert(screen == Screen::Settings);
}

void testExplorerLimits() {
  reset();
  SD.present = true;
  SD.add("/", true);
  for (int i = 0; i < 41; ++i) SD.add("/file" + std::to_string(i) + ".txt", false);
  CardputerOS::handleKey('7');
  assert(explorerCount == 40 && explorerTruncated);
  assert(rowContains(105, "primeiros 40"));
  SD.present = false;
  CardputerOS::handleKey('r');
  assert(explorerCount == 0 && rowContains(105, "microSD nao responde"));
  CardputerOS::handleEnter();
  assert(screen == Screen::Explorer);

  reset();
  SD.present = true;
  SD.add("/", true);
  SD.add("/" + std::string(240, 'x'), true);
  CardputerOS::handleKey('7');
  CardputerOS::handleEnter();
  assert(explorerPath == "/" && rowContains(105, "demasiado longo"));
}

void testExplorerEmptyAndReaderOrigins() {
  reset();
  SD.present = true;
  SD.add("/", true);
  SD.add("/empty", true);
  SD.add("/books", true);
  SD.add("/books/livro.txt", false, "Livro da biblioteca");
  CardputerOS::handleKey('7');
  CardputerOS::handleEnter();
  assert(explorerPath == "/empty" && rowContains(105, "Pasta vazia"));
  CardputerOS::handleEnter();
  assert(screen == Screen::Explorer);
  CardputerOS::handleBack();
  CardputerOS::handleBack();
  CardputerOS::handleKey('1');
  assert(screen == Screen::Library && bookCount == 1);
  CardputerOS::handleEnter();
  assert(screen == Screen::Reader && rowContains(TEXT_Y, "Livro da biblioteca"));
  CardputerOS::handleBack();
  assert(screen == Screen::Library);
}
}  // namespace

int main() {
  testLandscapeSetup();
  testLauncherKeyboardShortcuts();
  testArrowNavigation();
  testSabemosRssParsing();
  testSabemosKeyboardSetup();
  testSabemosNavigation();
  testKeyboardTextInput();
  testKeyboardTextLimit();
  testAppNavigation();
  testSamplingSchedule();
  testImuFailuresAndRecovery();
  testBatteryFailuresAndZeroLevel();
  testReaderRegression();
  testExplorerAndSettings();
  testExplorerLimits();
  testExplorerEmptyAndReaderOrigins();
  std::puts("PASS: keyboard input, Sabemos RSS, Meshtastic navigation, sampling, sensor errors, reader regression");
}
