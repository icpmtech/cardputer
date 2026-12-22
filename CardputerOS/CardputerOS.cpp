#include "Navigation.h"
#include "MeshSounds.h"
#include "Speech.h"
#include "HamLocator.h"
#include "HamCalc.h"
#include "Launcher.h"
#include "Ui.h"
#include "Storage.h"
#include "Sensors.h"
#include "MemoryManager.h"
#include "Processes.h"
#include "Voice.h"
#include "MicroKernel.h"
#include "AppTask.h"  // tarefas proprias das apps (ver HamCalc.h, HamLocator.h)
#include "SensorApps.h"
#include "KeyboardTest.h"
#include "Sabemos.h"
#include "Pesquisa.h"
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshUi.h"
#include "MeshtasticApp.h"
#endif
#include "Settings.h"
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
#include "FirmwareInstall.h"
#include "AppStore.h"
#endif
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
#include "WifiCsi.h"
#endif
#ifdef CARDPUTER_BLE_SCANNER
#include "BleScanner.h"
#endif
#ifdef CARDPUTER_GPS_EXPERIMENTAL
#include "Gps.h"
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
#include "Market.h"
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
#include "SubGhz.h"
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
#include "Tempo.h"
#endif
#ifdef CARDPUTER_DEBUG_MIRROR
#include "DebugMirror.h"
#define CPOS_STAGE(n) (cpos_stage = (n))
#else
#define CPOS_STAGE(n) ((void)0)
#endif
#include "BoardPins.h"
#include "DebugLog.h"
#include "SdBus.h"
#include "Sound.h"
#include <M5Cardputer.h>
#include <SPI.h>

// Montagem do microSD para o adaptador Meshtastic (mapas), que nao pode
// incluir SdBus.h por causa das macros de pinos da variante do core.
namespace CardputerOS {
namespace SdBus {
bool mountShared() { return mount(false); }
}
}

namespace CardputerOS {
namespace {
Screen screen = Screen::Menu;

void drawBoot() {
  auto& display = M5Cardputer.Display;
  display.fillScreen(Ui::UI_BACKGROUND);
  display.fillRoundRect(108, 24, 24, 24, 5, Ui::UI_ACCENT);
  display.fillRect(114, 29, 12, 3, Ui::UI_TEXT);
  display.fillRect(114, 29, 3, 8, Ui::UI_TEXT);
  display.fillRect(114, 35, 12, 3, Ui::UI_TEXT);
  display.fillRect(123, 35, 3, 8, Ui::UI_TEXT);
  display.fillRect(114, 41, 12, 3, Ui::UI_TEXT);
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
  display.setTextSize(2);
  display.setCursor(60, 58);
  display.print("Sabemos OS");
  display.setTextSize(1);
  display.setTextColor(Ui::UI_SUBTEXT, Ui::UI_BACKGROUND);
  display.setCursor(87, 88);
  display.print("A iniciar...");
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
}
}

Screen currentScreen() { return screen; }
// Processo do micro-kernel que "possui" as alocacoes de cada ecra (ver MicroKernel).
MicroKernel::Proc processForScreen(Screen next) {
  switch (next) {
    case Screen::Sabemos: return MicroKernel::Proc::Sabemos;
    case Screen::Tempo: return MicroKernel::Proc::Tempo;
    case Screen::Market: return MicroKernel::Proc::Market;
    case Screen::Voice: return MicroKernel::Proc::Voz;
    case Screen::HamLocator: return MicroKernel::Proc::HamLocator;
    case Screen::HamCalc: return MicroKernel::Proc::HamCalc;
#ifndef CARDPUTER_OS_NO_MESH
    case Screen::Meshtastic: return MicroKernel::Proc::Mesh;
#endif
    default: return MicroKernel::Proc::Os;
  }
}

void setScreen(Screen next) {
  screen = next;
  MicroKernel::setActive(processForScreen(next));
}
void showMenu() {
  if (screen == Screen::Voice) Voice::close();
  screen = Screen::Menu;
  Launcher::drawMenu();
}

void drawAbout() {
  Ui::frame("SOBRE", "BACKSPACE: menu");
  auto& display = M5Cardputer.Display;
  display.setCursor(3, 27);
  display.print("Cardputer OS - v0.3");
  display.setCursor(3, 43);
  display.print("Livros, microSD, sensores, teclado.");
  display.setCursor(3, 59);
#ifdef CARDPUTER_OS_NO_MESH
  display.print("Sem LoRa (versao Lite).");
#else
  display.print("LoRa: Meshtastic (Cap LoRa-1262).");
#endif
  display.setCursor(3, 75);
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  display.print("Wi-Fi: Sabemos e Mercado.");
#else
  display.print("Wi-Fi: Sabemos.");
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  display.setCursor(3, 91);
  display.print("Cap CC1101: Sub-GHz (so rececao).");
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  display.setCursor(3, 107);
  display.print("Apps: catalogo e instalar do SD.");
#endif
}

void handleEnter() {
  if (screen == Screen::Menu) {
    screen = Launcher::selectedScreen();
    if (screen == Screen::Library) {
      Storage::openLibrary();
    } else if (screen == Screen::Sensors) {
      Ui::frame("SENSORES", "BACKSPACE: menu");
      Sensors::updateSensors(true);
    } else if (SensorApps::owns(screen)) {
      SensorApps::open(screen);
    } else if (screen == Screen::KeyboardTest) {
      KeyboardTest::clearKeyboardText();
      KeyboardTest::drawKeyboardTest();
    } else if (screen == Screen::Search) {
      Pesquisa::openPesquisa();
    } else if (screen == Screen::Processes) {
      Processes::open();
    } else if (screen == Screen::Voice) {
      Voice::open();
    } else if (screen == Screen::Sabemos) {
      Sabemos::openSabemos();
#ifndef CARDPUTER_OS_NO_MESH
    } else if (screen == Screen::Meshtastic) {
      if (Launcher::selectedLaunchKey() == 'v') {
        MeshUi::openAudio();
        return;
      }
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
      // Modo instalador: a malha nao arrancou; a app Apps explica e
      // BACKSPACE la reinicia com Meshtastic.
      if (AppStore::installerMode()) {
        if (!AppStore::meshEnabled()) {
          setScreen(Screen::Settings);
          Settings::openMeshSetting();
        } else {
          AppStore::open();
        }
        return;
      }
#endif
      MeshUi::open();
#endif
    } else if (screen == Screen::Explorer) {
      Storage::openExplorer();
    } else if (screen == Screen::Settings) {
      Settings::drawSettings();
#ifdef CARDPUTER_BLE_SCANNER
    } else if (screen == Screen::BleScanner) {
      BleScanner::open();
#endif
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
    } else if (screen == Screen::WifiCsi) {
      WifiCsi::open();
#endif
    } else if (screen == Screen::HamLocator) {
      HamLocator::open();
    } else if (screen == Screen::HamCalc) {
      HamCalc::open();
#ifdef CARDPUTER_GPS_EXPERIMENTAL
    } else if (screen == Screen::Gps) {
      Gps::open();
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
    } else if (screen == Screen::Market) {
#ifndef CARDPUTER_OS_NO_MESH
      // Com Meshtastic o Wi-Fi so liga quando uma app o pede: o Mercado
      // tenta a rede guardada (desliga o BLE ate reiniciar, como Sabemos).
      Sabemos::autoConnectSaved();
#endif
      Market::open();
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
    } else if (screen == Screen::SubGhz || screen == Screen::Rf) {
      // Ouvir e Raposa: atalhos do menu que entram ja na Sintonia.
      const char launchKey = Launcher::selectedLaunchKey();
      SubGhz::open(screen == Screen::Rf);
      if (launchKey) SubGhz::handleKey(launchKey);
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
    } else if (screen == Screen::Tempo) {
      Tempo::open();
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
    } else if (screen == Screen::Apps) {
      AppStore::open();
#endif
    } else {
      drawAbout();
    }
  } else if (screen == Screen::Settings) {
    Settings::handleEnter();
#ifdef CARDPUTER_BLE_SCANNER
  } else if (screen == Screen::BleScanner) {
    BleScanner::handleEnter();
#endif
  } else if (screen == Screen::Library || screen == Screen::Explorer) {
    Storage::handleEnter();
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  } else if (screen == Screen::FirmwareInstall) {
    FirmwareInstall::handleEnter();
  } else if (screen == Screen::Apps) {
    AppStore::handleEnter();
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  } else if (screen == Screen::SubGhz || screen == Screen::Rf) {
    SubGhz::handleEnter();
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
  } else if (screen == Screen::Tempo) {
    Tempo::handleEnter();
#endif
  }
}

void handleKey(char key) {
  if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
  if (screen == Screen::Menu) {
    if (Launcher::handleKey(key)) handleEnter();
  } else if (screen == Screen::Library || screen == Screen::Explorer ||
             screen == Screen::Reader) {
    Storage::handleKey(key);
  } else if (screen == Screen::Settings) {
    Settings::handleKey(key);
#ifdef CARDPUTER_BLE_SCANNER
  } else if (screen == Screen::BleScanner) {
    BleScanner::handleKey(key);
#endif
  } else if (SensorApps::owns(screen)) {
    SensorApps::handleKey(key);
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  } else if (screen == Screen::WifiCsi) {
    WifiCsi::handleKey(key);
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  } else if (screen == Screen::FirmwareInstall) {
    FirmwareInstall::handleKey(key);
  } else if (screen == Screen::Apps) {
    AppStore::handleKey(key);
#endif
#ifndef CARDPUTER_OS_NO_MESH
  } else if (screen == Screen::Meshtastic) {
    MeshUi::handleMeshtasticKey(key);
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  } else if (screen == Screen::SubGhz || screen == Screen::Rf) {
    SubGhz::handleKey(key);
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
  } else if (screen == Screen::Tempo) {
    Tempo::handleKey(key);
#endif
  }
}

void handleBack() {
  if (SensorApps::owns(screen)) {
    SensorApps::close();
    showMenu();
  } else if (screen == Screen::Search) {
    if (!Pesquisa::handleBack()) showMenu();
  } else if (screen == Screen::Voice) {
    if (!Voice::handleBack()) showMenu();
  } else if (screen == Screen::Processes) {
    showMenu();
  } else if (screen == Screen::Sabemos) {
    Sabemos::handleSabemosBack();
#ifndef CARDPUTER_OS_NO_MESH
  } else if (screen == Screen::Meshtastic) {
    MeshUi::close();
    showMenu();
#endif
  } else if (screen == Screen::Settings) {
    if (!Settings::handleBack()) showMenu();
#ifdef CARDPUTER_BLE_SCANNER
  } else if (screen == Screen::BleScanner) {
    if (BleScanner::close()) showMenu();
#endif
  } else if (screen == Screen::Library || screen == Screen::Reader ||
             screen == Screen::Explorer) {
    if (!Storage::handleBack()) showMenu();
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  } else if (screen == Screen::WifiCsi) {
    WifiCsi::close();
#if defined(CARDPUTER_INSTALLER_EXPERIMENTAL) && !defined(CARDPUTER_OS_NO_MESH)
    if (AppStore::installerMode() && AppStore::bootTarget() == Screen::WifiCsi) {
      AppStore::leaveInstallerMode();
    }
#endif
    showMenu();
#endif
  } else if (screen == Screen::HamLocator) {
    HamLocator::close();
    showMenu();
  } else if (screen == Screen::HamCalc) {
    HamCalc::close();
    showMenu();
#ifdef CARDPUTER_GPS_EXPERIMENTAL
  } else if (screen == Screen::Gps) {
    Gps::close();
    showMenu();
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  } else if (screen == Screen::SubGhz || screen == Screen::Rf) {
    if (!SubGhz::handleBack()) {
      SubGhz::close();
      showMenu();
    }
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
  } else if (screen == Screen::Tempo) {
    if (!Tempo::handleBack()) {
      Tempo::close();
      showMenu();
    }
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  } else if (screen == Screen::FirmwareInstall) {
    if (!FirmwareInstall::handleBack()) showMenu();
  } else if (screen == Screen::Apps) {
    if (!AppStore::handleBack()) showMenu();
#endif
  } else if (screen != Screen::Menu) {
    showMenu();
  }
}

void handleDirection(Direction direction) {
  Sound::navigate();
  if (screen == Screen::Menu) {
    Launcher::handleDirection(direction);
  } else if (screen == Screen::Library || screen == Screen::Explorer ||
             screen == Screen::Reader) {
    Storage::handleDirection(direction);
  } else if (screen == Screen::Settings) {
    Settings::handleDirection(direction);
#ifdef CARDPUTER_BLE_SCANNER
  } else if (screen == Screen::BleScanner) {
    BleScanner::handleDirection(direction);
#endif
  } else if (screen == Screen::Voice) {
    Voice::handleDirection(direction);
  } else if (screen == Screen::Search) {
    Pesquisa::handleDirection(direction);
  } else if (screen == Screen::Sabemos) {
    Sabemos::handleDirection(direction);
#ifndef CARDPUTER_OS_NO_MESH
  } else if (screen == Screen::Meshtastic) {
    MeshUi::handleDirection(direction);
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  } else if (screen == Screen::Market) {
    Market::handleDirection(direction);
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  } else if (screen == Screen::SubGhz || screen == Screen::Rf) {
    SubGhz::handleDirection(direction);
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
  } else if (screen == Screen::Tempo) {
    Tempo::handleDirection(direction);
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  } else if (screen == Screen::Apps) {
    AppStore::handleDirection(direction);
#endif
  }
}

bool arrowKey(char key, Direction& direction, uint8_t& bit) {
  switch (key) {
    case ';': case ':': direction = Direction::Up; bit = 1; return true;
    case '.': case '>': direction = Direction::Down; bit = 2; return true;
    case ',': case '<': direction = Direction::Left; bit = 4; return true;
    case '/': case '?': direction = Direction::Right; bit = 8; return true;
    default: return false;
  }
}

// Alguma app esta a transferir por Wi-Fi (nao desligar o Wi-Fi agora).
bool wifiAppBusy() {
  bool busy = Sabemos::busy();
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  busy = busy || AppStore::busy();
#endif
  return busy;
}

void processKeys(const Keyboard_Class::KeysState& keys, bool pressed) {
  static uint8_t heldArrows = 0;
  if (screen == Screen::KeyboardTest) {
    heldArrows = 0;
    KeyboardTest::processKeyboardTestKeys(keys);
    return;
  }
  Keyboard_Class::KeysState filtered = keys;
  filtered.word.clear();
  uint8_t present = 0;
  // Num campo de texto (pesquisa/alerta do Mercado), ; , . / sao texto:
  // permite escrever precos decimais e simbolos como BRK.B.
  bool textInput = false;
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  textInput = screen == Screen::Market && Market::wantsTextInput();
#endif
  textInput = textInput || screen == Screen::Search;
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  textInput = textInput || (screen == Screen::WifiCsi && WifiCsi::wantsTextInput());
#endif
#ifndef CARDPUTER_OS_NO_MESH
  textInput = textInput || (screen == Screen::Meshtastic && MeshUi::wantsTextInput());
#endif
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  textInput = textInput || ((screen == Screen::SubGhz || screen == Screen::Rf) && SubGhz::wantsTextInput());
#endif
  if (pressed && !keys.fn) {
    if (keys.enter) Sound::select();
    else if (keys.del) Sound::back();
  }
  for (char key : keys.word) {
    Direction direction = Direction::Up;
    uint8_t bit = 0;
    // Fn+= / Fn++ aumenta e Fn+- / Fn+_ diminui o volume de todos os sons.
    if (pressed && keys.fn && (key == '=' || key == '+' || key == '-' || key == '_')) {
      Sound::changeVolume((key == '=' || key == '+') ? 24 : -24);
      continue;
    }
    if (!textInput && arrowKey(key, direction, bit)) {
      present |= bit;
      if (!(heldArrows & bit) && !keys.del && !keys.enter) {
        handleDirection(direction);
      }
      heldArrows |= bit;
      continue;
    }
    filtered.word.push_back(key);
  }
  heldArrows &= present;

  if (screen == Screen::Search) {
    Pesquisa::processPesquisaKeys(filtered);
  } else if (screen == Screen::Voice && !filtered.del) {
    Voice::processKeys(filtered);
  } else if (screen == Screen::HamLocator && !filtered.del) {
    HamLocator::processKeys(filtered);
  } else if (screen == Screen::HamCalc && !filtered.del) {
    HamCalc::processKeys(filtered);
#ifdef CARDPUTER_GPS_EXPERIMENTAL
  } else if (screen == Screen::Gps && !filtered.del) {
    Gps::processKeys(filtered);
#endif
  } else if (screen == Screen::Processes && !filtered.del && !filtered.enter) {
    Processes::processKeys(filtered);
  } else if (screen == Screen::Sabemos) {
    Sabemos::processSabemosKeys(filtered);
#ifndef CARDPUTER_OS_NO_MESH
  } else if (screen == Screen::Meshtastic) {
    if (pressed) MeshUi::processMeshtasticKeys(filtered);
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  } else if (screen == Screen::Market) {
    Market::processMarketKeys(filtered);
#endif
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  } else if (screen == Screen::WifiCsi && WifiCsi::capturesKeys()) {
    if (pressed) WifiCsi::processKeys(filtered);
#endif
  } else if (pressed && filtered.del) {
    handleBack();
  } else if (pressed && filtered.enter) {
    handleEnter();
  } else if (pressed) {
    for (char key : filtered.word) handleKey(key);
  }
}
}

void setup() {
  CPOS_STAGE(1);
  auto config = M5.config();
  config.internal_imu = true;
  config.external_imu = false;
#ifdef ESP_PLATFORM
  // Com ARDUINO_USB_MODE=1 (USB-Serial-JTAG) o core nao chama Serial.begin()
  // e o M5Unified so o faz com serial_baudrate != 0 (por omissao e 0): sem
  // isto, todos os registos pela USB eram descartados e nada era lido.
  config.serial_baudrate = 115200;
#endif
  M5Cardputer.begin(config, true);
  // Mutex do barramento I2C: criado antes de qualquer tarefa de sensor.
  CardputerOS::AppTask::i2cBus().begin();
  CPOS_STAGE(2);
  M5Cardputer.Display.setRotation(0);
  M5Cardputer.Display.setBrightness(255);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setTextFont(1);
  // O SD monta-se antes do espelho (~65 KB residentes): depois, a heap fica
  // fragmentada e a montagem falha com erros de CRC e GO_IDLE_STATE.
  // O CAP LoRa-1262 partilha SCK/MISO/MOSI com o microSD (GPIO 40/39/14). Antes de o
  // radio ser configurado, o seu CS (GPIO 5) pode ficar baixo e o SX1262 responder no
  // MISO, o que corrompe a montagem do cartao. Deseleciona-se o radio primeiro.
  pinMode(CardputerOS::BoardPins::LORA_CS, OUTPUT);
  digitalWrite(CardputerOS::BoardPins::LORA_CS, HIGH);
  CardputerOS::SdBus::begin();
  CardputerOS::SdBus::mount(true);
#ifdef CARDPUTER_DEBUG_MIRROR
  CPOS_STAGE(3);
  CardputerOS::DebugMirror::begin();
  CPOS_STAGE(4);
  Serial.println("[I] arranque: espelho pronto");
#endif
  CardputerOS::drawBoot();
  for (int i = 0; i < 150; ++i) {
    {
      CardputerOS::AppTask::BusGuard bus;  // teclado TCA8418 no barramento I2C
      M5Cardputer.update();
    }
#ifdef CARDPUTER_DEBUG_MIRROR
    CardputerOS::DebugMirror::update();
#endif
    delay(10);
  }
  CardputerOS::Sound::begin();
#ifdef CARDPUTER_OS_NO_MESH
  // Sem Meshtastic, o Wi-Fi pode ligar logo no arranque a rede guardada
  // (cifrada no microSD); com Meshtastic, so quando uma app o pede.
  CardputerOS::Sabemos::autoConnectSaved();
#endif
  CPOS_STAGE(5);
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  // Arranque pedido pela app Apps (modo instalador): sem Meshtastic, para
  // haver memoria para Wi-Fi + HTTPS; abre logo a app.
  const bool installerBoot = CardputerOS::AppStore::takeInstallerBoot();
#else
  const bool installerBoot = false;
#endif
  (void)installerBoot;
#ifndef CARDPUTER_OS_NO_MESH
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  if (!CardputerOS::AppStore::installerMode()) MeshtasticApp::begin();
  else CPOS_LOGI("arranque", "Meshtastic parado");
#else
  MeshtasticApp::begin();
#endif
#endif
  // Depois do Meshtastic (ele aloca os pools no arranque; uma reserva antes
  // dele provocou bad_alloc e loop de panico): bloco contiguo para Wi-Fi/TLS.
  CardputerOS::MemoryManager::reserveForWifi();
  CardputerOS::MemoryManager::logMemory("arranque");
  // Micro-kernel: orcamento de heap da Sabemos (feed + TLS/HTTP), fase 1.
  CardputerOS::MicroKernel::setBudget(CardputerOS::MicroKernel::Proc::Sabemos, 40u * 1024u);
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  if (installerBoot) {
#ifdef CARDPUTER_BLE_SCANNER
    if (CardputerOS::AppStore::bootTarget() == CardputerOS::Screen::BleScanner) {
      CardputerOS::setScreen(CardputerOS::Screen::BleScanner);
      CardputerOS::BleScanner::open(true);
    } else
#endif
#if defined(CARDPUTER_WIFI_CSI_EXPERIMENTAL) && defined(CARDPUTER_WIFI_SETUP_EXPERIMENTAL)
    if (CardputerOS::AppStore::bootTarget() == CardputerOS::Screen::WifiCsi) {
      CardputerOS::setScreen(CardputerOS::Screen::WifiCsi);
      CardputerOS::WifiCsi::openWifiSetup();
    } else
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
    if (CardputerOS::AppStore::bootTarget() == CardputerOS::Screen::Tempo) {
      CardputerOS::setScreen(CardputerOS::Screen::Tempo);
      CardputerOS::Tempo::open();
    } else
#endif
    if (CardputerOS::AppStore::bootTarget() == CardputerOS::Screen::Sabemos) {
      CardputerOS::setScreen(CardputerOS::Screen::Sabemos);
      CardputerOS::Sabemos::openSabemos();
    } else
    CardputerOS::AppStore::open();
  } else
#endif
  {
#if defined(CARDPUTER_INSTALLER_EXPERIMENTAL) && !defined(CARDPUTER_OS_NO_MESH)
    if (!CardputerOS::AppStore::meshPreferenceAvailable()) {
      CardputerOS::setScreen(CardputerOS::Screen::Settings);
      CardputerOS::Settings::showMeshPreferenceError();
      CardputerOS::Settings::drawSettings();
    } else
#endif
    CardputerOS::Launcher::drawMenu();
  }
  CPOS_STAGE(6);
#ifdef CARDPUTER_DEBUG_MIRROR
  Serial.println("[I] arranque: menu desenhado");
#endif
}

void loop() {
  using namespace CardputerOS;
  // Tempo deste ciclo vai para o processo ativo (ver a app Processos).
  struct CpuScope {
    uint32_t start = micros();
    ~CpuScope() { MicroKernel::addCpuMicros(MicroKernel::active(), micros() - start); }
  } cpuScope;
  CPOS_STAGE(10);
#ifdef CARDPUTER_DEBUG_MIRROR
  ++cpos_loops;
#endif
  {
    AppTask::BusGuard bus;  // teclado TCA8418 no barramento I2C (tarefas de sensores podem usar o IMU)
    M5Cardputer.update();
  }
  CPOS_STAGE(11);
#ifndef CARDPUTER_OS_NO_MESH
  MeshtasticApp::update();
#endif
  if (M5Cardputer.Keyboard.isChange()) {
    const bool pressed = M5Cardputer.Keyboard.isPressed();
    Keyboard_Class::KeysState keys = M5Cardputer.Keyboard.keysState();
#ifdef CARDPUTER_DEBUG_MIRROR
    DebugMirror::notifyKeys(keys, pressed);
#endif
    processKeys(keys, pressed);
  }
  CPOS_STAGE(12);
  Sensors::updateSensors();
  SensorApps::background();
  SensorApps::update();
  MemoryManager::update(currentScreen(), millis(), wifiAppBusy());
  CPOS_STAGE(13);
  Sabemos::updateSabemos();
  CPOS_STAGE(14);
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
  if (currentScreen() == Screen::WifiCsi) WifiCsi::update();
#endif
#ifdef CARDPUTER_BLE_SCANNER
  if (currentScreen() == Screen::BleScanner) BleScanner::update();
#endif
#ifdef CARDPUTER_GPS_EXPERIMENTAL
  if (currentScreen() == Screen::Gps) Gps::update();
#endif
#ifdef CARDPUTER_MARKET_EXPERIMENTAL
  if (currentScreen() == Screen::Market) Market::update();
#endif
  if (currentScreen() == Screen::Search) Pesquisa::update();
  if (currentScreen() == Screen::Processes) Processes::update();
  if (currentScreen() == Screen::Voice) Voice::update();
  // Sons do Meshtastic (WAV no microSD): alimenta o altifalante em qualquer ecra.
  MeshSounds::update();
  // Leitura de mensagens do Meshtastic (sintetizador de fala): alimenta o altifalante.
  CardputerOS::Speech::update();
#ifdef CARDPUTER_SUBGHZ_EXPERIMENTAL
  if (currentScreen() == Screen::SubGhz || currentScreen() == Screen::Rf) SubGhz::update();
#endif
#ifdef CARDPUTER_TEMPO_EXPERIMENTAL
  if (currentScreen() == Screen::Tempo) Tempo::update();
#endif
#ifdef CARDPUTER_INSTALLER_EXPERIMENTAL
  FirmwareInstall::update();
  AppStore::update();
#endif
#ifndef CARDPUTER_OS_NO_MESH
  MeshUi::update();
#endif
#ifdef CARDPUTER_DEBUG_MIRROR
  CPOS_STAGE(15);
  DebugMirror::update();
#endif
  CPOS_STAGE(16);
  delay(10);
}
