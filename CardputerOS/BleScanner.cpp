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
enum class View { List, Radar, Signal };
State state = State::Confirm;
View view = View::List;
const char* error = nullptr;
uint32_t started = 0;
uint32_t lastDraw = 0;
uint32_t lastStatus = 0;
uint32_t lastSample = 0;
size_t page = 0;
bool ownsStack = false;
std::atomic<bool> initialized{false};
portMUX_TYPE observationsLock = portMUX_INITIALIZER_UNLOCKED;
BleObservations::Table observations;
BleObservations::SignalHistory history;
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

void drawRadar(const BleObservations::Table& copy) {
  auto& display = M5Cardputer.Display;
  constexpr int cx = 53, cy = 67, radius = 37;
  display.drawCircle(cx, cy, radius, Ui::UI_SUBTEXT);
  display.drawCircle(cx, cy, radius / 2, Ui::UI_SUBTEXT);
  display.drawLine(cx - radius, cy, cx + radius, cy, Ui::UI_TILE);
  display.drawLine(cx, cy - radius, cx, cy + radius, Ui::UI_TILE);
  for (size_t i = 0; i < copy.count(); ++i) {
    const float distance = BleObservations::estimatedMetres(copy.at(i).rssi);
    const float scaled = distance < 20.0f ? distance / 20.0f : 1.0f;
    const float angle = static_cast<float>(i) * 6.2831853f / BleObservations::CAPACITY;
    const int x = cx + static_cast<int>(std::cos(angle) * radius * scaled);
    const int y = cy + static_cast<int>(std::sin(angle) * radius * scaled);
    display.drawCircle(x, y, 2, Ui::UI_POSITIVE);
  }
  display.setCursor(100, 29);
  display.print(t("RADAR BLE", "BLE RADAR", "RADAR BLE", "RADAR BLE"));
  display.setCursor(100, 43);
  display.printf(t("Observados: %u%s", "Seen: %u%s", "Vistos: %u%s", "Vus: %u%s"),
                 static_cast<unsigned>(copy.count()), copy.overflow() ? "+" : "");
  display.setCursor(100, 58);
  display.print(t("Angulo ficticio", "Angle is arbitrary",
                  "Angulo ficticio", "Angle arbitraire"));
  display.setCursor(100, 72);
  display.print(t("Raio: ~0-20 m", "Radius: ~0-20 m",
                  "Radio: ~0-20 m", "Rayon: ~0-20 m"));
  display.setCursor(100, 86);
  display.print(t("Nao calibrado", "Uncalibrated",
                  "Sin calibrar", "Non calibre"));
}

void drawSignal() {
  auto& display = M5Cardputer.Display;
  display.setCursor(4, 22);
  display.print(t("RSSI: malha temporal", "RSSI: time mesh",
                  "RSSI: malla temporal", "RSSI: maillage temps"));
  display.setCursor(4, 103);
  display.print("2s  -55/-70/-85dBm  max8+");
  if (!history.count()) {
    display.setCursor(4, 50);
    display.print(t("A recolher sinal...", "Collecting signal...",
                    "Recogiendo senal...", "Collecte du signal..."));
    return;
  }
  display.setCursor(4, 40);
  display.print(t("forte", "strong", "fuerte", "fort"));
  display.setCursor(4, 91);
  display.print(t("fraco", "weak", "debil", "faible"));
  // X is time, depth is RSSI band, and height is the number of devices.
  for (size_t s = 0; s < history.count(); ++s) {
    for (size_t band = 0; band < BleObservations::SignalHistory::BANDS; ++band) {
      const auto x = [](size_t sample, size_t b) {
        return 36 + static_cast<int>(sample) * 22 + static_cast<int>(b) * 9;
      };
      const auto y = [](size_t b, uint8_t count) {
        const int height = count < 8 ? count : 8;
        return 94 - static_cast<int>(b) * 8 - height * 3;
      };
      const int x1 = x(s, band);
      const int y1 = y(band, history.at(s, band));
      if (s)
        display.drawLine(x(s - 1, band), y(band, history.at(s - 1, band)),
                         x1, y1, Ui::UI_ACCENT);
      if (band)
        display.drawLine(x(s, band - 1), y(band - 1, history.at(s, band - 1)),
                         x1, y1, Ui::UI_POSITIVE);
    }
  }
}

void draw() {
  const char* footer = state == State::Confirm
    ? t("ENTER iniciar  DEL voltar", "ENTER start  DEL back",
        "ENTER iniciar  DEL volver", "ENTER lancer  DEL retour")
    : state == State::Initializing
      ? t("Aguarde", "Please wait", "Espere", "Patientez")
      : state == State::Scanning
        ? t("V vista  setas  DEL sair", "V view  arrows  DEL exit",
            "V vista  flechas  DEL salir", "V vue  fleches  DEL sortie")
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
  if (view == View::Radar) {
    drawRadar(copy);
    return;
  }
  if (view == View::Signal) {
    drawSignal();
    return;
  }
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
  // A reserva do Wi-Fi (36 KB) ocupa o bloco contiguo que o BLE precisa; o BLE
  // nao a usa e ao sair o aparelho reinicia, por isso a reserva volta no arranque.
  MemoryManager::releaseReserveForWifi();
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
  view = View::List;
  error = nullptr;
  page = 0;
  ownsStack = false;
  scan = nullptr;
  portENTER_CRITICAL(&observationsLock);
  observations.clear();
  portEXIT_CRITICAL(&observationsLock);
  history.clear();
  if (alreadyConfirmed) start();
  else draw();
}

void update() {
  if (state == State::Initializing && initialized.load()) {
    ownsStack = true;
    scan = NimBLEDevice::getScan();
    // Procura ativa: pede as respostas de scan, onde a maioria dos dispositivos
    // envia o nome (a passiva so ve o anuncio principal, sem nome).
    scan->setActiveScan(true);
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
    CPOS_LOGI("ble", "procura ativa iniciada");
    lastDraw = 0;
    lastSample = millis();
  }
  if (state == State::Scanning && !scan->isScanning()) {
    fail(t("Procura BLE interrompida.", "BLE scan stopped.",
           "Busqueda BLE interrumpida.", "Recherche BLE interrompue."));
    return;
  }
  if (state == State::Scanning && static_cast<uint32_t>(millis() - lastSample) >= 2000) {
    lastSample = millis();
    BleObservations::Table copy;
    portENTER_CRITICAL(&observationsLock);
    observations.expire(lastSample);
    copy = observations;
    portEXIT_CRITICAL(&observationsLock);
    history.sample(copy);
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
  if (key == 'v' && state == State::Scanning) {
    view = view == View::List ? View::Radar : view == View::Radar ? View::Signal : View::List;
    draw();
  }
}

void handleDirection(Direction direction) {
  if (state != State::Scanning || view != View::List) return;
  if ((direction == Direction::Up || direction == Direction::Left) && page) --page;
  if (direction == Direction::Down || direction == Direction::Right) ++page;
  draw();
}

bool close() {
  if (state == State::Initializing) return false;
  if (ownsStack) {
    CPOS_LOGI("ble", "a reiniciar para libertar Bluetooth");
    delay(100);
    ESP.restart();
    return false;
  }
  portENTER_CRITICAL(&observationsLock);
  observations.clear();
  portEXIT_CRITICAL(&observationsLock);
  history.clear();
  if (AppStore::installerMode() && AppStore::bootTarget() == Screen::BleScanner)
    AppStore::leaveInstallerMode();
  return true;
}

bool radioActive() {
  return state == State::Initializing || ownsStack;
}
}
}
