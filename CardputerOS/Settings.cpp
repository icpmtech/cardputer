#include "Settings.h"
#include "Ui.h"
#include "Sound.h"
#include "MeshSounds.h"
#include "Speech.h"
#include "DebugLog.h"
#include "WifiVault.h"
#include "MemoryManager.h"
#include "Language.h"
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
enum Item { Brightness = 0, NavigationSound, QuoteSound, FreeMemory, MeshSound,
#ifdef CPOS_MESH_SETTING
  Mesh,
#endif
  LanguageItem,
  ITEM_COUNT };
int selectedItem = Brightness;
[[maybe_unused]] char settingsMessage[40] = {};
#ifdef CPOS_MESH_SETTING
bool confirmMesh = false;

void drawMeshConfirm() {
  frame("MESHTASTIC", Language::text("Y confirmar   N cancelar", "Y confirm   N cancel",
                                    "Y confirmar   N cancelar", "Y confirmer   N annuler"));
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 30);
  display.print(AppStore::meshEnabled()
      ? Language::text("Desligar Meshtastic?", "Disable Meshtastic?", "Desactivar Meshtastic?", "Desactiver Meshtastic?")
      : Language::text("Ligar Meshtastic?", "Enable Meshtastic?", "Activar Meshtastic?", "Activer Meshtastic?"));
  display.setCursor(3, 48);
  display.print(Language::text("O dispositivo vai reiniciar.", "Device will restart.",
                               "El dispositivo se reiniciara.", "L'appareil redemarrera."));
  display.setCursor(3, 64);
  display.print(Language::text("LoRa e GPS da malha param", "Mesh LoRa and GPS stop",
                               "LoRa y GPS de malla pararan", "LoRa et GPS mesh arretes"));
  display.setCursor(3, 76);
  display.print(Language::text("enquanto estiver desligado.", "while it is disabled.",
                               "mientras este desactivado.", "tant qu'il est desactive."));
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

// 0 = nada, 1 = sons de interface, 2 = sons e leitura das mensagens recebidas.
int meshSoundState() {
  if (!MeshSounds::enabled()) return 0;
  return Speech::enabled() ? 2 : 1;
}

void setMeshSoundState(int estado) {
  MeshSounds::setEnabled(estado != 0);
  Speech::setEnabled(estado == 2);
  CPOS_LOGI("ajustes", "audio mesh: escrito %d, lido %d", estado, meshSoundState());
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
  } else if (selectedItem == MeshSound) {
    // Tres estados numa so linha: NAO -> SONS -> VOZ -> NAO (setas ou ENTER).
    // SONS: sons WAV/tom ao receber e enviar. VOZ: le a mensagem recebida em voz alta.
    const int estado = meshSoundState();
    const int seguinte = increase ? (estado + 1) % 3 : (estado + 2) % 3;
    setMeshSoundState(seguinte);
#ifdef CPOS_MESH_SETTING
  } else if (selectedItem == Mesh) {
    confirmMesh = true;
#endif
  } else if (selectedItem == LanguageItem) {
    const int count = static_cast<int>(Language::Id::Count);
    const int current = static_cast<int>(Language::current());
    const Language::Id next = static_cast<Language::Id>((current + (increase ? 1 : count - 1)) % count);
    if (Language::set(next)) {
      settingsMessage[0] = '\0';
    } else {
      std::snprintf(settingsMessage, sizeof(settingsMessage), "%s",
                    Language::text("Erro ao guardar idioma.", "Failed to save language.",
                                   "Error al guardar idioma.", "Echec sauvegarde langue."));
    }
  }
}

// Liberta o Wi-Fi e as caches e mostra quanto ganhou.
void freeMemoryNow() {
  const uint32_t gained = MemoryManager::releaseAll();
  const MemoryManager::Stats now = MemoryManager::stats();
  std::snprintf(settingsMessage, sizeof(settingsMessage),
                Language::text("Libertados %u KB. Livres %u KB.", "Freed %u KB. Free %u KB.",
                               "Liberados %u KB. Libres %u KB.", "Libere %u Ko. Libre %u Ko."),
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
  frame(Language::text("DEFINICOES", "SETTINGS", "AJUSTES", "REGLAGES"),
        Language::text("setas mudar L memoria BACK", "arrows change L memory BACK",
                       "flechas cambiar L memoria BACK", "fleches changer L memoire BACK"));
#else
  frame(Language::text("DEFINICOES", "SETTINGS", "AJUSTES", "REGLAGES"),
        Language::text("setas mudar  BACKSPACE menu", "arrows change BACKSPACE menu",
                       "flechas cambiar BACKSPACE menu", "fleches changer BACKSPACE menu"));
#endif
  auto& display = M5Cardputer.Display;
  char brightness[8];
  std::snprintf(brightness, sizeof(brightness), "%d%%", brightnessPercent);
  const char* yes = Language::text("SIM", "YES", "SI", "OUI");
  const char* no = Language::text("NAO", "NO", "NO", "NON");
  drawItem(Brightness, 22, Language::text("Brilho", "Brightness", "Brillo", "Luminosite"), brightness);
  drawItem(NavigationSound, 34, Language::text("Som ao navegar", "Navigation sound", "Sonido navegacion", "Son navigation"),
           Sound::navigationEnabled() ? yes : no);
  drawItem(QuoteSound, 46, Language::text("Som cotacoes/alertas", "Quotes/alerts sound", "Sonido cotiz./alertas", "Son cours/alertes"),
           Sound::quotesEnabled() ? yes : no);
  const MemoryManager::Stats memory = MemoryManager::stats();
  char freeText[24];
  std::snprintf(freeText, sizeof(freeText), "%u KB%s",
                static_cast<unsigned>(memory.freeHeap / 1024), memory.wifiOn ? " +Wi-Fi" : "");
  drawItem(FreeMemory, 58, Language::text("Memoria livre", "Free memory", "Memoria libre", "Memoire libre"), freeText);
  const int estadoMesh = meshSoundState();
  const char* valorMesh = estadoMesh == 0 ? no
      : estadoMesh == 1 ? Language::text("SONS", "SOUNDS", "SONIDOS", "SONS")
                        : Language::text("VOZ", "VOICE", "VOZ", "VOIX");
  drawItem(MeshSound, 70, Language::text("Audio Meshtastic", "Meshtastic audio", "Audio Meshtastic", "Audio Meshtastic"), valorMesh);
#ifdef CPOS_MESH_SETTING
  drawItem(Mesh, 82, "Meshtastic",
           !AppStore::meshEnabled() ? no : AppStore::installerMode() ? "TEMP" : yes);
  drawItem(LanguageItem, 94, Language::text("Idioma", "Language", "Idioma", "Langue"), Language::code());
#else
  drawItem(LanguageItem, 82, Language::text("Idioma", "Language", "Idioma", "Langue"), Language::code());
#endif
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  if (settingsMessage[0] || Language::hasError()) {
    display.setTextColor(UI_ACCENT, UI_BACKGROUND);
    display.setCursor(3, 108);
    display.print(settingsMessage[0] ? settingsMessage
        : Language::text("Erro NVS: idioma nao carregado.", "NVS error: language not loaded.",
                         "Error NVS: idioma no cargado.", "Erreur NVS: langue non chargee."));
    display.setTextColor(UI_TEXT, UI_BACKGROUND);
  }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 108);
  display.print(Language::text("W: Wi-Fi   E: esquecer redes", "W: Wi-Fi   E: forget networks",
                               "W: Wi-Fi   E: borrar redes", "W: Wi-Fi   E: oublier reseaux"));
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
        std::snprintf(settingsMessage, sizeof(settingsMessage), "%s",
                      Language::text("Erro ao guardar. Tente de novo.", "Save failed. Try again.",
                                     "Error al guardar. Reintente.", "Echec. Reessayez."));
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
                  result == WifiVault::Result::Ok
                    ? Language::text("Redes guardadas apagadas.", "Saved networks deleted.", "Redes guardadas borradas.", "Reseaux enregistres effaces.")
                  : result == WifiVault::Result::NoCard
                    ? Language::text("Chave apagada (sem microSD).", "Key deleted (no microSD).", "Clave borrada (sin microSD).", "Cle effacee (sans microSD).")
                    : Language::text("Falha ao apagar no microSD.", "Failed to delete on microSD.", "Error al borrar en microSD.", "Echec suppression microSD."));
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
  std::snprintf(settingsMessage, sizeof(settingsMessage), "%s",
                Language::text("Erro NVS: malha nao iniciada.", "NVS error: mesh not started.",
                               "Error NVS: malla no iniciada.", "Erreur NVS: mesh non demarre."));
}

void openMeshSetting() {
#ifdef CPOS_MESH_SETTING
  selectedItem = Mesh;
  std::snprintf(settingsMessage, sizeof(settingsMessage), "%s",
                Language::text("Ative Meshtastic aqui.", "Enable Meshtastic here.",
                               "Active Meshtastic aqui.", "Activez Meshtastic ici."));
  drawSettings();
#endif
}

}
}
