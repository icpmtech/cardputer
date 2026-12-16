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
// Transferencia em curso (catalogo ou descarga): nao desligar o Wi-Fi.
bool busy();

// Firmware com Meshtastic: o catalogo e as descargas (Wi-Fi + HTTPS) nao
// cabem na memoria com a malha a correr. "Modo instalador" e um arranque
// sem Meshtastic, pedido daqui; o arranque seguinte volta a preferencia.
bool takeInstallerBoot();  // chamar uma vez no arranque
bool installerMode();
bool meshEnabled();
bool meshPreferenceAvailable();
bool setMeshEnabledAndRestart(bool enabled);
// App a abrir no arranque em modo instalador (Apps ou Tempo).
Screen bootTarget();
// Reinicia sem Meshtastic e abre "target" (tambem usado pela app Tempo).
void restartWithoutMesh(Screen target);
// Sai do modo instalador temporario: reinicia com a preferencia guardada.
void leaveInstallerMode();
}
}
