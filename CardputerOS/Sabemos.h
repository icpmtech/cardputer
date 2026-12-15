#pragma once

#include <M5Cardputer.h>
#include "FeedList.h"
#include "Navigation.h"
#include "SabemosFeed.h"

namespace CardputerOS {
namespace Sabemos {
void openSabemos();
#ifdef CARDPUTER_WIFI_SETUP_EXPERIMENTAL
void openWifiSettings();
void openWifiSettingsFromSearch();
#endif
// Liga, em segundo plano, a ultima rede guardada (cifrada) no microSD.
void autoConnectSaved();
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
