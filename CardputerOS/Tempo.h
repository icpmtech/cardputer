#pragma once
#include "Navigation.h"

// App Tempo: previsao de 5 dias e avisos do IPMA (api.ipma.pt, dados
// abertos, sem chave) para uma das capitais de distrito e ilhas. O local
// escolhido fica guardado na NVS. A leitura do JSON esta em TempoIpma.
namespace CardputerOS {
namespace Tempo {
void open();
void close();
void update();
void handleKey(char key);
void handleEnter();
void handleDirection(Direction direction);
// true se tratou o BACKSPACE (por exemplo, sair da lista de locais).
bool handleBack();
}  // namespace Tempo
}  // namespace CardputerOS
