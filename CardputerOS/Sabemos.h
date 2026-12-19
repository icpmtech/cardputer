#pragma once

#include <M5Cardputer.h>
#include "FeedList.h"
#include "Navigation.h"
#include "SabemosFeed.h"

namespace CardputerOS {
namespace Sabemos {
struct NearbyWifi {
  char ssid[33];
  int rssi;
  int channel;
  bool open;
};
enum class NearbyScan : uint8_t { Idle, Scanning, Ready, Error };
bool startNearbyScan(char* error, size_t capacity);
NearbyScan nearbyScanState();
bool getNearbyWifi(size_t index, NearbyWifi& network);
const char* nearbyScanError();
void openSabemos();
// Liberta imagens e estado guardados (usado pela app Processos).
void releaseMemory();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void openWifiSettings();
void openWifiSettingsFromSearch();
void openWifiSettingsFromMarket();
// Janela de Wi-Fi pedida pela app Voz (chamada sem rede): ao terminar, volta a Voz.
void openWifiSettingsFromVoice();
// Liga ao Wi-Fi com a rede e palavra-passe dadas (janela de Wi-Fi do Mercado).
void connectWifiFor(const char* ssid, const char* password);
#ifdef CARDPUTER_WIFI_CSI_EXPERIMENTAL
void openWifiSettingsFromCsi();
#endif
#endif
// Liga, em segundo plano, a ultima rede guardada (cifrada) no microSD.
void autoConnectSaved();
void updateAutoConnect();
// Uma app desligou o Wi-Fi durante uma ligacao automatica.
void cancelAutoConnect();
// true enquanto a ligacao automatica a rede guardada ainda esta a decorrer.
bool autoConnectBusy();
// Pesquisa (Pesquisa.cpp): raiz TLS que valida um feed e carga da lista de
// fontes do microSD.
const char* tlsRootPem(FeedList::TlsRoot root);
void ensureFeedsLoaded();
void updateSabemos();
// Liga ao Wi-Fi ou transfere o feed agora (nao desligar o Wi-Fi).
bool busy();
void handleSabemosBack();
void processSabemosKeys(const Keyboard_Class::KeysState& keys);
void handleDirection(Direction direction);
}
}
