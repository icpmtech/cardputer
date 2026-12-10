#include <cassert>
#include <limits>

#include "../../CardputerOS/CardputerOS.cpp"

namespace {
void reset() {
  M5 = TestM5{};
  M5Cardputer = TestCardputer{};
  screen = Screen::Menu;
  menuItem = 0;
  sabemosPhase = SabemosPhase::Idle;
  sabemosItemCount = selectedSabemosItem = 0;
  std::memset(wifiSsid, 0, sizeof(wifiSsid));
  std::memset(wifiPassword, 0, sizeof(wifiPassword));
  std::memset(sabemosInput, 0, sizeof(sabemosInput));
  sabemosInputLength = 0;
  sabemosError[0] = '\0';
  meshtasticUiMode = MeshtasticUiMode::Overview;
  meshtasticTextLength = 0;
  meshtasticText[0] = '\0';
  meshtasticNotice[0] = '\0';
  meshtasticSelectedNode = 0;
  lastMeshtasticDraw = 0;
  lastImuRead = lastBatteryRead = 0;
  testMillis = 0;
  clearKeyboardText();
}

void openSensors() {
  handleKey('d');
  handleEnter();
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

void testLandscapeSetup() {
  reset();
  setup();
  assert(M5Cardputer.Display.width() == 240);
  assert(M5Cardputer.Display.height() == 135);
  assert(M5Cardputer.Display.rotation == 0);
}

void testLauncherKeyboardShortcuts() {
  reset();
  drawMenu();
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
  handleKey('d');
  assert(menuItem == 1 && screen == Screen::Menu);
  handleKey('a');
  assert(menuItem == 0 && screen == Screen::Menu);
  handleKey('s');
  assert(menuItem == 3);
  handleKey('d');
  assert(menuItem == 4);
  handleKey('w');
  assert(menuItem == 1);
  handleKey('a');
  assert(menuItem == 0);
  handleKey('d');
  handleKey('s');
  handleKey('d');
  assert(menuItem == 5);
  handleKey('w');
  assert(menuItem == 2);
  handleKey('s');
  assert(menuItem == 5);
  handleKey('3');
  assert(screen == Screen::About && menuItem == 2);
  handleBack();
  handleKey('2');
  assert(screen == Screen::Sensors && menuItem == 1);
  handleBack();
  handleKey('4');
  assert(screen == Screen::KeyboardTest && menuItem == 3);
  handleBack();
  handleKey('5');
  assert(screen == Screen::Sabemos && menuItem == 4);
  assert(sabemosPhase == SabemosPhase::EnterSsid);
  handleBack();
  handleKey('6');
  assert(screen == Screen::Meshtastic && menuItem == 5);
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
  handleEnter();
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
  handleEnter();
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
  handleKey('3');
  assert(screen == Screen::About);
  handleBack();
  handleKey('1');
  assert(screen == Screen::Library);
  assert(libraryMessage.length() > 0);
  handleBack();
  openSensors();
  assert(imuStatus == ImuStatus::Ready);
  assert(rowContains(46, "0.250") && rowContains(46, "2.00"));
  assert(rowContains(88, "3900 mV"));
  assert(rowContains(114, "Microfone MEMS") && rowContains(114, "inativo"));
  assert(rowContains(126, "BACKSPACE"));
  handleBack();
  testMillis = 5000;
  updateSensors();
  assert(M5.Imu.calls == 1 && M5.Power.voltageCalls == 1);
  handleKey('3');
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
  assert(rowContains(126, "BACKSPACE"));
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
  assert(batteryValid && rowContains(88, "~0%"));
  M5.Power.voltage = 0;
  testMillis = 1000;
  updateSensors();
  assert(!batteryValid && rowContains(88, "indisponivel"));
  assert(!rowContains(88, "0 mV"));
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
  assert(batteryValid && rowContains(88, "~60%"));
}

void testReaderRegression() {
  reset();
  screen = Screen::Reader;
  book = File(std::string(PAGE_COLUMNS * PAGE_ROWS, 'x') + "y");
  pageOffsets = {0};
  pageIndex = 0;
  drawPage();
  assert(hasNextPage && nextOffset == PAGE_COLUMNS * PAGE_ROWS);
  handleKey('d');
  assert(pageIndex == 1 && rowContains(TEXT_Y, "y") && !hasNextPage);
  handleKey('a');
  assert(pageIndex == 0 && hasNextPage);
  handleKey('d');
  assert(pageOffsets.size() == 2);
  handleBack();
  assert(screen == Screen::Library && !book);
}
}  // namespace

int main() {
  testLandscapeSetup();
  testLauncherKeyboardShortcuts();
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
  std::puts("PASS: keyboard input, Sabemos RSS, Meshtastic navigation, sampling, sensor errors, reader regression");
}
