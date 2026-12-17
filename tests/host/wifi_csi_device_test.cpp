#include <cassert>
#include <cstring>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/CsiSignal.cpp"
#include "../../CardputerOS/CsiPlaces.cpp"
#include "../../CardputerOS/WifiCsi.cpp"

// Sem Wi-Fi, a app pede a ligacao a rede guardada (Sabemos).
namespace CardputerOS {
namespace Sabemos {
int autoConnectCalls = 0;
void autoConnectSaved() { ++autoConnectCalls; }
}  // namespace Sabemos
}  // namespace CardputerOS

int main() {
  using namespace CardputerOS::WifiCsi;
  wifiStatus = 0;
  open();
  assert(!running);
  assert(CardputerOS::Sabemos::autoConnectCalls == 1);
  assert(M5Cardputer.Display.lines[21].find("desligado") != std::string::npos);
  assert(M5Cardputer.Display.lines[49].find("A ligar a rede guardada") != std::string::npos);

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
  assert(counters.copied == 10);
  assert(counters.rawChanges == 0);
  testMillis = 11000;
  update();
  assert(!detector.calibrated());
  assert(M5Cardputer.Display.lines[45].find("Sem amostras CSI") != std::string::npos);
  assert(M5Cardputer.Display.lines[56].find("Gere trafego") != std::string::npos);
  fakeCallback(nullptr, &info);
  update();
  assert(detector.calibrated());
  testMillis += 500;
  update();
  assert(M5Cardputer.Display.lines[45].find("Sem movimento") != std::string::npos);
  assert(M5Cardputer.Display.lines[32].find("/s") != std::string::npos);

  // Uma pessoa a passar: duas amostras seguidas acima do limite = movimento.
  for (int i = 2; i < 64; ++i) data[i * 2] = i < 15 ? 80 : 5;
  // O corpo tapa o caminho direto: o RSSI desce ~6 dB.
  info.rx_ctrl.rssi = -56;
  testMillis += 100;
  fakeCallback(nullptr, &info);
  update();
  assert(!detector.motion());
  assert(counters.rawChanges == 1);
  testMillis += 500;
  fakeCallback(nullptr, &info);
  update();
  assert(detector.motion());
  assert(M5Cardputer.Display.lines[45].find("MOVIMENTO POSSIVEL") != std::string::npos);
  assert(M5Cardputer.Display.lines[67].find("Alvo: L ensina") != std::string::npos);
  assert(M5Cardputer.Display.lines[80].find("Zona (estimativa)") != std::string::npos);
  assert(M5Cardputer.Display.lines[90].find("entre aparelho e router") != std::string::npos);
  assert(M5Cardputer.Display.lines[100].find("RSSI -") != std::string::npos);
  info.rx_ctrl.rssi = -50;
  // A pessoa continua a mexer-se mas sai da linha (o RSSI recupera): a
  // zona tem de acompanhar, em vez de ficar presa a "entre".
  for (int i = 0; i < 45; ++i) {
    testMillis += 50;
    fakeCallback(nullptr, &info);
    update();
  }
  assert(detector.motion());
  testMillis += 500;
  update();
  assert(M5Cardputer.Display.lines[90].find("entre aparelho") == std::string::npos);
  assert(M5Cardputer.Display.lines[90].find("perto do Cardputer") != std::string::npos);
  // V: cascata 3D (perfis de amplitude) e depois o grafico.
  handleKey('v');
  assert(M5Cardputer.Display.lines[105].find("3D: subportadoras") != std::string::npos);
  assert(M5Cardputer.Display.lines[45].find("MOVIMENTO POSSIVEL") != std::string::npos);
  assert(detector.profileCount() > 0);
  handleKey('v');
  assert(M5Cardputer.Display.lines[56].find("Ev 1") != std::string::npos);
  handleKey('v'); // vista Lugares
  assert(M5Cardputer.Display.lines[45].find("Nenhum lugar aprendido") != std::string::npos);
  handleKey('v'); // volta ao radar
  // A pessoa para: o movimento desliga, mas a presenca fica provavel 30 s.
  for (int i = 2; i < 64; ++i) data[i * 2] = 20;
  for (int i = 0; i < 20; ++i) {
    testMillis += 100;
    fakeCallback(nullptr, &info);
    update();
  }
  assert(!detector.motion());
  testMillis += 500;
  fakeCallback(nullptr, &info);
  update();
  assert(M5Cardputer.Display.lines[45].find("Mov. ha") != std::string::npos);
  testMillis += 31000;
  fakeCallback(nullptr, &info);
  update();
  assert(M5Cardputer.Display.lines[45].find("Sem movimento") != std::string::npos);

  // Aprender um lugar: L, nome, Enter, 3 s para ir, 10 s a gravar.
  SD.present = true;
  handleKey('l');
  assert(capturesKeys() && wantsTextInput());
  Keyboard_Class::KeysState keys;
  keys.word = {'s', 'o', 'f', 'a', ';'};
  processKeys(keys);
  assert(M5Cardputer.Display.lines[58].find("sofa_") != std::string::npos);
  keys = Keyboard_Class::KeysState{};
  keys.enter = true;
  processKeys(keys);
  assert(!wantsTextInput() && capturesKeys());
  assert(M5Cardputer.Display.lines[45].find("Va para: sofa") != std::string::npos);
  // A pessoa parada no sofa deforma um grupo de subportadoras.
  for (int i = 2; i < 64; ++i) data[i * 2] = (i >= 5 && i < 13) ? 30 : 20;
  for (int i = 0; i < 200; ++i) {
    testMillis += 50;
    fakeCallback(nullptr, &info);
    update();
    if (i == 100) {
      assert(M5Cardputer.Display.lines[45].find("A APRENDER: sofa") != std::string::npos);
    }
  }
  for (int i = 0; i < 70; ++i) {
    testMillis += 50;
    fakeCallback(nullptr, &info);
    update();
  }
  assert(!capturesKeys());
  assert(CardputerOS::CsiPlaces::count() == 1);
  assert(SD.exists(CardputerOS::CsiPlaces::PLACES_PATH));
  testMillis += 500;
  fakeCallback(nullptr, &info);
  update();
  assert(M5Cardputer.Display.lines[45].find("Lugar: sofa") != std::string::npos);
  assert(M5Cardputer.Display.lines[58].find("sofa") != std::string::npos);
  handleKey('v');
  assert(M5Cardputer.Display.lines[67].find("Alvo: sofa?") != std::string::npos);
  handleKey('v');
  handleKey('v');
  handleKey('v');
  // A pessoa sai: o perfil volta ao da calibracao.
  for (int i = 2; i < 64; ++i) data[i * 2] = 20;
  for (int i = 0; i < 80; ++i) {
    testMillis += 50;
    fakeCallback(nullptr, &info);
    update();
  }
  assert(M5Cardputer.Display.lines[45].find("como na calibracao") != std::string::npos);
  handleKey('v');
  assert(M5Cardputer.Display.lines[67].find("Alvo: nao reconhecido") != std::string::npos);
  handleKey('v');
  handleKey('v');
  handleKey('v');
  // X duas vezes apaga.
  handleKey('x');
  assert(M5Cardputer.Display.lines[100].find("X de novo") != std::string::npos);
  handleKey('x');
  assert(CardputerOS::CsiPlaces::count() == 0);
  assert(!SD.exists(CardputerOS::CsiPlaces::PLACES_PATH));
  handleKey('v'); // volta ao radar

  fakeCallback(nullptr, &info);
  fakeAp.bssid[0] = 2;
  fakeAp.rssi = -70;
  fakeAp.primary = 11;
  testMillis += 500;
  update();
  assert(!detector.calibrated() && detector.samples() == 0);
  assert(!placeProfileReady && placeMatch.index == -1);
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
  assert(M5Cardputer.Display.lines[45].find("Aguardar rede") != std::string::npos);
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
