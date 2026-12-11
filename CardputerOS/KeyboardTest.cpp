#include "KeyboardTest.h"
#include "Navigation.h"
#include "Ui.h"

namespace CardputerOS {
namespace KeyboardTest {
using namespace Ui;
namespace {

constexpr size_t KEYBOARD_TEXT_CAPACITY = 512;
constexpr int KEYBOARD_TEXT_VISIBLE_LINES = 8;
constexpr int KEYBOARD_TEXT_TOP = 38;
char keyboardText[KEYBOARD_TEXT_CAPACITY + 1] = {};
size_t keyboardTextLength = 0;
bool keyboardTextFull = false;
bool keyboardShift = false;
bool keyboardCtrl = false;
bool keyboardAlt = false;
bool keyboardFn = false;
bool keyboardOpt = false;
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
    showMenu();
    return;
  }
  handleKeyboardTestInput(keys);
}
}
}
