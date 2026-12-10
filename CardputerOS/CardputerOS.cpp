#include <Arduino.h>
#include <M5Cardputer.h>
#include "MeshtasticApp.h"
#include <SD.h>
#include <SPI.h>
#include <cmath>
#include <cstring>
#include <vector>

#ifdef ARDUINO
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <time.h>
#endif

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
constexpr size_t MAX_SABEMOS_ITEMS = 8;
constexpr size_t SABEMOS_TITLE_CAPACITY = 120;
constexpr size_t SABEMOS_DESCRIPTION_CAPACITY = 256;
constexpr size_t SABEMOS_CATEGORY_CAPACITY = 24;
constexpr size_t SABEMOS_AUTHOR_CAPACITY = 40;
constexpr size_t WIFI_SSID_CAPACITY = 32;
constexpr size_t WIFI_PASSWORD_CAPACITY = 63;
constexpr size_t SABEMOS_INPUT_CAPACITY = WIFI_PASSWORD_CAPACITY;
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000;
constexpr uint32_t TIME_SYNC_TIMEOUT_MS = 20000;
constexpr uint16_t UI_BACKGROUND = 0x0863;
constexpr uint16_t UI_SURFACE = 0x1947;
constexpr uint16_t UI_TILE = 0x29A9;
constexpr uint16_t UI_TASKBAR = 0x10A3;
constexpr uint16_t UI_ACCENT = 0x3C1E;
constexpr uint16_t UI_TEXT = 0xFFFF;
constexpr uint16_t UI_SUBTEXT = 0xCE79;

enum class Screen {
  Menu,
  Library,
  Reader,
  Sensors,
  About,
  KeyboardTest,
  Sabemos,
  Meshtastic
};
enum class MeshtasticUiMode { Overview, Compose, Confirm };
enum class SabemosPhase {
  Idle,
  EnterSsid,
  EnterPassword,
  Connecting,
  SyncingTime,
  Fetching,
  List,
  Article,
  Error
};
struct SabemosItem {
  char title[SABEMOS_TITLE_CAPACITY];
  char description[SABEMOS_DESCRIPTION_CAPACITY];
  char category[SABEMOS_CATEGORY_CAPACITY];
  char author[SABEMOS_AUTHOR_CAPACITY];
};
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
  {"Sabemos", Screen::Sabemos, '5'},
  {"Meshtastic", Screen::Meshtastic, '6'},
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
SabemosPhase sabemosPhase = SabemosPhase::Idle;
SabemosItem sabemosItems[MAX_SABEMOS_ITEMS] = {};
size_t sabemosItemCount = 0;
size_t selectedSabemosItem = 0;
size_t articleScrollLine = 0;
char wifiSsid[WIFI_SSID_CAPACITY + 1] = {};
char wifiPassword[WIFI_PASSWORD_CAPACITY + 1] = {};
char sabemosInput[SABEMOS_INPUT_CAPACITY + 1] = {};
size_t sabemosInputLength = 0;
#ifdef ARDUINO
uint32_t sabemosPhaseStarted = 0;
#endif
char sabemosError[72] = {};
#ifdef ARDUINO
portMUX_TYPE sabemosFetchMux = portMUX_INITIALIZER_UNLOCKED;
bool sabemosFetchFinished = false;
bool sabemosFetchSucceeded = false;
char sabemosFetchError[72] = {};
#endif
constexpr size_t MESHTASTIC_TEXT_CAPACITY = 80;
MeshtasticUiMode meshtasticUiMode = MeshtasticUiMode::Overview;
char meshtasticText[MESHTASTIC_TEXT_CAPACITY + 1] = {};
size_t meshtasticTextLength = 0;
char meshtasticNotice[72] = {};
uint32_t meshtasticNoticeUntil = 0;
size_t meshtasticSelectedNode = 0;
uint32_t lastMeshtasticDraw = 0;

void handleEnter();
void handleBack();
void startSabemosConnection();
void updateSabemos();
void drawSabemos();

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

char* feedCodepoint(uint32_t codepoint) {
  static char character[4];
  character[0] = '\0';
  if (codepoint >= ' ' && codepoint <= '~') {
    character[0] = static_cast<char>(codepoint);
  } else if ((codepoint >= 0x00C0 && codepoint <= 0x00C5) ||
             (codepoint >= 0x00E0 && codepoint <= 0x00E5)) {
    character[0] = codepoint < 0x00D0 ? 'A' : 'a';
  } else if (codepoint == 0x00C7 || codepoint == 0x00E7) {
    character[0] = codepoint == 0x00C7 ? 'C' : 'c';
  } else if ((codepoint >= 0x00C8 && codepoint <= 0x00CB) ||
             (codepoint >= 0x00E8 && codepoint <= 0x00EB)) {
    character[0] = codepoint < 0x00D0 ? 'E' : 'e';
  } else if ((codepoint >= 0x00CC && codepoint <= 0x00CF) ||
             (codepoint >= 0x00EC && codepoint <= 0x00EF)) {
    character[0] = codepoint < 0x00D0 ? 'I' : 'i';
  } else if (codepoint == 0x00D1 || codepoint == 0x00F1) {
    character[0] = codepoint == 0x00D1 ? 'N' : 'n';
  } else if ((codepoint >= 0x00D2 && codepoint <= 0x00D6) ||
             (codepoint >= 0x00F2 && codepoint <= 0x00F6)) {
    character[0] = codepoint < 0x00E0 ? 'O' : 'o';
  } else if ((codepoint >= 0x00D9 && codepoint <= 0x00DC) ||
             (codepoint >= 0x00F9 && codepoint <= 0x00FC)) {
    character[0] = codepoint < 0x00E0 ? 'U' : 'u';
  } else if (codepoint == 0x00DD || codepoint == 0x00FD ||
             codepoint == 0x00FF) {
    character[0] = codepoint == 0x00DD ? 'Y' : 'y';
  } else if (codepoint == 0x2018 || codepoint == 0x2019 ||
             codepoint == 0x201A || codepoint == 0x2032) {
    character[0] = '\'';
  } else if (codepoint == 0x201C || codepoint == 0x201D ||
             codepoint == 0x201E || codepoint == 0x2033) {
    character[0] = '"';
  } else if (codepoint == 0x2013 || codepoint == 0x2014 ||
             codepoint == 0x2212) {
    character[0] = '-';
  } else if (codepoint == 0x2026) {
    character[0] = '.';
    character[1] = '.';
    character[2] = '.';
  } else if (codepoint == 0x20AC) {
    character[0] = 'E';
    character[1] = 'U';
    character[2] = 'R';
  } else {
    character[0] = ' ';
  }
  return character;
}

bool decodeFeedEntity(const char* text, size_t length, size_t& consumed,
                      char* output) {
  consumed = 0;
  const struct Entity {
    const char* encoded;
    const char* decoded;
  } entities[] = {
    {"&amp;", "&"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&#39;", "'"},
    {"&lt;", "<"}, {"&gt;", ">"}, {"&nbsp;", " "}, {"&ndash;", "-"},
    {"&mdash;", "-"}, {"&hellip;", "..."}, {"&agrave;", "a"},
    {"&aacute;", "a"}, {"&acirc;", "a"}, {"&atilde;", "a"},
    {"&auml;", "a"}, {"&ccedil;", "c"}, {"&egrave;", "e"},
    {"&eacute;", "e"}, {"&ecirc;", "e"}, {"&euml;", "e"},
    {"&igrave;", "i"}, {"&iacute;", "i"}, {"&icirc;", "i"},
    {"&iuml;", "i"}, {"&ntilde;", "n"}, {"&ograve;", "o"},
    {"&oacute;", "o"}, {"&ocirc;", "o"}, {"&otilde;", "o"},
    {"&ouml;", "o"}, {"&ugrave;", "u"}, {"&uacute;", "u"},
    {"&ucirc;", "u"}, {"&uuml;", "u"}, {"&Agrave;", "A"},
    {"&Aacute;", "A"}, {"&Acirc;", "A"}, {"&Atilde;", "A"},
    {"&Ccedil;", "C"}, {"&Egrave;", "E"}, {"&Eacute;", "E"},
    {"&Ecirc;", "E"}, {"&Iacute;", "I"}, {"&Oacute;", "O"},
    {"&Ocirc;", "O"}, {"&Otilde;", "O"}, {"&Uacute;", "U"},
  };
  for (const Entity& entity : entities) {
    const size_t size = std::strlen(entity.encoded);
    if (length >= size && std::memcmp(text, entity.encoded, size) == 0) {
      std::strcpy(output, entity.decoded);
      consumed = size;
      return true;
    }
  }

  if (length < 4 || text[0] != '&' || text[1] != '#') return false;
  size_t end = 2;
  bool hexadecimal = false;
  if (end < length && (text[end] == 'x' || text[end] == 'X')) {
    hexadecimal = true;
    ++end;
  }
  const size_t digits = end;
  uint32_t codepoint = 0;
  while (end < length && text[end] != ';') {
    const char c = text[end];
    unsigned digit;
    if (c >= '0' && c <= '9') digit = c - '0';
    else if (hexadecimal && c >= 'a' && c <= 'f') digit = c - 'a' + 10;
    else if (hexadecimal && c >= 'A' && c <= 'F') digit = c - 'A' + 10;
    else return false;
    const uint32_t base = hexadecimal ? 16 : 10;
    if (codepoint > (0x10FFFF - digit) / base) return false;
    codepoint = codepoint * base + digit;
    ++end;
  }
  if (end == digits || end >= length || text[end] != ';') return false;
  std::strcpy(output, feedCodepoint(codepoint));
  consumed = end + 1;
  return true;
}

void copyFeedText(const char* source, size_t length, char* destination,
                  size_t capacity) {
  size_t written = 0;
  for (size_t i = 0; i < length && written + 1 < capacity;) {
    char mapped[4] = {};
    size_t consumed = 1;
    const unsigned char first = static_cast<unsigned char>(source[i]);
    if (first == '&' &&
        decodeFeedEntity(source + i, length - i, consumed, mapped)) {
      i += consumed;
    } else if (first < 0x80) {
      mapped[0] = first >= 32 && first <= 126 ? static_cast<char>(first) : ' ';
      ++i;
    } else {
      uint32_t codepoint = 0;
      if ((first & 0xE0) == 0xC0 && i + 1 < length) {
        codepoint = ((first & 0x1F) << 6) |
                    (static_cast<unsigned char>(source[i + 1]) & 0x3F);
        consumed = 2;
      } else if ((first & 0xF0) == 0xE0 && i + 2 < length) {
        codepoint = ((first & 0x0F) << 12) |
                    ((static_cast<unsigned char>(source[i + 1]) & 0x3F) << 6) |
                    (static_cast<unsigned char>(source[i + 2]) & 0x3F);
        consumed = 3;
      } else {
        codepoint = ' ';
      }
      std::strcpy(mapped, feedCodepoint(codepoint));
      i += consumed;
    }

    for (size_t j = 0; mapped[j] && written + 1 < capacity; ++j) {
      if (mapped[j] == ' ' && (written == 0 || destination[written - 1] == ' ')) {
        continue;
      }
      destination[written++] = mapped[j];
    }
  }
  while (written && destination[written - 1] == ' ') --written;
  destination[written] = '\0';
}

bool extractFeedTag(const char* start, const char* end, const char* tag,
                    char* destination, size_t capacity) {
  char opening[32];
  char closing[36];
  std::snprintf(opening, sizeof(opening), "<%s>", tag);
  std::snprintf(closing, sizeof(closing), "</%s>", tag);
  const char* content = std::strstr(start, opening);
  if (!content || content >= end) return false;
  content += std::strlen(opening);
  const char* contentEnd = std::strstr(content, closing);
  if (!contentEnd || contentEnd > end) return false;
  copyFeedText(content, static_cast<size_t>(contentEnd - content), destination,
               capacity);
  return true;
}

size_t parseSabemosRss(const char* xml, SabemosItem* items, size_t capacity) {
  if (!xml || !items || capacity == 0) return 0;
  size_t count = 0;
  const char* item = xml;
  while (count < capacity && (item = std::strstr(item, "<item>")) != nullptr) {
    const char* end = std::strstr(item, "</item>");
    if (!end) break;
    SabemosItem parsed = {};
    const bool hasTitle = extractFeedTag(item, end, "title", parsed.title,
                                         sizeof(parsed.title));
    if (hasTitle && parsed.title[0]) {
      extractFeedTag(item, end, "description", parsed.description,
                     sizeof(parsed.description));
      extractFeedTag(item, end, "category", parsed.category,
                     sizeof(parsed.category));
      extractFeedTag(item, end, "dc:creator", parsed.author,
                     sizeof(parsed.author));
      items[count++] = parsed;
    }
    item = end + std::strlen("</item>");
  }
  return count;
}

void drawAppIcon(int appIndex, int x, int y, uint16_t color) {
  auto& display = M5Cardputer.Display;
  if (appIndex == 0) {
    display.fillRoundRect(x + 1, y + 2, 7, 11, 2, color);
    display.fillRoundRect(x + 8, y + 2, 7, 11, 2, color);
    display.fillRect(x + 7, y + 3, 2, 9, UI_BACKGROUND);
  } else if (appIndex == 1) {
    display.fillRoundRect(x + 2, y + 1, 12, 3, 1, color);
    display.fillRoundRect(x + 5, y + 5, 6, 5, 2, color);
    display.fillRoundRect(x + 2, y + 11, 12, 3, 1, color);
  } else if (appIndex == 2) {
    display.fillRoundRect(x + 3, y + 1, 10, 13, 2, color);
    display.fillRect(x + 5, y + 4, 6, 1, UI_BACKGROUND);
    display.fillRect(x + 5, y + 7, 6, 1, UI_BACKGROUND);
    display.fillRect(x + 5, y + 10, 4, 1, UI_BACKGROUND);
  } else if (appIndex == 3) {
    for (int row = 0; row < 3; ++row) {
      for (int column = 0; column < 4; ++column) {
        display.fillRoundRect(x + column * 4, y + 2 + row * 4, 3, 3, 1,
                              color);
      }
    }
  } else if (appIndex == 4) {
    display.fillRoundRect(x + 2, y + 1, 12, 13, 2, color);
    display.fillRect(x + 4, y + 4, 8, 1, UI_BACKGROUND);
    display.fillRect(x + 4, y + 7, 5, 1, UI_BACKGROUND);
    display.fillRect(x + 4, y + 10, 7, 1, UI_BACKGROUND);
  } else {
    display.fillRoundRect(x + 7, y + 2, 3, 3, 1, color);
    display.fillRoundRect(x + 7, y + 7, 3, 7, 1, color);
    display.fillRect(x + 3, y + 4, 2, 2, color);
    display.fillRect(x + 12, y + 4, 2, 2, color);
  }
}

void drawMenu() {
  frame("CARDPUTER OS", "1-6 abrir  WASD mover");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(8, 23);
  display.print("Escolhe uma app");
  for (int i = 0; i < APP_COUNT; ++i) {
    const int x = 4 + (i % 3) * 78;
    const int y = 33 + (i / 3) * 36;
    const uint16_t background = menuItem == i ? UI_ACCENT : UI_TILE;
    display.fillRoundRect(x, y, 76, 32, 7, background);
    drawAppIcon(i, x + 30, y + 2,
                menuItem == i ? UI_BACKGROUND : UI_ACCENT);
    display.setTextColor(UI_TEXT, background);
    display.setCursor(x + 5, y + 21);
    display.print(APPS[i].name);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(8, 104);
  display.print("WASD mover   ENTER abrir");
}

int wrapSabemosText(const char* text, char lines[][40], int capacity) {
  if (!text || !text[0] || capacity <= 0) return 0;
  int lineCount = 1;
  int column = 0;
  lines[0][0] = '\0';
  const char* cursor = text;
  while (*cursor && lineCount <= capacity) {
    while (*cursor == ' ') ++cursor;
    if (!*cursor) break;
    const char* word = cursor;
    while (*cursor && *cursor != ' ') ++cursor;
    const int wordLength = static_cast<int>(cursor - word);
    if (wordLength > 39) {
      for (int i = 0; i < wordLength; ++i) {
        if (column == 39) {
          ++lineCount;
          if (lineCount > capacity) return capacity;
          column = 0;
          lines[lineCount - 1][0] = '\0';
        }
        lines[lineCount - 1][column++] = word[i];
        lines[lineCount - 1][column] = '\0';
      }
      continue;
    }
    const int required = wordLength + (column ? 1 : 0);
    if (column && column + required > 39) {
      ++lineCount;
      if (lineCount > capacity) return capacity;
      column = 0;
      lines[lineCount - 1][0] = '\0';
    }
    if (column) lines[lineCount - 1][column++] = ' ';
    for (int i = 0; i < wordLength; ++i) {
      lines[lineCount - 1][column++] = word[i];
    }
    lines[lineCount - 1][column] = '\0';
  }
  return lineCount > capacity ? capacity : lineCount;
}

void drawSabemosSetup() {
  const bool passwordEntry = sabemosPhase == SabemosPhase::EnterPassword;
  frame(passwordEntry ? "SABEMOS | PALAVRA-PASSE" : "SABEMOS | WI-FI",
        "ENTER: continuar  BACKSPACE: apagar");
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 25);
  display.print(passwordEntry ? "Palavra-passe (fica so na RAM):"
                              : "Nome da rede Wi-Fi (SSID):");
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 43);
  if (passwordEntry) {
    for (size_t i = 0; i < sabemosInputLength; ++i) display.print("*");
  } else {
    display.print(sabemosInput);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 66);
  display.print("Credenciais apagadas ao reiniciar.");
  display.setCursor(3, 82);
  MeshtasticApp::Status meshStatus = {};
  if (MeshtasticApp::getStatus(meshStatus) &&
      meshStatus.bluetoothEnabled) {
    display.print("Wi-Fi desliga BLE ate reiniciar.");
  } else {
    display.print("Teclado integrado: escreve aqui.");
  }
  if (sabemosError[0]) {
    display.setTextColor(UI_ACCENT, UI_BACKGROUND);
    display.setCursor(3, 98);
    display.print(sabemosError);
  }
}

void drawSabemosList() {
  frame("SABEMOS | NOTICIAS", "W/S mover ENTER ler R atualizar C Wi-Fi");
  auto& display = M5Cardputer.Display;
  if (!sabemosItemCount) {
    display.setCursor(3, 34);
    display.print("O feed nao tem noticias.");
    return;
  }
  const size_t first = selectedSabemosItem >= 8 ? selectedSabemosItem - 7 : 0;
  for (size_t i = first; i < sabemosItemCount && i < first + 8; ++i) {
    char title[38];
    std::snprintf(title, sizeof(title), "%.36s", sabemosItems[i].title);
    display.setTextColor(i == selectedSabemosItem ? UI_ACCENT : UI_TEXT,
                         UI_BACKGROUND);
    display.setCursor(3, 22 + static_cast<int>(i - first) * 11);
    display.print(i == selectedSabemosItem ? "> " : "  ");
    display.print(title);
  }
}

void drawSabemosArticle() {
  frame("SABEMOS | NOTICIA", "W/S resumo C Wi-Fi BACKSPACE voltar");
  if (selectedSabemosItem >= sabemosItemCount) return;
  auto& display = M5Cardputer.Display;
  char titleLines[4][40] = {};
  const int titleCount =
    wrapSabemosText(sabemosItems[selectedSabemosItem].title, titleLines, 3);
  int y = 20;
  for (int i = 0; i < titleCount && i < 2; ++i) {
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, y);
    display.print(titleLines[i]);
    y += LINE_HEIGHT;
  }

  char metadata[40];
  if (sabemosItems[selectedSabemosItem].author[0] &&
      sabemosItems[selectedSabemosItem].category[0]) {
    std::snprintf(metadata, sizeof(metadata), "%.17s | %.17s",
                  sabemosItems[selectedSabemosItem].category,
                  sabemosItems[selectedSabemosItem].author);
  } else if (sabemosItems[selectedSabemosItem].author[0]) {
    std::snprintf(metadata, sizeof(metadata), "%.38s",
                  sabemosItems[selectedSabemosItem].author);
  } else {
    std::snprintf(metadata, sizeof(metadata), "%.38s",
                  sabemosItems[selectedSabemosItem].category);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 38);
  display.print(metadata);

  char summaryLines[12][40] = {};
  const int summaryCount = wrapSabemosText(
    sabemosItems[selectedSabemosItem].description, summaryLines, 12);
  const size_t maxScroll = summaryCount > 7 ? summaryCount - 7 : 0;
  if (articleScrollLine > maxScroll) articleScrollLine = maxScroll;
  for (int row = 0; row < 7; ++row) {
    const size_t line = articleScrollLine + static_cast<size_t>(row);
    if (line >= static_cast<size_t>(summaryCount)) break;
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
    display.setCursor(3, 49 + row * LINE_HEIGHT);
    display.print(summaryLines[line]);
  }
}

void drawSabemos() {
  if (sabemosPhase == SabemosPhase::EnterSsid ||
      sabemosPhase == SabemosPhase::EnterPassword) {
    drawSabemosSetup();
  } else if (sabemosPhase == SabemosPhase::List) {
    drawSabemosList();
  } else if (sabemosPhase == SabemosPhase::Article) {
    drawSabemosArticle();
  } else if (sabemosPhase == SabemosPhase::Error) {
    frame("SABEMOS | ERRO", "R: tentar  C: Wi-Fi  Backspace: menu");
    M5Cardputer.Display.setCursor(3, 31);
    M5Cardputer.Display.print(sabemosError);
  } else {
    frame("SABEMOS | A LIGAR", "BACKSPACE: voltar");
    M5Cardputer.Display.setCursor(3, 38);
    if (sabemosPhase == SabemosPhase::Connecting) {
      M5Cardputer.Display.print("A ligar a rede Wi-Fi...");
    } else if (sabemosPhase == SabemosPhase::SyncingTime) {
      M5Cardputer.Display.print("A sincronizar a hora...");
    } else if (sabemosPhase == SabemosPhase::Fetching) {
      M5Cardputer.Display.print("A carregar noticias...");
    } else {
      M5Cardputer.Display.print("Configure a rede Wi-Fi.");
    }
  }
}

#ifdef ARDUINO
const char SABEMOS_ROOT_CA[] =
  "-----BEGIN CERTIFICATE-----\n"
  "MIIB3DCCAYOgAwIBAgINAgPlfvU/k/2lCSGypjAKBggqhkjOPQQDAjBQMSQwIgYD\n"
  "VQQLExtHbG9iYWxTaWduIEVDQyBSb290IENBIC0gUjQxEzARBgNVBAoTCkdsb2Jh\n"
  "bFNpZ24xEzARBgNVBAMTCkdsb2JhbFNpZ24wHhcNMTIxMTEzMDAwMDAwWhcNMzgw\n"
  "MTE5MDMxNDA3WjBQMSQwIgYDVQQLExtHbG9iYWxTaWduIEVDQyBSb290IENBIC0g\n"
  "UjQxEzARBgNVBAoTCkdsb2JhbFNpZ24xEzARBgNVBAMTCkdsb2JhbFNpZ24wWTAT\n"
  "BgcqhkjOPQIBBggqhkjOPQMBBwNCAAS4xnnTj2wlDp8uORkcA6SumuU5BwkWymOx\n"
  "uYb4ilfBV85C+nOh92VC/x7BALJucw7/xyHlGKSq2XE/qNS5zowdo0IwQDAOBgNV\n"
  "HQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4EFgQUVLB7rUW44kB/\n"
  "+wpu+74zyTyjhNUwCgYIKoZIzj0EAwIDRwAwRAIgIk90crlgr/HmnKAWBVBfw147\n"
  "bmF0774BxL4YSFlhgjICICadVGNA3jdgUM/I2O2dgq43mLyjj0xMqTQrbO/7lZsm\n"
  "-----END CERTIFICATE-----\n";

void sabemosFetchTask(void*) {
  SabemosItem parsed[MAX_SABEMOS_ITEMS] = {};
  size_t count = 0;
  bool succeeded = false;
  char error[72] = {};
  WiFiClientSecure client;
  client.setCACert(SABEMOS_ROOT_CA);
  client.setHandshakeTimeout(8);
  HTTPClient http;
  if (!http.begin(client, "https://sabemos.app/rss.xml")) {
    std::snprintf(error, sizeof(error), "Nao foi possivel iniciar HTTPS.");
  } else {
    http.setTimeout(8000);
    const int status = http.GET();
    if (status != HTTP_CODE_OK) {
      std::snprintf(error, sizeof(error), "Falha HTTP: %d", status);
    } else {
      String xml = http.getString();
      if (xml.length() > 32768) {
        std::snprintf(error, sizeof(error), "Feed excede o limite de 32 KB.");
      } else {
        count = parseSabemosRss(xml.c_str(), parsed, MAX_SABEMOS_ITEMS);
        if (count) succeeded = true;
        else std::snprintf(error, sizeof(error), "Feed vazio ou formato invalido.");
      }
    }
    http.end();
  }

  portENTER_CRITICAL(&sabemosFetchMux);
  if (succeeded) {
    std::memcpy(sabemosItems, parsed, sizeof(parsed));
    sabemosItemCount = count;
  }
  std::snprintf(sabemosFetchError, sizeof(sabemosFetchError), "%s", error);
  sabemosFetchSucceeded = succeeded;
  sabemosFetchFinished = true;
  portEXIT_CRITICAL(&sabemosFetchMux);
  vTaskDelete(nullptr);
}
#endif

void startSabemosFetch() {
#ifdef ARDUINO
  portENTER_CRITICAL(&sabemosFetchMux);
  sabemosFetchFinished = false;
  sabemosFetchSucceeded = false;
  sabemosFetchError[0] = '\0';
  portEXIT_CRITICAL(&sabemosFetchMux);
  sabemosPhase = SabemosPhase::Fetching;
  sabemosPhaseStarted = millis();
  if (xTaskCreate(sabemosFetchTask, "sabemos-rss", 8192, nullptr, 1, nullptr) !=
      pdPASS) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError),
                  "Sem memoria para carregar o feed.");
  }
#else
  sabemosPhase = SabemosPhase::Error;
  std::snprintf(sabemosError, sizeof(sabemosError),
                "Wi-Fi so esta disponivel no Cardputer.");
#endif
  drawSabemos();
}

void startSabemosConnection() {
#ifdef ARDUINO
  char connectivityError[72] = {};
  if (!MeshtasticApp::prepareForWifi(connectivityError,
                                     sizeof(connectivityError))) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError), "%s",
                  connectivityError);
    drawSabemos();
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiSsid, wifiPassword);
  sabemosPhase = SabemosPhase::Connecting;
  sabemosPhaseStarted = millis();
  sabemosError[0] = '\0';
#else
  sabemosPhase = SabemosPhase::Error;
  std::snprintf(sabemosError, sizeof(sabemosError),
                "Wi-Fi so esta disponivel no Cardputer.");
#endif
  drawSabemos();
}

void retrySabemos() {
  if (!wifiSsid[0]) {
    sabemosError[0] = '\0';
    sabemosPhase = SabemosPhase::EnterSsid;
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    drawSabemos();
    return;
  }
#ifdef ARDUINO
  if (WiFi.status() != WL_CONNECTED) {
    startSabemosConnection();
  } else if (time(nullptr) < 1700000000) {
    configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
    sabemosPhase = SabemosPhase::SyncingTime;
    sabemosPhaseStarted = millis();
    drawSabemos();
  } else {
    startSabemosFetch();
  }
#else
  startSabemosFetch();
#endif
}

void openSabemos() {
  if (sabemosPhase == SabemosPhase::Idle) {
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    if (wifiSsid[0]) retrySabemos();
    else {
      sabemosPhase = SabemosPhase::EnterSsid;
      drawSabemos();
    }
  } else {
    drawSabemos();
  }
}

void updateSabemos() {
#ifdef ARDUINO
  if (sabemosPhase == SabemosPhase::Connecting) {
    if (WiFi.status() == WL_CONNECTED) {
      configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
      sabemosPhase = SabemosPhase::SyncingTime;
      sabemosPhaseStarted = millis();
      if (screen == Screen::Sabemos) drawSabemos();
    } else if (static_cast<uint32_t>(millis() - sabemosPhaseStarted) >=
               WIFI_CONNECT_TIMEOUT_MS) {
      sabemosPhase = SabemosPhase::Error;
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Wi-Fi nao ligou. Verifique a rede.");
      if (screen == Screen::Sabemos) drawSabemos();
    }
  } else if (sabemosPhase == SabemosPhase::SyncingTime) {
    if (time(nullptr) >= 1700000000) {
      startSabemosFetch();
    } else if (static_cast<uint32_t>(millis() - sabemosPhaseStarted) >=
               TIME_SYNC_TIMEOUT_MS) {
      sabemosPhase = SabemosPhase::Error;
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Nao foi possivel sincronizar a hora.");
      if (screen == Screen::Sabemos) drawSabemos();
    }
  } else if (sabemosPhase == SabemosPhase::Fetching) {
    bool finished;
    bool succeeded;
    portENTER_CRITICAL(&sabemosFetchMux);
    finished = sabemosFetchFinished;
    succeeded = sabemosFetchSucceeded;
    if (finished && !succeeded) {
      std::snprintf(sabemosError, sizeof(sabemosError), "%s",
                    sabemosFetchError);
    }
    portEXIT_CRITICAL(&sabemosFetchMux);
    if (finished) {
      if (succeeded) {
        selectedSabemosItem = 0;
        sabemosPhase = SabemosPhase::List;
      } else {
        sabemosPhase = SabemosPhase::Error;
      }
      if (screen == Screen::Sabemos) drawSabemos();
    }
  }
#endif
}

void resetSabemosCredentials() {
#ifdef ARDUINO
  WiFi.disconnect();
#endif
  std::memset(wifiSsid, 0, sizeof(wifiSsid));
  std::memset(wifiPassword, 0, sizeof(wifiPassword));
  sabemosInputLength = 0;
  sabemosInput[0] = '\0';
  sabemosError[0] = '\0';
  sabemosPhase = SabemosPhase::EnterSsid;
  drawSabemos();
}

void confirmSabemosInput() {
  if (sabemosPhase == SabemosPhase::EnterSsid) {
    if (!sabemosInputLength) {
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Introduza o nome da rede Wi-Fi.");
      drawSabemos();
      return;
    }
    std::memcpy(wifiSsid, sabemosInput, sabemosInputLength);
    wifiSsid[sabemosInputLength] = '\0';
    std::memset(wifiPassword, 0, sizeof(wifiPassword));
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    sabemosPhase = SabemosPhase::EnterPassword;
  } else {
    std::memcpy(wifiPassword, sabemosInput, sabemosInputLength);
    wifiPassword[sabemosInputLength] = '\0';
    std::memset(sabemosInput, 0, sizeof(sabemosInput));
    sabemosInputLength = 0;
    startSabemosConnection();
    return;
  }
  drawSabemos();
}

void appendSabemosInput(char character) {
  if (character < 32 || character > 126 ||
      sabemosInputLength == SABEMOS_INPUT_CAPACITY) return;
  if (sabemosPhase == SabemosPhase::EnterSsid &&
      sabemosInputLength == WIFI_SSID_CAPACITY) return;
  sabemosInput[sabemosInputLength++] = character;
  sabemosInput[sabemosInputLength] = '\0';
  sabemosError[0] = '\0';
  drawSabemos();
}

void eraseSabemosInput() {
  if (!sabemosInputLength) return;
  sabemosInput[--sabemosInputLength] = '\0';
  sabemosError[0] = '\0';
  drawSabemos();
}

void handleSabemosBack() {
  if (sabemosPhase == SabemosPhase::Article) {
    sabemosPhase = SabemosPhase::List;
    articleScrollLine = 0;
    drawSabemos();
  } else if (sabemosPhase == SabemosPhase::Connecting ||
             sabemosPhase == SabemosPhase::SyncingTime) {
#ifdef ARDUINO
    WiFi.disconnect();
#endif
    sabemosPhase = SabemosPhase::Idle;
    screen = Screen::Menu;
    drawMenu();
  } else if (sabemosPhase == SabemosPhase::EnterPassword) {
    sabemosPhase = SabemosPhase::EnterSsid;
    sabemosInputLength = std::strlen(wifiSsid);
    std::snprintf(sabemosInput, sizeof(sabemosInput), "%s", wifiSsid);
    drawSabemos();
  } else {
    screen = Screen::Menu;
    drawMenu();
  }
}

void processSabemosKeys(const Keyboard_Class::KeysState& keys) {
  if (keys.fn && keys.del) {
    if (sabemosPhase == SabemosPhase::Connecting ||
        sabemosPhase == SabemosPhase::SyncingTime) {
#ifdef ARDUINO
      WiFi.disconnect();
#endif
      sabemosPhase = SabemosPhase::Idle;
    }
    screen = Screen::Menu;
    drawMenu();
    return;
  }
  if (sabemosPhase == SabemosPhase::EnterSsid ||
      sabemosPhase == SabemosPhase::EnterPassword) {
    for (char character : keys.word) appendSabemosInput(character);
    if (keys.del) eraseSabemosInput();
    if (keys.enter) confirmSabemosInput();
    return;
  }
  if (keys.del) {
    handleSabemosBack();
    return;
  }
  if (keys.enter && sabemosPhase == SabemosPhase::List &&
      selectedSabemosItem < sabemosItemCount) {
    sabemosPhase = SabemosPhase::Article;
    articleScrollLine = 0;
    drawSabemos();
  }
  for (char character : keys.word) {
    if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
    if (character == 'c' &&
        (sabemosPhase == SabemosPhase::List ||
         sabemosPhase == SabemosPhase::Article ||
         sabemosPhase == SabemosPhase::Error)) {
      resetSabemosCredentials();
      return;
    }
    if (sabemosPhase == SabemosPhase::List) {
      if (character == 'w' && selectedSabemosItem > 0) {
        --selectedSabemosItem;
        drawSabemos();
      } else if (character == 's' &&
                 selectedSabemosItem + 1 < sabemosItemCount) {
        ++selectedSabemosItem;
        drawSabemos();
      } else if (character == 'r') {
        retrySabemos();
      }
    } else if (sabemosPhase == SabemosPhase::Article) {
      if (character == 'w' && articleScrollLine > 0) {
        --articleScrollLine;
        drawSabemos();
      } else if (character == 's') {
        ++articleScrollLine;
        drawSabemos();
      }
    } else if (sabemosPhase == SabemosPhase::Error) {
      if (character == 'r') retrySabemos();
    }
  }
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
  display.print("Cardputer OS - v0.3");
  display.setCursor(3, 43);
  display.print("Apps: livros, sensores, teclado.");
  display.setCursor(3, 59);
  display.print("Wi-Fi: Sabemos; LoRa: Meshtastic.");
}

void drawMeshtastic() {
  if (meshtasticUiMode == MeshtasticUiMode::Compose) {
    frame("NOVA MENSAGEM", "ENTER confirmar  FN+BACKSPACE sair");
    auto& display = M5Cardputer.Display;
    display.setCursor(3, 26);
    display.print("Canal primario (0), difusao");
    display.setCursor(3, 44);
    display.print(meshtasticText);
    display.setCursor(3, 104);
    display.printf("%u/%u caracteres",
                   static_cast<unsigned>(meshtasticTextLength),
                   static_cast<unsigned>(MESHTASTIC_TEXT_CAPACITY));
    return;
  }
  if (meshtasticUiMode == MeshtasticUiMode::Confirm) {
    frame("CONFIRMAR ENVIO", "Y envia  N cancela");
    M5Cardputer.Display.setCursor(3, 28);
    M5Cardputer.Display.print(meshtasticText);
    return;
  }

  frame("MESHTASTIC", "W/S nos  T mensagem  BACKSPACE menu");
  auto& display = M5Cardputer.Display;
  MeshtasticApp::Status status = {};
  if (!MeshtasticApp::getStatus(status)) {
    display.setCursor(3, 28);
    display.print("Core Meshtastic indisponivel.");
    display.setCursor(3, 44);
    display.print("Reinicie e verifique o CAP.");
    return;
  }
  if (status.nodeCount == 0) {
    meshtasticSelectedNode = 0;
  } else if (meshtasticSelectedNode >= status.nodeCount) {
    meshtasticSelectedNode = status.nodeCount - 1;
  }

  display.setCursor(3, 20);
  display.printf("Regiao: %s  BLE: %s%s", status.region,
                 status.bluetoothEnabled ? "ativo" : "inativo",
                 status.bluetoothRestartRequired ? " (reinicie)" : "");
  display.setCursor(3, 31);
  display.printf("Radio: %s  TX: %s  Nos: %u",
                 status.radioReady ? "pronto" : "indisponivel",
                 status.txEnabled ? "ativa" : "inativa",
                 static_cast<unsigned>(status.nodeCount));

  if (!status.regionSet) {
    display.setCursor(3, 44);
    display.print("Defina a regiao na app Meshtastic");
    display.setCursor(3, 54);
    display.print("por BLE antes de transmitir.");
    display.setCursor(3, 65);
    display.print("Instale a antena antes de ligar.");
  } else if (!status.radioReady) {
    display.setCursor(3, 44);
    display.print("CAP LoRa indisponivel; confira");
    display.setCursor(3, 54);
    display.print("a ligacao e a antena.");
  } else {
    MeshtasticApp::Message message = {};
    display.setCursor(3, 44);
    display.print("Ultima mensagem:");
    if (MeshtasticApp::getLatestMessage(message)) {
      display.setCursor(3, 54);
      display.printf("%s: %.34s", message.senderName, message.text);
    } else {
      display.setCursor(3, 54);
      display.print("Sem mensagens recebidas.");
    }

    display.setCursor(3, 68);
    display.print("Nos conhecidos:");
    const size_t first = meshtasticSelectedNode > 2
                           ? meshtasticSelectedNode - 2
                           : 0;
    for (size_t row = 0; row < 3 && first + row < status.nodeCount; ++row) {
      MeshtasticApp::Node node = {};
      if (!MeshtasticApp::getNode(first + row, node)) continue;
      display.setCursor(3, 79 + static_cast<int>(row) * 10);
      display.printf("%c %-5s %4.1f dB",
                     first + row == meshtasticSelectedNode ? '>' : ' ',
                     node.shortName, node.snr);
    }
  }

  if (meshtasticNotice[0] &&
      static_cast<int32_t>(millis() - meshtasticNoticeUntil) >= 0) {
    meshtasticNotice[0] = '\0';
  }
  if (meshtasticNotice[0]) {
    display.setCursor(3, 107);
    display.print(meshtasticNotice);
  }
}

void handleMeshtasticKey(char key) {
  if (meshtasticUiMode == MeshtasticUiMode::Compose) {
    if (key >= 32 && key <= 126 &&
        meshtasticTextLength < MESHTASTIC_TEXT_CAPACITY) {
      meshtasticText[meshtasticTextLength++] = key;
      meshtasticText[meshtasticTextLength] = '\0';
      drawMeshtastic();
    }
    return;
  }

  if (key >= 'A' && key <= 'Z') key += 'a' - 'A';

  if (meshtasticUiMode == MeshtasticUiMode::Confirm) {
    if (key == 'n') {
      meshtasticUiMode = MeshtasticUiMode::Compose;
      drawMeshtastic();
    } else if (key == 'y') {
      char error[sizeof(meshtasticNotice)] = {};
      const bool queued =
        MeshtasticApp::sendBroadcast(meshtasticText, error, sizeof(error));
      std::snprintf(meshtasticNotice, sizeof(meshtasticNotice), "%s", error);
      if (queued) {
        meshtasticTextLength = 0;
        meshtasticText[0] = '\0';
      }
      meshtasticNoticeUntil = millis() + 3000;
      meshtasticUiMode = MeshtasticUiMode::Overview;
      drawMeshtastic();
    }
    return;
  }

  if (key == 't') {
    meshtasticTextLength = 0;
    meshtasticText[0] = '\0';
    meshtasticUiMode = MeshtasticUiMode::Compose;
    drawMeshtastic();
  } else if (key == 'w' && meshtasticSelectedNode > 0) {
    --meshtasticSelectedNode;
    drawMeshtastic();
  } else if (key == 's') {
    MeshtasticApp::Status status = {};
    if (MeshtasticApp::getStatus(status) &&
        meshtasticSelectedNode + 1 < status.nodeCount) {
      ++meshtasticSelectedNode;
      drawMeshtastic();
    }
  } else if (key == 'r') {
    drawMeshtastic();
  }
}

void processMeshtasticKeys(const Keyboard_Class::KeysState& keys) {
  if (keys.fn && keys.del) {
    if (meshtasticUiMode != MeshtasticUiMode::Overview) {
      meshtasticUiMode = MeshtasticUiMode::Overview;
      meshtasticTextLength = 0;
      meshtasticText[0] = '\0';
      drawMeshtastic();
    } else {
      handleBack();
    }
    return;
  }

  if (meshtasticUiMode == MeshtasticUiMode::Compose && keys.del) {
    if (meshtasticTextLength) {
      meshtasticText[--meshtasticTextLength] = '\0';
    }
    drawMeshtastic();
    return;
  }

  if (meshtasticUiMode == MeshtasticUiMode::Compose && keys.enter) {
    meshtasticUiMode = MeshtasticUiMode::Confirm;
    drawMeshtastic();
    return;
  }

  if (keys.del && meshtasticUiMode == MeshtasticUiMode::Overview) {
    handleBack();
    return;
  }

  for (char key : keys.word) handleMeshtasticKey(key);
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
      if (key == 'w' || key == 's') {
        menuItem = menuItem < 3 ? menuItem + 3 : menuItem - 3;
      } else {
        const int row = menuItem / 3;
        const int column = menuItem % 3;
        const int nextColumn = key == 'd' ? (column + 1) % 3
                                          : (column + 2) % 3;
        menuItem = row * 3 + nextColumn;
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
  } else if (screen == Screen::Meshtastic) {
    handleMeshtasticKey(key);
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
    } else if (screen == Screen::Sabemos) {
      openSabemos();
    } else if (screen == Screen::Meshtastic) {
      meshtasticUiMode = MeshtasticUiMode::Overview;
      drawMeshtastic();
    } else {
      drawAbout();
    }
  } else if (screen == Screen::Library && bookCount && !libraryMessage.length()) {
    openBook();
  }
}

void handleBack() {
  if (screen == Screen::Sabemos) {
    handleSabemosBack();
  } else if (screen == Screen::Meshtastic) {
    meshtasticUiMode = MeshtasticUiMode::Overview;
    meshtasticTextLength = 0;
    meshtasticText[0] = '\0';
    screen = Screen::Menu;
    drawMenu();
  } else if (screen == Screen::Reader) {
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
  MeshtasticApp::begin();
  drawMenu();
}

void loop() {
  M5Cardputer.update();
  MeshtasticApp::update();
  if (M5Cardputer.Keyboard.isChange()) {
    const bool pressed = M5Cardputer.Keyboard.isPressed();
    Keyboard_Class::KeysState keys = M5Cardputer.Keyboard.keysState();
    if (screen == Screen::KeyboardTest) {
      processKeyboardTestKeys(keys);
    } else if (screen == Screen::Sabemos) {
      processSabemosKeys(keys);
    } else if (screen == Screen::Meshtastic) {
      if (pressed) processMeshtasticKeys(keys);
    } else if (pressed && keys.del) {
      handleBack();
    } else if (pressed && keys.enter) {
      handleEnter();
    } else if (pressed) {
      for (char key : keys.word) handleKey(key);
    }
  }
  updateSensors();
  updateSabemos();
  if (screen == Screen::Meshtastic &&
      meshtasticUiMode == MeshtasticUiMode::Overview &&
      static_cast<uint32_t>(millis() - lastMeshtasticDraw) >= 1000) {
    lastMeshtasticDraw = millis();
    drawMeshtastic();
  }
  delay(10);
}
