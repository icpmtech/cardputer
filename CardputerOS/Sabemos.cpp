#include "Sabemos.h"
#include "SabemosFeed.h"
#include "Navigation.h"
#include "Ui.h"
#include "DebugLog.h"
#include "WifiVault.h"
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
#include "Settings.h"
#include "WifiDiagnostics.h"
#endif
#ifndef CARDPUTER_OS_NO_MESH
#include "MeshtasticApp.h"
#endif
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <atomic>
#include <new>
#ifdef ARDUINO
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <time.h>
#endif

namespace CardputerOS {
namespace Sabemos {
using namespace Ui;
namespace {

constexpr size_t WIFI_SSID_CAPACITY = 32;
constexpr size_t WIFI_PASSWORD_CAPACITY = 63;
constexpr size_t SABEMOS_INPUT_CAPACITY = WIFI_PASSWORD_CAPACITY;
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000;
constexpr uint32_t TIME_SYNC_TIMEOUT_MS = 20000;
enum class SabemosPhase {
  Idle, EnterSsid, EnterPassword, Connecting, SyncingTime, Fetching,
  List, Article, Error
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  , Scanning, Networks, WifiReady
#endif
};
SabemosPhase sabemosPhase = SabemosPhase::Idle;
SabemosItem sabemosItems[MAX_SABEMOS_ITEMS] = {};
size_t sabemosItemCount = 0;
size_t selectedSabemosItem = 0;
size_t articleScrollLine = 0;
char wifiSsid[WIFI_SSID_CAPACITY + 1] = {};
char wifiPassword[WIFI_PASSWORD_CAPACITY + 1] = {};
// Ligacao automatica, no arranque, a ultima rede guardada.
[[maybe_unused]] bool autoConnecting = false;
[[maybe_unused]] uint32_t autoConnectStarted = 0;
char sabemosInput[SABEMOS_INPUT_CAPACITY + 1] = {};
size_t sabemosInputLength = 0;
#ifdef ARDUINO
uint32_t sabemosPhaseStarted = 0;
#endif
char sabemosError[72] = {};
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
constexpr size_t MAX_WIFI_NETWORKS = 10;
struct WifiNetwork { char ssid[WIFI_SSID_CAPACITY + 1]; int rssi; bool open; };
WifiNetwork wifiNetworks[MAX_WIFI_NETWORKS] = {};
size_t wifiNetworkCount = 0;
size_t selectedWifiNetwork = 0;
bool wifiSettingsOnly = false;
bool showWifiPassword = false;
bool wifiSsidFromScan = false;
char wifiLogMessage[48] = {};
char wifiStatusMessage[48] = {};
#ifdef ARDUINO
bool wifiScanPending = false;
std::atomic<int> wifiDisconnectReason{-1};
std::atomic<bool> wifiCaptureReason{false};
bool wifiEventRegistered = false;
int wifiBeginStatus = -1;
#endif
#endif
#ifdef ARDUINO
portMUX_TYPE sabemosFetchMux = portMUX_INITIALIZER_UNLOCKED;
bool sabemosFetchFinished = false;
bool sabemosFetchSucceeded = false;
char sabemosFetchError[72] = {};
#endif
}
void startSabemosConnection();
void drawSabemos();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void startWifiScan();

void returnFromWifi() {
  showWifiPassword = false;
  if (wifiSettingsOnly) {
    wifiSettingsOnly = false;
    if (sabemosPhase != SabemosPhase::Fetching) sabemosPhase = SabemosPhase::Idle;
    setScreen(Screen::Settings);
    Settings::drawSettings();
  } else {
    showMenu();
  }
}
#endif

void drawSabemosSetup() {
  const bool passwordEntry = sabemosPhase == SabemosPhase::EnterPassword;
  frame(passwordEntry ? "SABEMOS | PALAVRA-PASSE" : "SABEMOS | WI-FI",
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
        passwordEntry ? "TAB: mostrar/ocultar  ENTER: ligar"
                      : "ENTER: continuar  BACKSPACE: apagar");
#else
        "ENTER: continuar  BACKSPACE: apagar");
#endif
  auto& display = M5Cardputer.Display;
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 25);
  display.print(passwordEntry ? "Palavra-passe (cifrada no SD):"
                              : "Nome da rede Wi-Fi (SSID):");
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 43);
  if (passwordEntry) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    const size_t first = sabemosInputLength > 36 ? sabemosInputLength - 36 : 0;
    for (size_t i = first; i < sabemosInputLength; ++i) {
      display.print(showWifiPassword ? sabemosInput[i] : '*');
    }
#else
    for (size_t i = 0; i < sabemosInputLength; ++i) display.print("*");
#endif
  } else {
    display.print(sabemosInput);
  }
  display.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  display.setCursor(3, 66);
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (passwordEntry) {
    display.print(showWifiPassword ? "ATENCAO: texto visivel!" : "Texto oculto.");
  } else {
    display.print("Rede guardada cifrada no microSD.");
  }
#else
  display.print("Rede guardada cifrada no microSD.");
#endif
  display.setCursor(3, 82);
#ifndef CARDPUTER_OS_NO_MESH
  MeshtasticApp::Status meshStatus = {};
  if (MeshtasticApp::getStatus(meshStatus) &&
      meshStatus.bluetoothEnabled) {
    display.print("Wi-Fi desliga BLE ate reiniciar.");
  } else {
    display.print("Teclado integrado: escreve aqui.");
  }
#else
  display.print("Teclado integrado: escreve aqui.");
#endif
  if (sabemosError[0]) {
    display.setTextColor(UI_ACCENT, UI_BACKGROUND);
    display.setCursor(3, 98);
    display.print(sabemosError);
  }
}

#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void drawWifiNetworks() {
  frame("WI-FI | REDES 2.4 GHZ", "setas ENTER M manual R procurar");
  auto& display = M5Cardputer.Display;
  if (!wifiNetworkCount) {
    display.setCursor(3, 30);
    display.print("Sem redes. M: entrada manual.");
    return;
  }
  const size_t first = (selectedWifiNetwork / 7) * 7;
  for (size_t i = first; i < wifiNetworkCount && i < first + 7; ++i) {
    display.setCursor(3, 23 + static_cast<int>(i - first) * 11);
    display.printf("%c %.23s %d%s", i == selectedWifiNetwork ? '>' : ' ',
                   wifiNetworks[i].ssid, wifiNetworks[i].rssi,
                   wifiNetworks[i].open ? " aberta" : "");
  }
}
#endif

void drawSabemosList() {
  frame("SABEMOS | NOTICIAS", "setas ENTER R atualizar C Wi-Fi");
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
  frame("SABEMOS | NOTICIA", "setas rolar C Wi-Fi BACK voltar");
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (sabemosPhase == SabemosPhase::Networks) {
    drawWifiNetworks();
    return;
  }
  if (sabemosPhase == SabemosPhase::WifiReady) {
    frame("WI-FI | LIGADO", "BACKSPACE: definicoes");
    M5Cardputer.Display.setCursor(3, 30);
    M5Cardputer.Display.print("Ligado a rede Wi-Fi.");
    M5Cardputer.Display.setCursor(3, 48);
    M5Cardputer.Display.print(Ui::displayName(String(wifiSsid), 36));
    M5Cardputer.Display.setCursor(3, 66);
    M5Cardputer.Display.print(wifiLogMessage);
    return;
  }
#endif
  if (sabemosPhase == SabemosPhase::EnterSsid ||
      sabemosPhase == SabemosPhase::EnterPassword) {
    drawSabemosSetup();
  } else if (sabemosPhase == SabemosPhase::List) {
    drawSabemosList();
  } else if (sabemosPhase == SabemosPhase::Article) {
    drawSabemosArticle();
  } else if (sabemosPhase == SabemosPhase::Error) {
    frame("SABEMOS | ERRO", "R: tentar  C: Wi-Fi  Backspace: menu");
    char errorLines[2][40] = {};
    const int errorLineCount = wrapSabemosText(sabemosError, errorLines, 2);
    for (int i = 0; i < errorLineCount; ++i) {
      M5Cardputer.Display.setCursor(3, 31 + i * 9);
      M5Cardputer.Display.print(errorLines[i]);
    }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    M5Cardputer.Display.setCursor(3, 50);
    M5Cardputer.Display.print(wifiStatusMessage);
    M5Cardputer.Display.setCursor(3, 66);
    M5Cardputer.Display.print(wifiLogMessage);
#endif
  } else {
    frame("SABEMOS | A LIGAR", "BACKSPACE: voltar");
    M5Cardputer.Display.setCursor(3, 38);
    if (sabemosPhase == SabemosPhase::Connecting) {
      M5Cardputer.Display.print("A ligar a rede Wi-Fi...");
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    } else if (sabemosPhase == SabemosPhase::Scanning) {
      M5Cardputer.Display.print("A procurar redes 2.4 GHz...");
#endif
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
// Raizes de confianca do sabemos.app (Cloudflare). O Cloudflare alterna
// entre CAs (Google Trust Services, Let's Encrypt, GlobalSign); com uma so
// raiz fixa, a troca de cadeia partia o HTTPS (X509 verification failed).
// Raizes copiadas do pacote certifi (Mozilla).
const char SABEMOS_ROOT_CA[] =
  // GTS Root R4
  "-----BEGIN CERTIFICATE-----\n"
  "MIICCTCCAY6gAwIBAgINAgPlwGjvYxqccpBQUjAKBggqhkjOPQQDAzBHMQswCQYD\n"
  "VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG\n"
  "A1UEAxMLR1RTIFJvb3QgUjQwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw\n"
  "WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz\n"
  "IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjQwdjAQBgcqhkjOPQIBBgUrgQQAIgNi\n"
  "AATzdHOnaItgrkO4NcWBMHtLSZ37wWHO5t5GvWvVYRg1rkDdc/eJkTBa6zzuhXyi\n"
  "QHY7qca4R9gq55KRanPpsXI5nymfopjTX15YhmUPoYRlBtHci8nHc8iMai/lxKvR\n"
  "HYqjQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW\n"
  "BBSATNbrdP9JNqPV2Py1PsVq8JQdjDAKBggqhkjOPQQDAwNpADBmAjEA6ED/g94D\n"
  "9J+uHXqnLrmvT/aDHQ4thQEd0dlq7A/Cr8deVl5c1RxYIigL9zC2L7F8AjEA8GE8\n"
  "p/SgguMh1YQdc4acLa/KNJvxn7kjNuK8YAOdgLOaVsjh4rsUecrNIdSUtUlD\n"
  "-----END CERTIFICATE-----\n"
  // GTS Root R1
  "-----BEGIN CERTIFICATE-----\n"
  "MIIFVzCCAz+gAwIBAgINAgPlk28xsBNJiGuiFzANBgkqhkiG9w0BAQwFADBHMQsw\n"
  "CQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEU\n"
  "MBIGA1UEAxMLR1RTIFJvb3QgUjEwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAw\n"
  "MDAwWjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZp\n"
  "Y2VzIExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjEwggIiMA0GCSqGSIb3DQEBAQUA\n"
  "A4ICDwAwggIKAoICAQC2EQKLHuOhd5s73L+UPreVp0A8of2C+X0yBoJx9vaMf/vo\n"
  "27xqLpeXo4xL+Sv2sfnOhB2x+cWX3u+58qPpvBKJXqeqUqv4IyfLpLGcY9vXmX7w\n"
  "Cl7raKb0xlpHDU0QM+NOsROjyBhsS+z8CZDfnWQpJSMHobTSPS5g4M/SCYe7zUjw\n"
  "TcLCeoiKu7rPWRnWr4+wB7CeMfGCwcDfLqZtbBkOtdh+JhpFAz2weaSUKK0Pfybl\n"
  "qAj+lug8aJRT7oM6iCsVlgmy4HqMLnXWnOunVmSPlk9orj2XwoSPwLxAwAtcvfaH\n"
  "szVsrBhQf4TgTM2S0yDpM7xSma8ytSmzJSq0SPly4cpk9+aCEI3oncKKiPo4Zor8\n"
  "Y/kB+Xj9e1x3+naH+uzfsQ55lVe0vSbv1gHR6xYKu44LtcXFilWr06zqkUspzBmk\n"
  "MiVOKvFlRNACzqrOSbTqn3yDsEB750Orp2yjj32JgfpMpf/VjsPOS+C12LOORc92\n"
  "wO1AK/1TD7Cn1TsNsYqiA94xrcx36m97PtbfkSIS5r762DL8EGMUUXLeXdYWk70p\n"
  "aDPvOmbsB4om3xPXV2V4J95eSRQAogB/mqghtqmxlbCluQ0WEdrHbEg8QOB+DVrN\n"
  "VjzRlwW5y0vtOUucxD/SVRNuJLDWcfr0wbrM7Rv1/oFB2ACYPTrIrnqYNxgFlQID\n"
  "AQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4E\n"
  "FgQU5K8rJnEaK0gnhS9SZizv8IkTcT4wDQYJKoZIhvcNAQEMBQADggIBAJ+qQibb\n"
  "C5u+/x6Wki4+omVKapi6Ist9wTrYggoGxval3sBOh2Z5ofmmWJyq+bXmYOfg6LEe\n"
  "QkEzCzc9zolwFcq1JKjPa7XSQCGYzyI0zzvFIoTgxQ6KfF2I5DUkzps+GlQebtuy\n"
  "h6f88/qBVRRiClmpIgUxPoLW7ttXNLwzldMXG+gnoot7TiYaelpkttGsN/H9oPM4\n"
  "7HLwEXWdyzRSjeZ2axfG34arJ45JK3VmgRAhpuo+9K4l/3wV3s6MJT/KYnAK9y8J\n"
  "ZgfIPxz88NtFMN9iiMG1D53Dn0reWVlHxYciNuaCp+0KueIHoI17eko8cdLiA6Ef\n"
  "MgfdG+RCzgwARWGAtQsgWSl4vflVy2PFPEz0tv/bal8xa5meLMFrUKTX5hgUvYU/\n"
  "Z6tGn6D/Qqc6f1zLXbBwHSs09dR2CQzreExZBfMzQsNhFRAbd03OIozUhfJFfbdT\n"
  "6u9AWpQKXCBfTkBdYiJ23//OYb2MI3jSNwLgjt7RETeJ9r/tSQdirpLsQBqvFAnZ\n"
  "0E6yove+7u7Y/9waLd64NnHi/Hm3lCXRSHNboTXns5lndcEZOitHTtNCjv0xyBZm\n"
  "2tIMPNuzjsmhDYAPexZ3FL//2wmUspO8IFgV6dtxQ/PeEMMA3KgqlbbC1j+Qa3bb\n"
  "bP6MvPJwNQzcmRk13NfIRmPVNnGuV/u3gm3c\n"
  "-----END CERTIFICATE-----\n"
  // GlobalSign ECC Root CA - R4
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
  "-----END CERTIFICATE-----\n"
  // ISRG Root X1
  "-----BEGIN CERTIFICATE-----\n"
  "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\n"
  "-----END CERTIFICATE-----\n"
  // ISRG Root X2
  "-----BEGIN CERTIFICATE-----\n"
  "MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw\n"
  "CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg\n"
  "R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00\n"
  "MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT\n"
  "ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw\n"
  "EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW\n"
  "+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9\n"
  "ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T\n"
  "AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI\n"
  "zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW\n"
  "tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1\n"
  "/q4AaOeMSQ+2b1tbFfLn\n"
  "-----END CERTIFICATE-----\n";

// Limites do pedido RSS. O feed e lido para um buffer na heap com tamanho
// conhecido: String::getString() cresce por realocacoes sucessivas (pode
// pedir o dobro da memoria e fragmenta a heap) e nao tem limite.
constexpr size_t SABEMOS_FEED_LIMIT = 32768;
// TLS (mbedTLS) precisa de ~40 KB contiguos na heap para o handshake.
constexpr size_t SABEMOS_TLS_HEAP_NEEDED = 45000;

// Le o corpo da resposta para um buffer novo (terminado em '\0'), sem
// passar SABEMOS_FEED_LIMIT. Devolve nullptr e preenche error em caso de falha.
char* readSabemosBody(HTTPClient& http, char* error, size_t errorSize) {
  const int declared = http.getSize();
  if (declared > static_cast<int>(SABEMOS_FEED_LIMIT)) {
    std::snprintf(error, errorSize, "Feed excede o limite de 32 KB.");
    return nullptr;
  }
  const size_t capacity = declared > 0 ? static_cast<size_t>(declared) + 1
                                       : SABEMOS_FEED_LIMIT + 1;
  char* body = static_cast<char*>(malloc(capacity));
  if (!body) {
    std::snprintf(error, errorSize, "Sem memoria para o feed (%u B).",
                  static_cast<unsigned>(capacity));
    return nullptr;
  }
  WiFiClient* stream = http.getStreamPtr();
  size_t written = 0;
  uint32_t lastData = millis();
  while (written + 1 < capacity) {
    if (declared > 0 && written >= static_cast<size_t>(declared)) break;
    const size_t available = stream ? stream->available() : 0;
    if (available) {
      const size_t toRead = std::min(available, capacity - 1 - written);
      const int got = stream->readBytes(body + written, toRead);
      if (got > 0) {
        written += static_cast<size_t>(got);
        lastData = millis();
      }
    } else if (!http.connected()) {
      break;
    } else if (millis() - lastData > 8000) {
      break;
    } else {
      delay(5);
    }
  }
  body[written] = '\0';
  if (declared < 0 && written + 1 >= capacity && http.connected() &&
      stream && stream->available()) {
    free(body);
    std::snprintf(error, errorSize, "Feed excede o limite de 32 KB.");
    return nullptr;
  }
  if (!written) {
    free(body);
    std::snprintf(error, errorSize, "Resposta vazia do servidor.");
    return nullptr;
  }
  return body;
}

void sabemosFetchTask(void*) {
  // Os itens ficam na heap: 8 x ~440 B na stack, junto com o handshake TLS,
  // rebentava a stack da tarefa (Stack canary watchpoint triggered).
  SabemosItem* parsed = new (std::nothrow) SabemosItem[MAX_SABEMOS_ITEMS]();
  size_t count = 0;
  bool succeeded = false;
  char error[72] = {};
  if (!parsed) {
    std::snprintf(error, sizeof(error), "Sem memoria para os itens do feed.");
  } else if (ESP.getMaxAllocHeap() < SABEMOS_TLS_HEAP_NEEDED) {
    std::snprintf(error, sizeof(error), "Pouca memoria livre para HTTPS (%u B).",
                  static_cast<unsigned>(ESP.getMaxAllocHeap()));
  } else {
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
        if (status == 429) {
          std::snprintf(error, sizeof(error), "Site com limite de pedidos (429). Tente mais tarde.");
        } else if (status < 0) {
          std::snprintf(error, sizeof(error), "Sem ligacao HTTPS: %s",
                        HTTPClient::errorToString(status).c_str());
        } else {
          std::snprintf(error, sizeof(error), "Falha HTTP: %d", status);
        }
      } else {
        char* xml = readSabemosBody(http, error, sizeof(error));
        if (xml) {
          count = parseSabemosRss(xml, parsed, MAX_SABEMOS_ITEMS);
          free(xml);
          if (count) succeeded = true;
          else std::snprintf(error, sizeof(error), "Feed vazio ou formato invalido.");
        }
      }
      http.end();
    }
  }
  if (!succeeded) CPOS_LOGE("sabemos", "feed RSS: %s", error);
  CPOS_LOGI("sabemos", "stack livre minima da tarefa: %u B",
            static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));

  portENTER_CRITICAL(&sabemosFetchMux);
  if (succeeded) {
    std::memcpy(sabemosItems, parsed, sizeof(SabemosItem) * MAX_SABEMOS_ITEMS);
    sabemosItemCount = count;
  }
  std::snprintf(sabemosFetchError, sizeof(sabemosFetchError), "%s", error);
  sabemosFetchSucceeded = succeeded;
  sabemosFetchFinished = true;
  portEXIT_CRITICAL(&sabemosFetchMux);
  delete[] parsed;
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
  if (xTaskCreate(sabemosFetchTask, "sabemos-rss", 12288, nullptr, 1, nullptr) !=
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

#ifdef ARDUINO
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void onWifiDisconnect(arduino_event_t* event) {
  if (wifiCaptureReason.load()) {
    wifiDisconnectReason.store(event->event_info.wifi_sta_disconnected.reason);
  }
}

void recordWifiOutcome(WifiDiagnostics::Outcome outcome, int status) {
  wifiCaptureReason.store(false);
  const int reason = wifiDisconnectReason.load();
  std::snprintf(wifiStatusMessage, sizeof(wifiStatusMessage),
                "Estado %d | motivo %d", status, reason);
  const auto result = WifiDiagnostics::record(
    outcome, sabemosPhaseStarted, static_cast<uint32_t>(millis() - sabemosPhaseStarted),
    wifiBeginStatus, status, reason);
  std::snprintf(wifiLogMessage, sizeof(wifiLogMessage), "%s",
                WifiDiagnostics::message(result));
}
#endif
constexpr uint32_t WIFI_START_MIN_FREE = 56 * 1024;
constexpr uint32_t WIFI_START_MIN_BLOCK = 28 * 1024;

bool prepareSabemosWifi() {
#ifndef CARDPUTER_OS_NO_MESH
  char connectivityError[72] = {};
  if (!MeshtasticApp::prepareForWifi(connectivityError,
                                     sizeof(connectivityError))) {
    std::snprintf(sabemosError, sizeof(sabemosError), "%s",
                  connectivityError);
    return false;
  }
#endif
  // O controlador Wi-Fi precisa de ~55 KB internos para arrancar. Se falhar
  // por falta de memoria, o ESP-IDF nao devolve o que ja reservou ("Failed
  // to deinit Wi-Fi"): cada nova tentativa perdia mais memoria e o resto do
  // OS (HTTPS, Mercado) deixava de funcionar. Por isso: verificar antes e
  // nao repetir depois de uma falha.
  static bool wifiStartFailed = false;
  if (WiFi.getMode() == WIFI_OFF) {
    if (wifiStartFailed) {
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Wi-Fi falhou por falta de memoria. Reinicie o Cardputer.");
      return false;
    }
    const uint32_t freeHeap = ESP.getFreeHeap();
    const uint32_t block = ESP.getMaxAllocHeap();
    if (freeHeap < WIFI_START_MIN_FREE || block < WIFI_START_MIN_BLOCK) {
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Pouca memoria para o Wi-Fi: %u KB livres (precisa %u). Feche apps.",
                    static_cast<unsigned>(freeHeap / 1024),
                    static_cast<unsigned>(WIFI_START_MIN_FREE / 1024));
      CPOS_LOGW("wifi", "sem memoria para arrancar: %u livres, bloco %u",
                static_cast<unsigned>(freeHeap), static_cast<unsigned>(block));
      return false;
    }
  }
  WiFi.persistent(false);
  if (!WiFi.mode(WIFI_STA)) {
    wifiStartFailed = true;
    std::snprintf(sabemosError, sizeof(sabemosError), "Nao foi possivel iniciar Wi-Fi.");
    return false;
  }
  esp_err_t storageResult = esp_wifi_set_storage(WIFI_STORAGE_RAM);
  if (storageResult != ESP_OK) {
    std::snprintf(sabemosError, sizeof(sabemosError), "Falha na memoria Wi-Fi: %s",
                  esp_err_to_name(storageResult));
    CPOS_LOGE("wifi", "esp_wifi_set_storage: %s", esp_err_to_name(storageResult));
    return false;
  }
  return true;
}
#endif

#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void startWifiScan() {
  wifiLogMessage[0] = '\0';
  wifiStatusMessage[0] = '\0';
#ifdef ARDUINO
  if (wifiScanPending) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError), "Pesquisa anterior ainda a terminar.");
  } else if (!prepareSabemosWifi()) {
    sabemosPhase = SabemosPhase::Error;
  } else if (WiFi.scanNetworks(true, false) != WIFI_SCAN_RUNNING) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError), "Falha ao procurar redes.");
  } else {
    wifiScanPending = true;
    wifiNetworkCount = selectedWifiNetwork = 0;
    sabemosError[0] = '\0';
    sabemosPhase = SabemosPhase::Scanning;
  }
#else
  sabemosPhase = SabemosPhase::Error;
  std::snprintf(sabemosError, sizeof(sabemosError), "Wi-Fi so esta disponivel no Cardputer.");
#endif
  drawSabemos();
}
#endif

// Guarda a rede atual no cofre cifrado do microSD (para a proxima vez).
[[maybe_unused]] void rememberCurrentNetwork() {
  if (!wifiSsid[0]) return;
  const WifiVault::Result result = WifiVault::remember(wifiSsid, wifiPassword);
  if (result == WifiVault::Result::Ok) {
    CPOS_LOGI("wifi", "rede guardada (cifrada) em %s", WifiVault::VAULT_PATH);
  } else {
    CPOS_LOGW("wifi", "rede nao guardada: %s", WifiVault::describe(result));
  }
}

// Preenche wifiSsid/wifiPassword com a rede guardada mais recente.
bool loadLastSavedNetwork() {
  WifiVault::Network networks[WifiVault::MAX_NETWORKS];
  size_t count = 0;
  const WifiVault::Result result = WifiVault::load(networks, WifiVault::MAX_NETWORKS, count);
  bool loaded = false;
  if (result == WifiVault::Result::Ok && count) {
    std::snprintf(wifiSsid, sizeof(wifiSsid), "%s", networks[0].ssid);
    std::snprintf(wifiPassword, sizeof(wifiPassword), "%s", networks[0].password);
    loaded = true;
  } else if (result != WifiVault::Result::NoFile && result != WifiVault::Result::NoCard) {
    CPOS_LOGW("wifi", "redes guardadas ilegiveis: %s (NVS apagada por outro firmware?); guarde a rede de novo", WifiVault::describe(result));
  }
  volatile char* wipe = reinterpret_cast<volatile char*>(networks);
  for (size_t i = 0; i < sizeof(networks); ++i) wipe[i] = 0;
  return loaded;
}

void startSabemosConnection() {
#ifdef ARDUINO
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  wifiLogMessage[0] = '\0';
  wifiStatusMessage[0] = '\0';
  wifiBeginStatus = -1;
  wifiDisconnectReason.store(-1);
  wifiCaptureReason.store(false);
  sabemosPhaseStarted = millis();
#endif
  if (!prepareSabemosWifi()) {
    sabemosPhase = SabemosPhase::Error;
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    recordWifiOutcome(WifiDiagnostics::Outcome::InitFailed, WiFi.status());
#endif
    drawSabemos();
    return;
  }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (!wifiEventRegistered) {
    wifiEventRegistered = WiFi.onEvent(onWifiDisconnect, ARDUINO_EVENT_WIFI_STA_DISCONNECTED) != 0;
  }
  if (!wifiEventRegistered) {
    sabemosPhase = SabemosPhase::Error;
    std::snprintf(sabemosError, sizeof(sabemosError), "Falha no diagnostico Wi-Fi.");
    recordWifiOutcome(WifiDiagnostics::Outcome::InitFailed, WiFi.status());
    drawSabemos();
    return;
  }
  wifiCaptureReason.store(true);
  wifiBeginStatus = WiFi.begin(wifiSsid, wifiPassword);
#else
  WiFi.begin(wifiSsid, wifiPassword);
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    startWifiScan();
#else
    sabemosPhase = SabemosPhase::EnterSsid;
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    drawSabemos();
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  wifiSettingsOnly = false;
  if (sabemosPhase == SabemosPhase::WifiReady) sabemosPhase = SabemosPhase::Idle;
#endif
  if (sabemosPhase == SabemosPhase::Idle) {
    sabemosInputLength = 0;
    sabemosInput[0] = '\0';
    if (wifiSsid[0] || loadLastSavedNetwork()) retrySabemos();
    else {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      startWifiScan();
#else
      sabemosPhase = SabemosPhase::EnterSsid;
      drawSabemos();
#endif
    }
  } else {
    drawSabemos();
  }
}

#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void openWifiSettings() {
  wifiSettingsOnly = true;
  showWifiPassword = false;
  if (sabemosPhase == SabemosPhase::Fetching) {
    drawSabemos();
  } else {
    startWifiScan();
  }
}
#endif

void autoConnectSaved() {
#ifdef ARDUINO
  if (WiFi.status() == WL_CONNECTED || wifiSsid[0]) return;
  if (!loadLastSavedNetwork()) return;
  if (!prepareSabemosWifi()) {
    CPOS_LOGW("wifi", "ligacao automatica: %s", sabemosError);
    sabemosError[0] = '\0';
    return;
  }
  WiFi.begin(wifiSsid, wifiPassword);
  autoConnecting = true;
  autoConnectStarted = millis();
  CPOS_LOGI("wifi", "a ligar a rede guardada...");
#endif
}

void updateSabemos() {
#ifdef ARDUINO
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (wifiScanPending) {
    const int result = WiFi.scanComplete();
    if (result != WIFI_SCAN_RUNNING) {
      wifiScanPending = false;
      if (sabemosPhase == SabemosPhase::Scanning) {
        if (result < 0) {
          sabemosPhase = SabemosPhase::Error;
          std::snprintf(sabemosError, sizeof(sabemosError), "Falha na pesquisa de redes.");
          CPOS_LOGE("wifi", "pesquisa de redes falhou (%d)", result);
        } else {
          for (int i = 0; i < result && i < 256 && wifiNetworkCount < MAX_WIFI_NETWORKS; ++i) {
            const String ssid = WiFi.SSID(i);
            if (!ssid.length() || ssid.length() > WIFI_SSID_CAPACITY) continue;
            WifiNetwork& network = wifiNetworks[wifiNetworkCount++];
            std::snprintf(network.ssid, sizeof(network.ssid), "%s", ssid.c_str());
            network.rssi = WiFi.RSSI(i);
            network.open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
          }
          sabemosPhase = SabemosPhase::Networks;
        }
        if (currentScreen() == Screen::Sabemos) drawSabemos();
      }
      WiFi.scanDelete();
    }
  }
#endif
  if (autoConnecting) {
    if (WiFi.status() == WL_CONNECTED) {
      autoConnecting = false;
      CPOS_LOGI("wifi", "ligado automaticamente a rede guardada");
    } else if (static_cast<uint32_t>(millis() - autoConnectStarted) >= WIFI_CONNECT_TIMEOUT_MS) {
      autoConnecting = false;
      CPOS_LOGW("wifi", "rede guardada nao ligou (estado %d)", static_cast<int>(WiFi.status()));
    }
  }
  if (sabemosPhase == SabemosPhase::Connecting) {
    if (WiFi.status() == WL_CONNECTED) {
      rememberCurrentNetwork();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      recordWifiOutcome(WifiDiagnostics::Outcome::Connected, WiFi.status());
      if (wifiSettingsOnly) {
        sabemosPhase = SabemosPhase::WifiReady;
        if (currentScreen() == Screen::Sabemos) drawSabemos();
        return;
      }
#endif
      configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
      sabemosPhase = SabemosPhase::SyncingTime;
      sabemosPhaseStarted = millis();
      if (currentScreen() == Screen::Sabemos) drawSabemos();
    } else if (static_cast<uint32_t>(millis() - sabemosPhaseStarted) >=
               WIFI_CONNECT_TIMEOUT_MS) {
      sabemosPhase = SabemosPhase::Error;
      const wl_status_t status = WiFi.status();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      recordWifiOutcome(WifiDiagnostics::Outcome::Timeout, status);
#endif
      const char* message = status == WL_NO_SSID_AVAIL
        ? "Rede nao encontrada. Use 2.4 GHz."
        : status == WL_CONNECT_FAILED
          ? "Falha de autenticacao ou ligacao."
          : "Wi-Fi nao ligou. Verifique a rede.";
      std::snprintf(sabemosError, sizeof(sabemosError), "%s", message);
      CPOS_LOGE("wifi", "ligacao falhou: estado %d (%s)", static_cast<int>(status), message);
      if (currentScreen() == Screen::Sabemos) drawSabemos();
    }
  } else if (sabemosPhase == SabemosPhase::SyncingTime) {
    if (time(nullptr) >= 1700000000) {
      startSabemosFetch();
    } else if (static_cast<uint32_t>(millis() - sabemosPhaseStarted) >=
               TIME_SYNC_TIMEOUT_MS) {
      sabemosPhase = SabemosPhase::Error;
      std::snprintf(sabemosError, sizeof(sabemosError),
                    "Nao foi possivel sincronizar a hora.");
      if (currentScreen() == Screen::Sabemos) drawSabemos();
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      if (wifiSettingsOnly) {
        startWifiScan();
        return;
      }
#endif
      if (succeeded) {
        selectedSabemosItem = 0;
        sabemosPhase = SabemosPhase::List;
      } else {
        sabemosPhase = SabemosPhase::Error;
      }
      if (currentScreen() == Screen::Sabemos) drawSabemos();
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  showWifiPassword = false;
  startWifiScan();
#else
  sabemosPhase = SabemosPhase::EnterSsid;
  drawSabemos();
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    wifiSsidFromScan = false;
    showWifiPassword = true;
#endif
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
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    wifiCaptureReason.store(false);
#endif
    WiFi.disconnect();
#endif
    sabemosPhase = SabemosPhase::Idle;
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    returnFromWifi();
#else
    showMenu();
#endif
  } else if (sabemosPhase == SabemosPhase::EnterPassword) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    showWifiPassword = false;
    if (wifiSsidFromScan) {
      std::memset(sabemosInput, 0, sizeof(sabemosInput));
      sabemosInputLength = 0;
      sabemosPhase = SabemosPhase::Networks;
      drawSabemos();
      return;
    }
#endif
    sabemosPhase = SabemosPhase::EnterSsid;
    sabemosInputLength = std::strlen(wifiSsid);
    std::snprintf(sabemosInput, sizeof(sabemosInput), "%s", wifiSsid);
    drawSabemos();
  } else {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    returnFromWifi();
#else
    showMenu();
#endif
  }
}

void moveSabemosSelection(int delta) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (sabemosPhase == SabemosPhase::Networks) {
    if (delta < 0 && selectedWifiNetwork > 0) {
      --selectedWifiNetwork;
    } else if (delta > 0 && selectedWifiNetwork + 1 < wifiNetworkCount) {
      ++selectedWifiNetwork;
    }
    drawSabemos();
    return;
  }
#endif
  if (sabemosPhase == SabemosPhase::List) {
    if (delta < 0 && selectedSabemosItem > 0) {
      --selectedSabemosItem;
      drawSabemos();
    } else if (delta > 0 && selectedSabemosItem + 1 < sabemosItemCount) {
      ++selectedSabemosItem;
      drawSabemos();
    }
  } else if (sabemosPhase == SabemosPhase::Article) {
    if (delta < 0 && articleScrollLine > 0) {
      --articleScrollLine;
      drawSabemos();
    } else if (delta > 0) {
      ++articleScrollLine;
      drawSabemos();
    }
  }
}

void handleDirection(Direction direction) {
  if (direction != Direction::Up && direction != Direction::Down) return;
  if (sabemosPhase != SabemosPhase::List && sabemosPhase != SabemosPhase::Article
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      && sabemosPhase != SabemosPhase::Networks
#endif
     ) return;
  moveSabemosSelection(direction == Direction::Up ? -1 : 1);
}

void processSabemosKeys(const Keyboard_Class::KeysState& keys) {
  if (keys.fn && keys.del) {
    if (sabemosPhase == SabemosPhase::Connecting ||
        sabemosPhase == SabemosPhase::SyncingTime) {
#ifdef ARDUINO
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
      wifiCaptureReason.store(false);
#endif
      WiFi.disconnect();
#endif
      sabemosPhase = SabemosPhase::Idle;
    }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    std::memset(sabemosInput, 0, sizeof(sabemosInput));
    sabemosInputLength = 0;
    returnFromWifi();
#else
    showMenu();
#endif
    return;
  }
  if (sabemosPhase == SabemosPhase::EnterSsid ||
      sabemosPhase == SabemosPhase::EnterPassword) {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
    if (sabemosPhase == SabemosPhase::EnterPassword && keys.tab) {
      showWifiPassword = !showWifiPassword;
      drawSabemos();
      return;
    }
#endif
    for (char character : keys.word) appendSabemosInput(character);
    if (keys.del) eraseSabemosInput();
    if (keys.enter) confirmSabemosInput();
    return;
  }
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
  if (sabemosPhase == SabemosPhase::Networks) {
    if (keys.del) {
      handleSabemosBack();
      return;
    }
    if (keys.enter && selectedWifiNetwork < wifiNetworkCount) {
      std::snprintf(wifiSsid, sizeof(wifiSsid), "%s",
                    wifiNetworks[selectedWifiNetwork].ssid);
      std::memset(wifiPassword, 0, sizeof(wifiPassword));
      // Rede ja guardada (cifrada no microSD): liga sem pedir a palavra-passe.
      WifiVault::Network saved;
      if (WifiVault::find(wifiSsid, saved)) {
        std::snprintf(wifiPassword, sizeof(wifiPassword), "%s", saved.password);
        std::memset(saved.password, 0, sizeof(saved.password));
        CPOS_LOGI("wifi", "a usar a palavra-passe guardada");
        startSabemosConnection();
        return;
      }
      std::memset(sabemosInput, 0, sizeof(sabemosInput));
      sabemosInputLength = 0;
      wifiSsidFromScan = true;
      showWifiPassword = true;
      sabemosPhase = SabemosPhase::EnterPassword;
      drawSabemos();
      return;
    }
    for (char character : keys.word) {
      if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
      if (character == 'm') {
        sabemosInputLength = 0;
        sabemosInput[0] = '\0';
        wifiSsidFromScan = false;
        sabemosPhase = SabemosPhase::EnterSsid;
      } else if (character == 'r') {
        startWifiScan();
        return;
      }
    }
    drawSabemos();
    return;
  }
#endif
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
      if (character == 'r') {
        retrySabemos();
      }
    } else if (sabemosPhase == SabemosPhase::Error) {
      if (character == 'r') {
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
        if (wifiSettingsOnly) startWifiScan();
        else retrySabemos();
#else
        retrySabemos();
#endif
      }
    }
  }
}
}
}
