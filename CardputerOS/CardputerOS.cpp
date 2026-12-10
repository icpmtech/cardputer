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

enum class Screen { Menu, Library, Reader, Sensors, About };
struct AppEntry {
  const char* name;
  Screen screen;
};
constexpr AppEntry APPS[] = {
  {"Biblioteca", Screen::Library},
  {"Sensores", Screen::Sensors},
  {"Sobre", Screen::About},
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

void frame(const char* title, const char* footer) {
  auto& display = M5Cardputer.Display;
  display.fillScreen(BLACK);
  display.fillRect(0, 0, display.width(), 14, NAVY);
  display.setTextColor(WHITE, NAVY);
  display.setCursor(3, 3);
  display.print(title);
  display.setTextColor(WHITE, BLACK);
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
  frame("CARDPUTER OS", "W/S escolher   ENTER: abrir");
  auto& display = M5Cardputer.Display;
  for (int i = 0; i < APP_COUNT; ++i) {
    display.setCursor(8, 28 + i * 20);
    display.printf("%c %s", menuItem == i ? '>' : ' ', APPS[i].name);
  }
  display.setCursor(8, 100);
  display.print("Apps integradas para ADV");
}

void drawSensors() {
  auto& display = M5Cardputer.Display;
  display.fillRect(0, 18, display.width(), 100, BLACK);
  display.setTextColor(WHITE, BLACK);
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
    if (key == 'w' || key == 's') {
      menuItem = (menuItem + (key == 's' ? 1 : APP_COUNT - 1)) % APP_COUNT;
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
  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setTextFont(1);
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  drawMenu();
}

void loop() {
  M5Cardputer.update();
  if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
    Keyboard_Class::KeysState keys = M5Cardputer.Keyboard.keysState();
    if (keys.del) {
      handleBack();
    } else if (keys.enter) {
      handleEnter();
    } else {
      for (char key : keys.word) handleKey(key);
    }
  }
  updateSensors();
  delay(10);
}
