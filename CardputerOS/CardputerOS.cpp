#include <Arduino.h>
#include <M5Cardputer.h>
#include <SD.h>
#include <SPI.h>
#include <cmath>
#include <vector>

namespace {
constexpr int SD_SCK = 40;
constexpr int SD_MISO = 39;
constexpr int SD_MOSI = 14;
constexpr int SD_CS = 12;
constexpr size_t MAX_BOOKS = 40;
constexpr size_t MAX_PAGES = 2048;
constexpr int PAGE_COLUMNS = 39;
constexpr int PAGE_ROWS = 11;
constexpr int TEXT_Y = 19;
constexpr int LINE_HEIGHT = 8;
constexpr uint32_t IMU_INTERVAL_MS = 200;
constexpr uint32_t BATTERY_INTERVAL_MS = 1000;
constexpr size_t KEYBOARD_TEXT_CAPACITY = 512;
constexpr int KEYBOARD_TEXT_VISIBLE_LINES = 8;
constexpr int KEYBOARD_TEXT_TOP = 38;
constexpr uint16_t UI_BACKGROUND = 0x0863;
constexpr uint16_t UI_SURFACE = 0x1947;
constexpr uint16_t UI_TILE = 0x29A9;
constexpr uint16_t UI_TASKBAR = 0x10A3;
constexpr uint16_t UI_ACCENT = 0x3C1E;
constexpr uint16_t UI_TEXT = 0xFFFF;
constexpr uint16_t UI_SUBTEXT = 0xCE79;

enum class Screen { Menu, Library, Reader, Sensors, About, KeyboardTest };
struct AppEntry {
  const char* name;
  Screen screen;
  char shortcut;
};
constexpr AppEntry APPS[] = {
  {"Biblioteca", Screen::Library, '1'},
  {"Sensores", Screen::Sensors, '2'},
  {"Sobre", Screen::About, '3'},
  {"Teclado", Screen::KeyboardTest, '4'},
};
constexpr int APP_COUNT = sizeof(APPS) / sizeof(APPS[0]);
enum class ImuStatus { Unavailable, NoData, Ready };

Screen screen = Screen::Menu;
String books[MAX_BOOKS];
size_t bookCount = 0;
size_t selectedBook = 0;
int menuItem = 0;
bool listTruncated = false;
String libraryMessage;
File book;
std::vector<uint32_t> pageOffsets;
size_t pageIndex = 0;
uint32_t nextOffset = 0;
bool hasNextPage = false;
ImuStatus imuStatus = ImuStatus::Unavailable;
m5::imu_data_t imuData = {};
bool batteryValid = false;
int batteryLevel = 0;
int batteryMillivolts = 0;
uint32_t lastImuRead = 0;
uint32_t lastBatteryRead = 0;
char keyboardText[KEYBOARD_TEXT_CAPACITY + 1] = {};
size_t keyboardTextLength = 0;
bool keyboardTextFull = false;
bool keyboardShift = false;
bool keyboardCtrl = false;
bool keyboardAlt = false;
bool keyboardFn = false;
bool keyboardOpt = false;

void handleEnter();
void handleBack();

void frame(const char* title, const char* footer) {
  auto& display = M5Cardputer.Display;
  display.fillScreen(UI_BACKGROUND);
  display.fillRect(0, 0, display.width(), 16, UI_SURFACE);
  display.fillRect(0, 16, display.width(), 2, UI_ACCENT);
  display.setTextColor(UI_TEXT, UI_SURFACE);
  display.setCursor(3, 3);
  display.print(title);
  display.fillRoundRect(4, display.height() - 18, display.width() - 8, 15, 7,
                        UI_TASKBAR);
  display.setTextColor(UI_TEXT, UI_TASKBAR);
  display.setCursor(3, display.height() - 9);
  display.print(footer);
}

String displayName(const String& name, size_t maxLength) {
  String result;
  for (size_t i = 0; i < name.length() && result.length() < maxLength; ++i) {
    unsigned char c = static_cast<unsigned char>(name[i]);
    if ((c & 0xC0) == 0x80) continue;
    result += (c >= 32 && c < 127) ? static_cast<char>(c) : '?';
  }
  return result;
}

void drawMenu() {
  frame("CARDPUTER OS", "1-4 abrir  WASD mover");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(8, 23);
  display.print("Escolhe uma app");
  for (int i = 0; i < APP_COUNT; ++i) {
    const int x = 6 + (i % 2) * 116;
    const int y = 34 + (i / 2) * 34;
    const uint16_t background = menuItem == i ? UI_ACCENT : UI_TILE;
    display.fillRoundRect(x, y, 112, 28, 7, background);
    display.fillRoundRect(x + 6, y + 7, 14, 14, 4,
                          menuItem == i ? UI_BACKGROUND : UI_ACCENT);
    display.setTextColor(menuItem == i ? UI_ACCENT : UI_TEXT,
                         menuItem == i ? UI_BACKGROUND : UI_ACCENT);
    display.setCursor(x + 11, y + 10);
    display.print(APPS[i].shortcut);
    display.setTextColor(UI_TEXT, background);
    display.setCursor(x + 25, y + 10);
    display.print(APPS[i].name);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(8, 103);
  display.print("WASD mover   Enter abrir");
}

void clearKeyboardText() {
  keyboardTextLength = 0;
  keyboardText[0] = '\0';
  keyboardTextFull = false;
  keyboardShift = keyboardCtrl = keyboardAlt = false;
  keyboardFn = keyboardOpt = false;
}

bool appendKeyboardCharacter(char character) {
  const unsigned char value = static_cast<unsigned char>(character);
  if (character != '\n' && character != '\t' && (value < 32 || value > 126)) {
    return false;
  }
  if (keyboardTextLength == KEYBOARD_TEXT_CAPACITY) {
    keyboardTextFull = true;
    return false;
  }
  keyboardText[keyboardTextLength++] = character;
  keyboardText[keyboardTextLength] = '\0';
  return true;
}

void eraseKeyboardCharacter() {
  if (keyboardTextLength == 0) return;
  keyboardText[--keyboardTextLength] = '\0';
  keyboardTextFull = false;
}

void drawKeyboardTest() {
  frame("TECLADO INTEGRADO", "FN+BACKSPACE: menu  BACKSPACE: apaga");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 20);
  display.printf("SHIFT:%c CTRL:%c ALT:%c FN:%c OPT:%c",
                 keyboardShift ? '+' : '-', keyboardCtrl ? '+' : '-',
                 keyboardAlt ? '+' : '-', keyboardFn ? '+' : '-',
                 keyboardOpt ? '+' : '-');
  display.setCursor(3, 29);
  display.print("ENTER: nova linha  TAB: recuo");

  const int columns = (display.width() - 6) / 6;
  size_t totalLines = 1;
  int column = 0;
  for (size_t i = 0; i < keyboardTextLength; ++i) {
    const char character = keyboardText[i];
    if (character == '\n') {
      ++totalLines;
      column = 0;
      continue;
    }
    const int spaces = character == '\t' ? 4 - column % 4 : 1;
    for (int space = 0; space < spaces; ++space) {
      if (column == columns) {
        ++totalLines;
        column = 0;
      }
      ++column;
    }
  }
  const size_t firstVisibleLine =
    totalLines > KEYBOARD_TEXT_VISIBLE_LINES
      ? totalLines - KEYBOARD_TEXT_VISIBLE_LINES
      : 0;

  if (keyboardTextLength == 0) {
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, KEYBOARD_TEXT_TOP);
    display.print("Escreve aqui com as teclas.");
  } else {
    size_t line = 0;
    column = 0;
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
    for (size_t i = 0; i < keyboardTextLength; ++i) {
      const char character = keyboardText[i];
      if (character == '\n') {
        ++line;
        column = 0;
        continue;
      }
      const int spaces = character == '\t' ? 4 - column % 4 : 1;
      for (int space = 0; space < spaces; ++space) {
        if (column == columns) {
          ++line;
          column = 0;
        }
        if (line >= firstVisibleLine &&
            line < firstVisibleLine + KEYBOARD_TEXT_VISIBLE_LINES) {
          display.setCursor(3 + column * 6,
                           KEYBOARD_TEXT_TOP +
                             static_cast<int>(line - firstVisibleLine) * LINE_HEIGHT);
          display.write(character == '\t' ? ' ' :
                        static_cast<unsigned char>(character));
        }
        ++column;
      }
    }
  }

  display.setTextColor(keyboardTextFull ? UI_ACCENT : UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 104);
  display.printf("%u/%u caracteres%s",
                 static_cast<unsigned>(keyboardTextLength),
                 static_cast<unsigned>(KEYBOARD_TEXT_CAPACITY),
                 keyboardTextFull ? " - limite atingido" : "");
}

void handleKeyboardTestInput(const Keyboard_Class::KeysState& keys) {
  keyboardShift = keys.shift;
  keyboardCtrl = keys.ctrl;
  keyboardAlt = keys.alt;
  keyboardFn = keys.fn;
  keyboardOpt = keys.opt;
  for (char character : keys.word) appendKeyboardCharacter(character);
  if (keys.tab) appendKeyboardCharacter('\t');
  if (keys.del) eraseKeyboardCharacter();
  if (keys.enter) appendKeyboardCharacter('\n');
  drawKeyboardTest();
}

void processKeyboardTestKeys(const Keyboard_Class::KeysState& keys) {
  if (keys.fn && keys.del) {
    handleBack();
    return;
  }
  handleKeyboardTestInput(keys);
}

void drawSensors() {
  auto& display = M5Cardputer.Display;
  display.fillRect(0, 18, display.width(), 100, UI_BACKGROUND);
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 20);
  display.print("IMU BMI270 (6 eixos)");
  if (imuStatus == ImuStatus::Ready) {
    display.setCursor(3, 34);
    display.print("Eixo    Acc(g)    Giro(dps)");
    const char* axes[] = {"X", "Y", "Z"};
    for (int i = 0; i < 3; ++i) {
      display.setCursor(3, 46 + i * 12);
      display.printf("%s   %8.3f    %8.2f", axes[i],
                     imuData.accel.value[i], imuData.gyro.value[i]);
    }
  } else {
    display.setCursor(3, 34);
    display.print(imuStatus == ImuStatus::Unavailable
                    ? "IMU nao detetada"
                    : "Sem amostra valida");
    display.setCursor(3, 48);
    display.print("Verifique o modelo e reinicie.");
  }
  display.setCursor(3, 88);
  if (batteryValid) {
    display.printf("Bateria ~%d%%  %d mV", batteryLevel, batteryMillivolts);
    display.setCursor(3, 100);
    display.print("Nivel estimado pela tensao");
  } else {
    display.print("Bateria indisponivel");
  }
  display.setCursor(3, 114);
  display.print("Microfone MEMS: integrado, inativo");
}

void updateSensors(bool force = false) {
  if (screen != Screen::Sensors) return;
  const uint32_t now = millis();
  bool redraw = false;
  if (force || static_cast<uint32_t>(now - lastImuRead) >= IMU_INTERVAL_MS) {
    lastImuRead = now;
    imuStatus = ImuStatus::Unavailable;
    if (M5.Imu.isEnabled()) {
      constexpr int required = m5::IMU_Class::sensor_mask_accel |
                               m5::IMU_Class::sensor_mask_gyro;
      const int updated = M5.Imu.update();
      imuStatus = ImuStatus::NoData;
      if ((updated & required) == required) {
        imuData = M5.Imu.getImuData();
        bool valid = true;
        for (int i = 0; i < 3; ++i) {
          valid = valid && std::isfinite(imuData.accel.value[i]) &&
                  std::isfinite(imuData.gyro.value[i]);
        }
        if (valid) imuStatus = ImuStatus::Ready;
      }
    }
    redraw = true;
  }
  if (force || static_cast<uint32_t>(now - lastBatteryRead) >= BATTERY_INTERVAL_MS) {
    lastBatteryRead = now;
    batteryMillivolts = M5.Power.getBatteryVoltage();
    batteryLevel = M5.Power.getBatteryLevel();
    batteryValid = batteryMillivolts > 0 && batteryLevel >= 0 && batteryLevel <= 100;
    redraw = true;
  }
  if (redraw) drawSensors();
}

bool isTextFile(const String& name) {
  if (name.length() < 4) return false;
  String extension = name.substring(name.length() - 4);
  extension.toLowerCase();
  return extension == ".txt";
}

void loadLibrary() {
  bookCount = 0;
  selectedBook = 0;
  listTruncated = false;
  libraryMessage = "";
  SD.end();
  if (!SD.begin(SD_CS, SPI, 25000000) || SD.cardType() == CARD_NONE) {
    libraryMessage = "Falha no microSD. Insira e prima R.";
    return;
  }

  File directory = SD.open("/books");
  if (!directory || !directory.isDirectory()) {
    libraryMessage = "Crie a pasta /books no microSD.";
    return;
  }
  File entry = directory.openNextFile();
  while (entry) {
    String name = entry.name();
    int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);
    if (!entry.isDirectory() && isTextFile(name)) {
      if (bookCount == MAX_BOOKS) {
        listTruncated = true;
        entry.close();
        break;
      }
      books[bookCount++] = name;
    }
    entry.close();
    entry = directory.openNextFile();
  }
  directory.close();
  if (bookCount == 0) libraryMessage = "Sem ficheiros TXT em /books.";
}

void drawLibrary() {
  frame("BIBLIOTECA", "W/S: mover ENTER: ler R: atualizar");
  auto& display = M5Cardputer.Display;
  if (libraryMessage.length()) {
    display.setCursor(3, 28);
    display.print(libraryMessage);
    display.setCursor(3, 48);
    display.print("BACKSPACE: menu");
    return;
  }
  size_t first = (selectedBook / 9) * 9;
  for (size_t i = first; i < bookCount && i < first + 9; ++i) {
    display.setCursor(3, TEXT_Y + static_cast<int>(i - first) * 10);
    display.print(i == selectedBook ? "> " : "  ");
    display.print(displayName(books[i], 34));
  }
  if (listTruncated) {
    display.setCursor(3, 111);
    display.print("Limite: primeiros 40 livros");
  }
}

void readerError(const char* message) {
  frame("ERRO DE LEITURA", "BACKSPACE: biblioteca");
  M5Cardputer.Display.setCursor(3, 28);
  M5Cardputer.Display.print(message);
  hasNextPage = false;
}

void drawPage() {
  char title[40];
  snprintf(title, sizeof(title), "LIVRO %u", static_cast<unsigned>(pageIndex + 1));
  frame(title, "A/D: pagina  BACKSPACE: voltar");
  if (!book || !book.seek(pageOffsets[pageIndex])) {
    readerError("Nao foi possivel aceder ao livro.");
    return;
  }

  auto& display = M5Cardputer.Display;
  int row = 0;
  int column = 0;
  while (row < PAGE_ROWS && book.available()) {
    uint32_t position = book.position();
    int byteRead = book.read();
    if (byteRead < 0) {
      readerError("Falha ao ler o microSD.");
      return;
    }
    unsigned char c = static_cast<unsigned char>(byteRead);
    if (c == '\r' || (c & 0xC0) == 0x80) continue;
    if (c == '\n') {
      ++row;
      column = 0;
      continue;
    }
    if (column == PAGE_COLUMNS) {
      ++row;
      column = 0;
      if (row == PAGE_ROWS) {
        if (!book.seek(position)) {
          readerError("Falha ao posicionar o livro.");
          return;
        }
        break;
      }
    }
    display.setCursor(3 + column * 6, TEXT_Y + row * LINE_HEIGHT);
    display.write((c >= 32 && c < 127) ? c : '?');
    ++column;
  }
  nextOffset = book.position();
  hasNextPage = book.available() > 0;
}

void openBook() {
  String path = "/books/" + books[selectedBook];
  book = SD.open(path.c_str(), FILE_READ);
  if (!book || book.isDirectory()) {
    libraryMessage = "Nao foi possivel abrir o livro.";
    drawLibrary();
    return;
  }
  pageOffsets.clear();
  pageOffsets.push_back(0);
  pageIndex = 0;
  screen = Screen::Reader;
  drawPage();
}

void drawAbout() {
  frame("SOBRE", "BACKSPACE: menu");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 27);
  display.print("Cardputer OS - v0.2");
  display.setCursor(3, 43);
  display.print("Apps: livros e sensores.");
  display.setCursor(3, 59);
  display.print("Firmware para Cardputer ADV.");
}

void nextPage() {
  if (!hasNextPage) return;
  if (pageIndex + 1 == pageOffsets.size()) {
    if (pageOffsets.size() == MAX_PAGES) {
      readerError("Limite de 2048 paginas atingido.");
      return;
    }
    pageOffsets.push_back(nextOffset);
  }
  ++pageIndex;
  drawPage();
}

void handleKey(char key) {
  if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
  if (screen == Screen::Menu) {
    if (key >= '1' && key < '1' + APP_COUNT) {
      menuItem = key - '1';
      handleEnter();
    } else if (key == 'w' || key == 'a' || key == 's' || key == 'd') {
      if (key == 'w') {
        menuItem = (menuItem + APP_COUNT - 2) % APP_COUNT;
      } else if (key == 's') {
        menuItem = (menuItem + 2) % APP_COUNT;
      } else {
        menuItem = menuItem % 2 == 0 ? menuItem + 1 : menuItem - 1;
      }
      drawMenu();
    }
  } else if (screen == Screen::Library) {
    if (key == 'r') {
      loadLibrary();
      drawLibrary();
    } else if (bookCount && !libraryMessage.length() && key == 'w' && selectedBook > 0) {
      --selectedBook;
      drawLibrary();
    } else if (bookCount && !libraryMessage.length() && key == 's' && selectedBook + 1 < bookCount) {
      ++selectedBook;
      drawLibrary();
    }
  } else if (screen == Screen::Reader) {
    if (key == 'a' && pageIndex > 0) {
      --pageIndex;
      drawPage();
    } else if (key == 'd') {
      nextPage();
    }
  }
}

void handleEnter() {
  if (screen == Screen::Menu) {
    screen = APPS[menuItem].screen;
    if (screen == Screen::Library) {
      loadLibrary();
      drawLibrary();
    } else if (screen == Screen::Sensors) {
      frame("SENSORES", "BACKSPACE: menu");
      updateSensors(true);
    } else if (screen == Screen::KeyboardTest) {
      clearKeyboardText();
      drawKeyboardTest();
    } else {
      drawAbout();
    }
  } else if (screen == Screen::Library && bookCount && !libraryMessage.length()) {
    openBook();
  }
}

void handleBack() {
  if (screen == Screen::Reader) {
    book.close();
    screen = Screen::Library;
    drawLibrary();
  } else if (screen != Screen::Menu) {
    screen = Screen::Menu;
    drawMenu();
  }
}
}  // namespace

void setup() {
  auto config = M5.config();
  config.internal_imu = true;
  config.external_imu = false;
  M5Cardputer.begin(config, true);
  M5Cardputer.Display.setRotation(0);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setTextFont(1);
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  drawMenu();
}

void loop() {
  M5Cardputer.update();
  if (M5Cardputer.Keyboard.isChange()) {
    const bool pressed = M5Cardputer.Keyboard.isPressed();
    Keyboard_Class::KeysState keys = M5Cardputer.Keyboard.keysState();
    if (screen == Screen::KeyboardTest) {
      processKeyboardTestKeys(keys);
    } else if (pressed && keys.del) {
      handleBack();
    } else if (pressed && keys.enter) {
      handleEnter();
    } else if (pressed) {
      for (char key : keys.word) handleKey(key);
    }
  }
  updateSensors();
  delay(10);
}
