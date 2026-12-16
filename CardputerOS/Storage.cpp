#include "Storage.h"
#include "Navigation.h"
#include "Ui.h"
#include "BoardPins.h"
#include "SdBus.h"
#include "DebugLog.h"
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
#include "FirmwareInstall.h"
#endif
#include <M5Cardputer.h>
#include <SD.h>
#include <SPI.h>
#include <vector>

namespace CardputerOS {
namespace Storage {
using namespace Ui;
namespace {

constexpr size_t MAX_BOOKS = 40;
constexpr size_t MAX_EXPLORER_ENTRIES = 40;
constexpr size_t MAX_EXPLORER_PATH = 240;
constexpr size_t MAX_PAGES = 2048;
constexpr int PAGE_COLUMNS = 39;
constexpr int PAGE_ROWS = 11;
String books[MAX_BOOKS];
size_t bookCount = 0;
size_t selectedBook = 0;
bool listTruncated = false;
String libraryMessage;
struct ExplorerEntry { String name; bool directory; };
ExplorerEntry explorerEntries[MAX_EXPLORER_ENTRIES];
size_t explorerCount = 0;
size_t selectedExplorerEntry = 0;
String explorerPath = "/";
String explorerMessage;
bool explorerTruncated = false;
// Criar pasta (N) e apagar (D) no explorador.
enum class ExplorerMode { Browse, NewFolder, ConfirmDelete };
ExplorerMode explorerMode = ExplorerMode::Browse;
constexpr size_t MAX_FOLDER_NAME = 24;
char folderName[MAX_FOLDER_NAME + 1] = {};
size_t folderNameLength = 0;
bool explorerUnavailable = false;  // microSD nao montou
Screen readerReturn = Screen::Library;
File book;
std::vector<uint32_t> pageOffsets;
size_t pageIndex = 0;
uint32_t nextOffset = 0;
bool hasNextPage = false;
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
  if (!SdBus::mount(true)) {
    libraryMessage = "microSD nao responde. Reinsira, R.";
    CPOS_LOGE("microsd", "biblioteca: falha ao montar o cartao");
    return;
  }

  // Verificar antes de abrir: SD.open() de um caminho inexistente regista
  // um erro do ESP-IDF ("does not exist, no permits for creation").
  File directory;
  if (SD.exists("/books")) directory = SD.open("/books");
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
  frame("BIBLIOTECA", "setas mover ENTER ler R atualizar");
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

void loadExplorer(bool remount) {
  explorerCount = 0;
  selectedExplorerEntry = 0;
  explorerTruncated = false;
  explorerMessage = "";
  explorerUnavailable = false;
  if (remount) {
    if (!SdBus::mount(true)) {
      explorerUnavailable = true;
      explorerMessage = "microSD nao responde. Reinsira e R.";
      CPOS_LOGE("microsd", "explorador: falha ao montar o cartao");
      return;
    }
  }
  File directory = SD.open(explorerPath.c_str());
  if (!directory || !directory.isDirectory()) {
    explorerMessage = "Nao foi possivel abrir a pasta.";
    return;
  }
  File entry = directory.openNextFile();
  while (entry) {
    String name = entry.name();
    int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);
    if (name.length() && !(name == ".") && !(name == "..")) {
      if (explorerCount == MAX_EXPLORER_ENTRIES) {
        explorerTruncated = true;
        entry.close();
        break;
      }
      explorerEntries[explorerCount++] = {name, entry.isDirectory()};
    }
    entry.close();
    entry = directory.openNextFile();
  }
  directory.close();
  if (!explorerCount) explorerMessage = "Pasta vazia.";
}

void drawExplorer() {
  auto& display = M5Cardputer.Display;
  if (explorerMode == ExplorerMode::NewFolder) {
    frame("NOVA PASTA", "ENTER criar  BACKSPACE apagar");
    display.setCursor(3, 25);
    display.print(displayName(explorerPath, 38));
    display.setCursor(3, 45);
    display.print("Nome: ");
    display.print(folderName);
    display.print("_");
    display.setCursor(3, 65);
    display.print("Letras, numeros, - e _ (max 24).");
    display.setCursor(3, 80);
    display.print("BACKSPACE com o nome vazio: sair.");
    return;
  }
  if (explorerMode == ExplorerMode::ConfirmDelete && selectedExplorerEntry < explorerCount) {
    const ExplorerEntry& entry = explorerEntries[selectedExplorerEntry];
    frame("APAGAR", "Y apagar  N cancelar");
    display.setCursor(3, 28);
    display.print(entry.directory ? "Apagar a pasta (vazia):" : "Apagar o ficheiro:");
    display.setCursor(3, 44);
    display.print(displayName(entry.name, 38));
    display.setCursor(3, 64);
    display.print("Nao pode ser desfeito.");
    return;
  }
  frame("MICROSD", "ENTER abrir  N pasta  D apagar");
  display.setCursor(3, 21);
  display.print(displayName(explorerPath, 38));
  const size_t first = (selectedExplorerEntry / 7) * 7;
  for (size_t i = first; i < explorerCount && i < first + 7; ++i) {
    display.setCursor(3, 32 + static_cast<int>(i - first) * 10);
    display.print(i == selectedExplorerEntry ? ">" : " ");
    display.print(explorerEntries[i].directory ? "[D] " : "[F] ");
    display.print(displayName(explorerEntries[i].name, 33));
  }
  display.setCursor(3, 105);
  if (explorerMessage.length()) display.print(explorerMessage);
  else if (explorerTruncated) display.print("Limite: primeiros 40 itens");
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  else display.print("I: app instalada  BACKSPACE: voltar");
#else
  else display.print("BACKSPACE: voltar");
#endif
}
void readerError(const char* message) {
  frame("ERRO DE LEITURA", "BACKSPACE: voltar");
  M5Cardputer.Display.setCursor(3, 28);
  M5Cardputer.Display.print(message);
  hasNextPage = false;
}

void drawPage() {
  char title[40];
  snprintf(title, sizeof(title), "LIVRO %u", static_cast<unsigned>(pageIndex + 1));
  frame(title, "setas pagina  BACKSPACE voltar");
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
      CPOS_LOGE("leitor", "falha ao ler o livro na posicao %lu",
                static_cast<unsigned long>(position));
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
          CPOS_LOGE("leitor", "falha ao posicionar o livro");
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

bool openBook(const String& path, Screen origin) {
  book = SD.open(path.c_str(), FILE_READ);
  if (!book || book.isDirectory()) {
    book.close();
    return false;
  }
  pageOffsets.clear();
  pageOffsets.push_back(0);
  pageIndex = 0;
  readerReturn = origin;
  setScreen(Screen::Reader);
  drawPage();
  return true;
}

void openExplorerEntry() {
  if (selectedExplorerEntry >= explorerCount) return;
  const ExplorerEntry& entry = explorerEntries[selectedExplorerEntry];
  String path = explorerPath;
  if (!(path == "/")) path = path + "/";
  path = path + entry.name;
  if (path.length() > MAX_EXPLORER_PATH) {
    explorerMessage = "Caminho demasiado longo.";
  } else if (entry.directory) {
    explorerPath = path;
    loadExplorer(false);
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  } else if (entry.name.length() >= 4) {
    String extension = entry.name.substring(entry.name.length() - 4);
    extension.toLowerCase();
    if (extension == ".bin") {
      FirmwareInstall::open(path);
      return;
    }
    if (isTextFile(entry.name) && openBook(path, Screen::Explorer)) return;
    explorerMessage = "Formato nao suportado ou erro.";
#endif
  } else if (!isTextFile(entry.name)) {
    explorerMessage = "Formato nao suportado; apenas TXT.";
  } else if (openBook(path, Screen::Explorer)) {
    return;
  } else {
    explorerMessage = "Nao foi possivel abrir ficheiro.";
  }
  drawExplorer();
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

void openLibrary() { loadLibrary(); drawLibrary(); }

void openExplorer() {
  explorerMode = ExplorerMode::Browse;
  explorerPath = "/";
  loadExplorer(true);
  drawExplorer();
}

#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
void returnToExplorer() {
  setScreen(Screen::Explorer);
  drawExplorer();
}
#endif

String explorerChildPath(const String& name) {
  String path = explorerPath;
  if (!(path == "/")) path = path + "/";
  return path + name;
}

void createFolder() {
  if (!folderNameLength) return;
  const String path = explorerChildPath(folderName);
  if (SD.exists(path.c_str())) {
    explorerMessage = "Ja existe com esse nome.";
  } else if (SD.mkdir(path.c_str())) {
    CPOS_LOGI("microsd", "pasta criada: %s", path.c_str());
    explorerMode = ExplorerMode::Browse;
    loadExplorer(false);
    for (size_t i = 0; i < explorerCount; ++i) {
      if (explorerEntries[i].name == folderName) selectedExplorerEntry = i;
    }
    explorerMessage = "Pasta criada.";
    drawExplorer();
    return;
  } else {
    explorerMessage = "Nao foi possivel criar a pasta.";
    CPOS_LOGE("microsd", "falha ao criar %s", path.c_str());
  }
  explorerMode = ExplorerMode::Browse;
  drawExplorer();
}

void deleteSelected() {
  explorerMode = ExplorerMode::Browse;
  if (selectedExplorerEntry >= explorerCount) return;
  const ExplorerEntry entry = explorerEntries[selectedExplorerEntry];
  const String path = explorerChildPath(entry.name);
  bool ok;
  if (entry.directory) {
    File directory = SD.open(path.c_str());
    File child = directory ? directory.openNextFile() : File();
    const bool empty = directory && !child;
    child.close();
    directory.close();
    if (!empty) {
      explorerMessage = "A pasta nao esta vazia.";
      drawExplorer();
      return;
    }
    ok = SD.rmdir(path.c_str());
  } else {
    ok = SD.remove(path.c_str());
  }
  if (ok) {
    CPOS_LOGI("microsd", "apagado: %s", path.c_str());
    const size_t keep = selectedExplorerEntry;
    loadExplorer(false);
    selectedExplorerEntry = explorerCount ? (keep < explorerCount ? keep : explorerCount - 1) : 0;
    explorerMessage = "Apagado.";
  } else {
    explorerMessage = "Nao foi possivel apagar.";
    CPOS_LOGE("microsd", "falha ao apagar %s", path.c_str());
  }
  drawExplorer();
}

void handleKey(char key) {
  if (currentScreen() == Screen::Explorer && explorerMode == ExplorerMode::NewFolder) {
    if (key == ' ') key = '_';
    const bool allowed = (key >= 'a' && key <= 'z') || (key >= '0' && key <= '9') ||
                         key == '-' || key == '_';
    if (allowed && folderNameLength < MAX_FOLDER_NAME) {
      folderName[folderNameLength++] = key;
      folderName[folderNameLength] = '\0';
      drawExplorer();
    }
    return;
  }
  if (currentScreen() == Screen::Explorer && explorerMode == ExplorerMode::ConfirmDelete) {
    if (key == 'y') {
      deleteSelected();
    } else if (key == 'n') {
      explorerMode = ExplorerMode::Browse;
      drawExplorer();
    }
    return;
  }
  if (currentScreen() == Screen::Explorer && key == 'n' && !explorerUnavailable) {
    explorerMode = ExplorerMode::NewFolder;
    folderName[0] = '\0';
    folderNameLength = 0;
    drawExplorer();
    return;
  }
  if (currentScreen() == Screen::Explorer && key == 'd' && explorerCount &&
      selectedExplorerEntry < explorerCount) {
    explorerMode = ExplorerMode::ConfirmDelete;
    drawExplorer();
    return;
  }
  if (currentScreen() == Screen::Library) {
    if (key == 'r') {
      loadLibrary();
      drawLibrary();
    }
  } else if (currentScreen() == Screen::Explorer) {
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
    if (key == 'i') {
      FirmwareInstall::openInstalled();
      return;
    }
#endif
    if (key == 'r') {
      loadExplorer(true);
      drawExplorer();
    }
  }
}

void handleDirection(Direction direction) {
  if (currentScreen() == Screen::Library) {
    if (direction == Direction::Up && bookCount && !libraryMessage.length() && selectedBook > 0) {
      --selectedBook;
      drawLibrary();
    } else if (direction == Direction::Down && bookCount && !libraryMessage.length() &&
               selectedBook + 1 < bookCount) {
      ++selectedBook;
      drawLibrary();
    }
  } else if (currentScreen() == Screen::Explorer) {
    if (explorerMode != ExplorerMode::Browse) return;
    if (direction == Direction::Up && selectedExplorerEntry > 0) {
      --selectedExplorerEntry;
      explorerMessage = "";
    } else if (direction == Direction::Down && selectedExplorerEntry + 1 < explorerCount) {
      ++selectedExplorerEntry;
      explorerMessage = "";
    } else {
      return;
    }
    drawExplorer();
  } else if (currentScreen() == Screen::Reader) {
    if (direction == Direction::Left && pageIndex > 0) {
      --pageIndex;
      drawPage();
    } else if (direction == Direction::Right) {
      nextPage();
    }
  }
}


void handleEnter() {
  if (currentScreen() == Screen::Library && bookCount && !libraryMessage.length()) {
    if (!openBook("/books/" + books[selectedBook], Screen::Library)) {
      libraryMessage = "Nao foi possivel abrir o livro.";
      drawLibrary();
    }
  } else if (currentScreen() == Screen::Explorer) {
    if (explorerMode == ExplorerMode::NewFolder) createFolder();
    else if (explorerMode == ExplorerMode::Browse) openExplorerEntry();
  }
}

bool handleBack() {
  if (currentScreen() == Screen::Explorer && explorerMode == ExplorerMode::NewFolder) {
    if (folderNameLength) folderName[--folderNameLength] = '\0';
    else explorerMode = ExplorerMode::Browse;
    drawExplorer();
    return true;
  }
  if (currentScreen() == Screen::Explorer && explorerMode == ExplorerMode::ConfirmDelete) {
    explorerMode = ExplorerMode::Browse;
    drawExplorer();
    return true;
  }
  if (currentScreen() == Screen::Reader) {
    book.close();
    std::vector<uint32_t>().swap(pageOffsets);
    setScreen(readerReturn);
    if (readerReturn == Screen::Explorer) drawExplorer();
    else drawLibrary();
    return true;
  }
  if (currentScreen() == Screen::Explorer && !(explorerPath == "/")) {
    const int slash = explorerPath.lastIndexOf('/');
    explorerPath = slash == 0 ? String("/") : explorerPath.substring(0, slash);
    loadExplorer(false);
    drawExplorer();
    return true;
  }
  return false;
}
}
}
