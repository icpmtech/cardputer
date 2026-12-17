#include "BleScanner.h"

#include "AppStore.h"
#include "BleObservations.h"
#include "DebugLog.h"
#include "Language.h"
#include "MemoryManager.h"
#include "Sabemos.h"
#include "Ui.h"
#ifdef CARDPUTER_DEBUG_MIRROR
#include "DebugMirror.h"
#endif

#include <M5Cardputer.h>
#include <NimBLEDevice.h>
#include <atomic>
#include <cstdio>
#include <nvs_flash.h>

namespace CardputerOS {
namespace BleScanner {
namespace {
enum class State { Confirm, Initializing, Scanning, Error };
State state = State::Confirm;
const char* error = nullptr;
uint32_t started = 0;
uint32_t lastDraw = 0;
uint32_t lastStatus = 0;
size_t page = 0;
bool ownsStack = false;
std::atomic<bool> initialized{false};
portMUX_TYPE observationsLock = portMUX_INITIALIZER_UNLOCKED;
BleObservations::Table observations;
NimBLEScan* scan = nullptr;

const char* t(const char* pt, const char* en, const char* es, const char* fr) {
  return Language::text(pt, en, es, fr);
}

class Callbacks : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice* device) override {
    const NimBLEAddress address = device->getAddress();
    const std::string name = device->haveName() ? device->getName() : "";
    const int rssi = device->getRSSI();
    if (rssi >= 0 || rssi < -127) return;
    const uint32_t now = millis();
    portENTER_CRITICAL(&observationsLock);
    observations.observe(address.getNative(), address.getType(), name.c_str(), rssi, now);
    portEXIT_CRITICAL(&observationsLock);
  }
};
Callbacks callbacks;

void draw() {
  const char* footer = state == State::Confirm
    ? t("ENTER iniciar  DEL voltar", "ENTER start  DEL back",
        "ENTER iniciar  DEL volver", "ENTER lancer  DEL retour")
    : state == State::Initializing
      ? t("Aguarde", "Please wait", "Espere", "Patientez")
      : state == State::Scanning
        ? t("setas paginas  DEL voltar", "arrows pages  DEL back",
            "flechas paginas  DEL volver", "fleches pages  DEL retour")
        : t("DEL voltar", "DEL back", "DEL volver", "DEL retour");
  Ui::frame(t("PROCURA BLE", "BLE SCANNER", "BUSQUEDA BLE", "RECHERCHE BLE"), footer);
  auto& display = M5Cardputer.Display;
  display.setTextColor(Ui::UI_TEXT, Ui::UI_BACKGROUND);
  if (state == State::Confirm) {
    display.setCursor(4, 29);
    display.print(t("Wi-Fi sera desligado.", "Wi-Fi will be turned off.",
                    "Se apagara el Wi-Fi.", "Wi-Fi sera desactive."));
    display.setCursor(4, 42);
    display.print(t("Meshtastic sera interrompido.", "Meshtastic will be stopped.",
                    "Meshtastic se detendra.", "Meshtastic sera arrete."));
    display.setCursor(4, 55);
    display.print(t("Pode ser necessario reiniciar.", "A restart may be needed.",
                    "Puede requerir reinicio.", "Un redemarrage peut etre requis."));
    display.setCursor(4, 77);
    display.print(t("BLE: distancia muito aproximada.", "BLE: distance is only a rough guess.",
                    "BLE: distancia muy aproximada.", "BLE: distance tres approximative."));
    return;
  }
  if (state == State::Initializing) {
    display.setCursor(4, 35);
    display.print(t("A iniciar Bluetooth...", "Starting Bluetooth...",
                    "Iniciando Bluetooth...", "Demarrage Bluetooth..."));
    if (static_cast<uint32_t>(millis() - started) >= 10000) {
      display.setCursor(4, 55);
      display.print(t("Demasiado tempo: reinicie o aparelho.",
                      "Taking too long: restart the device.",
                      "Demasiado tiempo: reinicie el equipo.",
                      "Trop long: redemarrez l'appareil."));
    }
    return;
  }
  if (state == State::Error) {
    display.setCursor(4, 35);
    display.print(error);
    return;
  }

  BleObservations::Table copy;
  portENTER_CRITICAL(&observationsLock);
  observations.expire(millis());
  copy = observations;
  portEXIT_CRITICAL(&observationsLock);
  const size_t pages = copy.count() ? (copy.count() + 2) / 3 : 1;
  if (page >= pages) page = pages - 1;
  display.setCursor(4, 23);
  display.printf(t("Observados 30s: %u%s  Pag %u/%u",
                   "Seen 30s: %u%s  Page %u/%u",
                   "Vistos 30s: %u%s  Pag %u/%u",
                   "Vus 30s: %u%s  Page %u/%u"),
                 static_cast<unsigned>(copy.count()), copy.overflow() ? "+" : "",
                 static_cast<unsigned>(page + 1), static_cast<unsigned>(pages));
  if (!copy.count()) {
    display.setCursor(4, 49);
    display.print(t("A procurar dispositivos BLE...",
                    "Looking for BLE devices...",
                    "Buscando dispositivos BLE...",
                    "Recherche des appareils BLE..."));
  }
  for (size_t row = 0; row < 3 && page * 3 + row < copy.count(); ++row) {
    const auto& device = copy.at(page * 3 + row);
    display.setCursor(4, 39 + static_cast<int>(row) * 21);
    display.printf("%u. %.19s", static_cast<unsigned>(page * 3 + row + 1),
                   device.name[0] ? device.name
                                  : t("Sem nome", "Unnamed", "Sin nombre", "Sans nom"));
    display.setCursor(15, 49 + static_cast<int>(row) * 21);
    const float metres = BleObservations::estimatedMetres(device.rssi);
    if (metres > 99.0f)
      display.printf("%d dBm   ~>99 m", device.rssi);
    else
      display.printf("%d dBm   ~%.1f m", device.rssi, static_cast<double>(metres));
  }
  display.setCursor(4, 105);
  display.print(t("~m: estimativa nao calibrada",
                  "~m: uncalibrated estimate",
                  "~m: estimacion sin calibrar",
                  "~m: estimation non calibree"));
}

void fail(const char* message) {
  error = message;
  state = State::Error;
  CPOS_LOGE("ble", "%s", message);
  draw();
}

void initializeTask(void*) {
  NimBLEDevice::init("Cardputer");
  initialized.store(true);
  vTaskDelete(nullptr);
}

void start() {
  if (Sabemos::busy() || AppStore::busy()) {
    fail(t("Transferencia ativa: tente depois.",
           "Transfer active: try again later.",
           "Transferencia activa: vuelva luego.",
           "Transfert actif: reessayez plus tard."));
    return;
  }
  if (!AppStore::installerMode()) {
    AppStore::restartWithoutMesh(Screen::BleScanner);
    return;
  }
  MemoryManager::releaseWifi();
  if (MemoryManager::stats().wifiOn) {
    fail(t("Falha ao desligar Wi-Fi.", "Could not turn off Wi-Fi.",
           "No se pudo apagar Wi-Fi.", "Echec de l'arret du Wi-Fi."));
    return;
  }
  Sabemos::cancelAutoConnect();
  if (NimBLEDevice::getInitialized()) {
    fail(t("Bluetooth ocupado. Reinicie.",
           "Bluetooth busy. Restart.",
           "Bluetooth ocupado. Reinicie.",
           "Bluetooth occupe. Redemarrez."));
    return;
  }
#ifdef CARDPUTER_DEBUG_MIRROR
  DebugMirror::pauseForBle();
#endif
  const auto memory = MemoryManager::stats();
  if (memory.freeHeap < 90u * 1024u || memory.largestBlock < 16u * 1024u) {
    fail(t("Sem memoria para Bluetooth.", "Not enough Bluetooth memory.",
           "Memoria insuficiente para BLE.", "Memoire Bluetooth insuffisante."));
    return;
  }
  const esp_err_t nvs = nvs_flash_init();
  if (nvs != ESP_OK) {
    CPOS_LOGE("ble", "NVS: %d", static_cast<int>(nvs));
    fail(t("Erro NVS; Bluetooth nao iniciado.", "NVS error; BLE not started.",
           "Error NVS; BLE no iniciado.", "Erreur NVS; BLE non demarre."));
    return;
  }
  initialized.store(false);
  state = State::Initializing;
  started = millis();
  lastStatus = started;
  draw();
  if (xTaskCreate(initializeTask, "ble-init", 4096, nullptr, 1, nullptr) != pdPASS)
    fail(t("Falha ao iniciar Bluetooth.", "Could not start Bluetooth.",
           "Error al iniciar Bluetooth.", "Echec du demarrage Bluetooth."));
}
}

void open(bool alreadyConfirmed) {
  state = State::Confirm;
  error = nullptr;
  page = 0;
  ownsStack = false;
  scan = nullptr;
  portENTER_CRITICAL(&observationsLock);
  observations.clear();
  portEXIT_CRITICAL(&observationsLock);
  if (alreadyConfirmed) start();
  else draw();
}

void update() {
  if (state == State::Initializing && initialized.load()) {
    ownsStack = true;
    scan = NimBLEDevice::getScan();
    scan->setActiveScan(false);
    scan->setAdvertisedDeviceCallbacks(&callbacks, true);
    scan->setMaxResults(0);
    scan->setInterval(100);
    scan->setWindow(60);
    if (!scan->start(0, nullptr)) {
      fail(t("Falha na procura BLE.", "BLE scan failed.",
             "Error al buscar BLE.", "Echec de recherche BLE."));
      return;
    }
    state = State::Scanning;
    CPOS_LOGI("ble", "procura passiva iniciada");
    lastDraw = 0;
  }
  if (state == State::Scanning && !scan->isScanning()) {
    fail(t("Procura BLE interrompida.", "BLE scan stopped.",
           "Busqueda BLE interrumpida.", "Recherche BLE interrompue."));
    return;
  }
  if ((state == State::Scanning || state == State::Initializing) &&
      static_cast<uint32_t>(millis() - lastDraw) >= 500) {
    lastDraw = millis();
    draw();
  }
  if (state == State::Scanning &&
      static_cast<uint32_t>(millis() - lastStatus) >= 10000) {
    lastStatus = millis();
    portENTER_CRITICAL(&observationsLock);
    observations.expire(lastStatus);
    const unsigned count = static_cast<unsigned>(observations.count());
    const bool overflow = observations.overflow();
    portEXIT_CRITICAL(&observationsLock);
    CPOS_LOGI("ble", "observados nos ultimos 30s: %u%s", count, overflow ? "+" : "");
    (void)count;
    (void)overflow;
  }
}

void handleEnter() {
  if (state == State::Confirm) start();
}

void handleKey(char key) {
  if (key == 'y' && state == State::Confirm) start();
  if (key == 'n' && state == State::Confirm) {
    if (close()) showMenu();
  }
}

void handleDirection(Direction direction) {
  if (state != State::Scanning) return;
  if ((direction == Direction::Up || direction == Direction::Left) && page) --page;
  if (direction == Direction::Down || direction == Direction::Right) ++page;
  draw();
}

bool close() {
  if (state == State::Initializing) return false;
  if (scan && scan->isScanning() && !scan->stop()) {
    fail(t("Falha ao parar BLE. Reinicie.", "Could not stop BLE. Restart.",
           "No se pudo parar BLE. Reinicie.", "Echec arret BLE. Redemarrez."));
    return false;
  }
  if (ownsStack) {
    NimBLEDevice::deinit(true);
    if (NimBLEDevice::getInitialized()) {
      fail(t("Falha ao libertar BLE. Reinicie.", "Could not release BLE. Restart.",
             "Error al liberar BLE. Reinicie.", "Echec liberation BLE. Redemarrez."));
      return false;
    }
    scan = nullptr;
    ownsStack = false;
  }
  portENTER_CRITICAL(&observationsLock);
  observations.clear();
  portEXIT_CRITICAL(&observationsLock);
  if (AppStore::installerMode() && AppStore::bootTarget() == Screen::BleScanner)
    AppStore::leaveInstallerMode();
  return true;
}

bool radioActive() {
  return state == State::Initializing || ownsStack;
}
}
}
