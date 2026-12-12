#include <cassert>
#include <cmath>
#include <string>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Gps.cpp"

int main() {
  using namespace CardputerOS::Gps;
  testMillis = 100;
  open();
  assert(Serial1.active && Serial1.baud == 115200 && Serial1.rx == 15 && Serial1.tx == -1);
  testMillis = 5200;
  update();
  assert(M5Cardputer.Display.lines[25].find("Sem dados GPS") != std::string::npos);
  Serial1.input = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*00\r\n";
  update();
  testMillis += 1000;
  update();
  assert(M5Cardputer.Display.lines[25].find("aguardar posicao") != std::string::npos);
  Serial1.offset = 0;
  Serial1.input = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A\r\n";
  update();
  testMillis += 1000;
  update();
  assert(M5Cardputer.Display.lines[25].find("Posicao GPS atual") != std::string::npos);
  assert(std::fabs(gps.location.lat() - 48.1173) < 0.00001);
  assert(std::fabs(gps.location.lng() - 11.5166667) < 0.00001);
  testMillis += 5001;
  update();
  assert(M5Cardputer.Display.lines[25].find("aguardar posicao") != std::string::npos);
  close();
  assert(!Serial1.active);
}
