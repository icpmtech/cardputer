#pragma once
#include "Navigation.h"
#include <cstddef>

// App "Apps": catalogo online de firmwares para o Cardputer (API publica do
// M5Burner), descarga para /apps no microSD, instalacao de .bin do microSD
// e arranque da app externa instalada (particao ota_1). Ver
// FirmwareInstall.cpp para a gravacao e o regresso ao CardputerOS.
namespace CardputerOS {
namespace AppStore {
void open();
void returnHere();   // volta do instalador
void handleKey(char key);
void handleEnter();
bool handleBack();   // false: voltar ao menu
void handleDirection(Direction direction);
void update();

// Firmware com Meshtastic: o catalogo e as descargas (Wi-Fi + HTTPS) nao
// cabem na memoria com a malha a correr. "Modo instalador" e um arranque
// sem Meshtastic, pedido daqui; o arranque seguinte volta ao normal.
bool takeInstallerBoot();  // chamar uma vez no arranque
bool installerMode();
}
}
