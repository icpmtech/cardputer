#include "Settings.h"
#include "Ui.h"
#include "Sound.h"
#include "WifiVault.h"
#include "MemoryManager.h"
#if defined(CARDPUTER_INSTALLER_EXPERIMENTAL) && !defined(CARDPUTER_OS_NO_MESH)
#include "AppStore.h"
#define CPOS_MESH_SETTING
#endif
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
#include "Sabemos.h"
#include "Navigation.h"
#endif
#include <M5Cardputer.h>
#include <cstdio>

namespace CardputerOS {
namespace Settings {
using namespace Ui;
namespace {
int brightnessPercent = 100;
// Opcoes da lista: cima/baixo escolhe, esquerda/direita (ou ENTER) altera.
enum Item { Brightness = 0, NavigationSound, QuoteSound, FreeMemory,
#ifdef CPOS_MESH_SETTING
  Mesh,
#endif
  ITEM_COUNT };
int selectedItem = Brightness;
[[maybe_unused]] char settingsMessage[40] = {};
#ifdef CPOS_MESH_SETTING
bool confirmMesh = false;

void drawMeshConfirm() {
  frame("MESHTASTIC", "Y confirmar   N cancelar");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 30);
  display.print(AppStore::meshEnabled() ? "Desligar Meshtastic?" : "Ligar Meshtastic?");
  display.setCursor(3, 48);
  display.print("O dispositivo vai reiniciar.");
  display.setCursor(3, 64);
  display.print("LoRa e GPS da malha param");
  display.setCursor(3, 76);
  display.print("enquanto estiver desligado.");
}
#endif

void drawItem(int item, int y, const char* label, const char* value) {
  const bool selected = item == selectedItem;
  auto& display = M5Cardputer.Display;
  display.setTextColor(selected ? UI_ACCENT : UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, y);
  display.printf("%s %s", selected ? ">" : " ", label);
  display.setCursor(160, y);
  display.printf("< %s >", value);
}

void changeSelected(bool increase) {
  if (selectedItem == Brightness) {
    if (increase && brightnessPercent < 100) brightnessPercent += 25;
    else if (!increase && brightnessPercent > 25) brightnessPercent -= 25;
    else return;
    M5Cardputer.Display.setBrightness(brightnessPercent * 255 / 100);
  } else if (selectedItem == NavigationSound) {
    Sound::setNavigationEnabled(!Sound::navigationEnabled());
  } else if (selectedItem == QuoteSound) {
    Sound::setQuotesEnabled(!Sound::quotesEnabled());
#ifdef CPOS_MESH_SETTING
  } else if (selectedItem == Mesh) {
    confirmMesh = true;
#endif
  }
}

// Liberta o Wi-Fi e as caches e mostra quanto ganhou.
void freeMemoryNow() {
  const uint32_t gained = MemoryManager::releaseAll();
  const MemoryManager::Stats now = MemoryManager::stats();
  std::snprintf(settingsMessage, sizeof(settingsMessage), "Libertados %u KB. Livres %u KB.",
                static_cast<unsigned>(gained / 1024), static_cast<unsigned>(now.freeHeap / 1024));
}
}

void drawSettings() {
#ifdef CPOS_MESH_SETTING
  if (confirmMesh) {
    drawMeshConfirm();
    return;
  }
#endif
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  frame("DEFINICOES", "setas mudar L memoria BACK");
#else
  frame("DEFINICOES", "setas mudar  BACKSPACE menu");
#endif
  auto& display = M5Cardputer.Display;
  char brightness[8];
  std::snprintf(brightness, sizeof(brightness), "%d%%", brightnessPercent);
  drawItem(Brightness, 26, "Brilho", brightness);
  drawItem(NavigationSound, 40, "Som ao navegar", Sound::navigationEnabled() ? "SIM" : "NAO");
  drawItem(QuoteSound, 54, "Som cotacoes/alertas", Sound::quotesEnabled() ? "SIM" : "NAO");
  const MemoryManager::Stats memory = MemoryManager::stats();
  char freeText[24];
  std::snprintf(freeText, sizeof(freeText), "%u KB%s",
                static_cast<unsigned>(memory.freeHeap / 1024), memory.wifiOn ? " +Wi-Fi" : "");
  drawItem(FreeMemory, 68, "Memoria livre", freeText);
#ifdef CPOS_MESH_SETTING
  drawItem(Mesh, 82, "Meshtastic",
           !AppStore::meshEnabled() ? "NAO" : AppStore::installerMode() ? "TEMP" : "SIM");
#else
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 84);
  display.print("ENTER/L libertar memoria e Wi-Fi.");
#endif
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  if (settingsMessage[0]) {
    display.setTextColor(UI_ACCENT, UI_BACKGROUND);
    display.setCursor(3, 96);
    display.print(settingsMessage);
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
  }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 108);
  display.print("W: Wi-Fi   E: esquecer redes");
#endif
}

void handleDirection(Direction direction) {
#ifdef CPOS_MESH_SETTING
  if (confirmMesh) return;
#endif
  if (direction == Direction::Up) {
    if (selectedItem == 0) return;
    --selectedItem;
  } else if (direction == Direction::Down) {
    if (selectedItem + 1 >= ITEM_COUNT) return;
    ++selectedItem;
  } else {
    changeSelected(direction == Direction::Right);
  }
  drawSettings();
}

void handleEnter() {
#ifdef CPOS_MESH_SETTING
  if (confirmMesh) return;
#endif
  if (selectedItem == Brightness) return;
  if (selectedItem == FreeMemory) {
    freeMemoryNow();
    drawSettings();
    return;
  }
  changeSelected(true);
  drawSettings();
}

void handleKey(char key) {
#ifdef CPOS_MESH_SETTING
  if (confirmMesh) {
    if (key == 'n') {
      confirmMesh = false;
      drawSettings();
    } else if (key == 'y') {
      confirmMesh = false;
      if (!AppStore::setMeshEnabledAndRestart(!AppStore::meshEnabled())) {
        std::snprintf(settingsMessage, sizeof(settingsMessage), "Erro ao guardar. Tente de novo.");
      }
      drawSettings();
    }
    return;
  }
#endif
  if (key == 'l') {
    freeMemoryNow();
    drawSettings();
    return;
  }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (key == 'e') {
    // Apaga o ficheiro cifrado e a chave da NVS: as palavras-passe guardadas
    // deixam de existir no aparelho e no cartao.
    const WifiVault::Result result = WifiVault::forgetAll();
    std::snprintf(settingsMessage, sizeof(settingsMessage), "%s",
                  result == WifiVault::Result::Ok ? "Redes guardadas apagadas."
                  : result == WifiVault::Result::NoCard ? "Chave apagada (sem microSD)."
                                                        : "Falha ao apagar no microSD.");
    drawSettings();
    return;
  }
  if (key == 'w') {
    settingsMessage[0] = '\0';
    setScreen(Screen::Sabemos);
    Sabemos::openWifiSettings();
    return;
  }
#else
  (void)key;
#endif
}

bool handleBack() {
#ifdef CPOS_MESH_SETTING
  if (confirmMesh) {
    confirmMesh = false;
    drawSettings();
    return true;
  }
#endif
  return false;
}

void showMeshPreferenceError() {
  std::snprintf(settingsMessage, sizeof(settingsMessage), "Erro NVS: malha nao iniciada.");
}

void openMeshSetting() {
#ifdef CPOS_MESH_SETTING
  selectedItem = Mesh;
  std::snprintf(settingsMessage, sizeof(settingsMessage), "Ative Meshtastic aqui.");
  drawSettings();
#endif
}

}
}
