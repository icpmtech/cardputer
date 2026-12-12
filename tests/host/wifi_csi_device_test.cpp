#include <cassert>
#include <cstring>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/CsiSignal.cpp"
#include "../../CardputerOS/WifiCsi.cpp"

int main() {
  using namespace CardputerOS::WifiCsi;
  wifiStatus = 0;
  open();
  assert(!running);
  assert(M5Cardputer.Display.lines[21].find("desligado") != std::string::npos);

  wifiStatus = WL_CONNECTED;
  std::memcpy(fakeAp.ssid, "RedeTeste", 10);
  fakeAp.bssid[0] = 1;
  fakeAp.rssi = -57;
  fakeAp.primary = 6;
  handleKey('r');
  assert(running && fakeCallback && fakeCsiEnabled);
  assert(fakePowerSave == WIFI_PS_NONE);
  assert(M5Cardputer.Display.lines[21].find("RedeTeste") != std::string::npos);
  assert(M5Cardputer.Display.lines[32].find("-57 dBm | Canal: 6") != std::string::npos);

  int8_t data[128] = {};
  for (int i = 2; i < 64; ++i) data[i * 2] = 20;
  wifi_csi_info_t info;
  info.buf = data;
  info.len = sizeof(data);
  info.mac[0] = 2;
  fakeCallback(nullptr, &info);
  update();
  assert(detector.samples() == 0);
  info.mac[0] = 1;
  for (int i = 0; i < 10; ++i) {
    testMillis += 100;
    fakeCallback(nullptr, &info);
    update();
  }
  assert(detector.samples() == 10);
  testMillis = 11000;
  update();
  assert(!detector.calibrated());
  assert(M5Cardputer.Display.lines[71].find("Sem amostras CSI") != std::string::npos);
  fakeCallback(nullptr, &info);
  update();
  assert(detector.calibrated());

  for (int i = 2; i < 64; ++i) data[i * 2] = i < 15 ? 80 : 5;
  testMillis += 500;
  fakeCallback(nullptr, &info);
  update();
  assert(M5Cardputer.Display.lines[47].find("Sinal alterado") != std::string::npos);
  fakeCallback(nullptr, &info);
  fakeAp.bssid[0] = 2;
  fakeAp.rssi = -70;
  fakeAp.primary = 11;
  testMillis += 500;
  update();
  assert(!detector.calibrated() && detector.samples() == 0);
  assert(M5Cardputer.Display.lines[32].find("-70 dBm | Canal: 11") != std::string::npos);
  info.mac[0] = 2;
  fakeCallback(nullptr, &info);
  update();
  assert(detector.samples() == 1);
  fakeAp.primary = 1;
  testMillis += 500;
  update();
  assert(detector.samples() == 0);

  fakeApResult = ESP_FAIL;
  fakeCallback(nullptr, &info);
  testMillis += 500;
  update();
  assert(M5Cardputer.Display.lines[21].find("dados indisponiveis") != std::string::npos);
  assert(M5Cardputer.Display.lines[32].find("indisponivel") != std::string::npos);
  assert(M5Cardputer.Display.lines[47].find("Aguardar rede") != std::string::npos);
  assert(detector.samples() == 0);
  fakeApResult = ESP_OK;
  wifiStatus = 0;
  update();
  assert(!running && !fakeCallback && !fakeCsiEnabled);
  assert(fakePowerSave == WIFI_PS_MIN_MODEM);
  wifiStatus = WL_CONNECTED;
  handleKey('r');
  assert(running && fakeCallback && fakeCsiEnabled);
  fakeDisableResult = ESP_FAIL;
  close();
  assert(csiEnabled && !running);
  handleKey('r');
  assert(!running && csiEnabled);
  assert(M5Cardputer.Display.lines[21].find("dados indisponiveis") != std::string::npos);
  fakeDisableResult = ESP_OK;
  handleKey('r');
  assert(running && fakeCsiEnabled);
  close();

  fakeConfigResult = ESP_FAIL;
  open();
  assert(!running && !fakeCallback && !fakeCsiEnabled);
  assert(fakePowerSave == WIFI_PS_MIN_MODEM);
  assert(std::strstr(errorText, "Iniciar CSI"));
}
