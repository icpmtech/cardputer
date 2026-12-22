#include <cassert>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Gps.cpp"

// A leitura da UART corre na tarefa propria do GPS (thread no host): depois de
// alterar a entrada e avancar o relogio, espera-se um pouco de tempo real.
static void settle(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

static bool screenHas(const std::string& text) {
  for (const auto& line : M5Cardputer.Display.lines) {
    if (line.second.find(text) != std::string::npos) return true;
  }
  return false;
}

// O SdBus liga a reserva de memoria do Wi-Fi; no teste do GPS nao ha Wi-Fi.
namespace CardputerOS {
namespace MemoryManager {
void reserveForWifi() {}
uint32_t releaseReserveForWifi() { return 0; }
}  // namespace MemoryManager
}  // namespace CardputerOS

int main() {
  using namespace CardputerOS::Gps;
  testMillis = 100;
  open();
  assert(Serial1.active && Serial1.baud == 115200 && Serial1.rx == 15 && Serial1.tx == -1);
  settle(50);
  testMillis = 5200;
  update();
  assert(M5Cardputer.Display.lines[25].find("Sem dados GPS") != std::string::npos);
  // Frase sem fix: chega dados, mas ainda sem posicao.
  Serial1.input = "$GPRMC,123519,V,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*00\r\n";
  settle(100);
  testMillis += 1000;
  update();
  assert(M5Cardputer.Display.lines[25].find("aguardar posicao") != std::string::npos);
  // Frase com fix valido: a tarefa le, a UI mostra a posicao.
  Serial1.offset = 0;
  Serial1.input = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A\r\n";
  settle(100);
  testMillis += 1000;
  update();
  assert(M5Cardputer.Display.lines[25].find("Posicao GPS atual") != std::string::npos);
  assert(screenHas("Lat: 48.117300"));
  assert(screenHas("Lon: 11.516667"));
  // Sem frases novas durante mais de 5 s: a posicao deixa de ser fresca.
  testMillis += 5001;
  settle(100);
  update();
  assert(M5Cardputer.Display.lines[25].find("aguardar posicao") != std::string::npos);
  close();
  assert(!Serial1.active);
  return 0;
}
