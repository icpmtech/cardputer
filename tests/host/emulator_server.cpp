// Motor interativo do emulador: pilota o firmware real (CardputerOS.cpp e
// todos os modulos, compilados exatamente como no dispositivo, so com
// hardware simulado) a partir de comandos lidos linha a linha do stdin, e
// escreve o estado do ecra atual em JSON no stdout apos cada comando. E a
// mesma tecnica de tests/host/linkage_test.cpp e tests/host/ui_snapshot_tool.cpp,
// mas mantem o processo vivo para um backend (tools/emulador/server.js)
// poder pilotar a app a partir de um browser.
//
// Protocolo (uma linha de comando -> uma linha de JSON de resposta):
//   KEY <char>     prime e solta uma tecla de caracter (ex: KEY m)
//   SPECIAL <nome> ENTER | DEL | TAB | FN_DEL | UP | DOWN | LEFT | RIGHT
//   MOD <nome> <on|off>  liga/desliga um modificador (ctrl, alt, opt,
//                        shift, fn, tab) ate ao proximo MOD do mesmo nome;
//                        aplica-se a todos os KEY/SPECIAL seguintes, tal
//                        como premir e manter uma tecla no aparelho real
//   TICK <ms>      avanca o relogio simulado e atualiza o ecra atual
//   CSI <modo>     pacotes CSI simulados para a app Wi-Fi CSI: still
//                  (sala vazia), move (pessoa a mexer-se perto) ou line
//                  (pessoa entre o aparelho e o router: o RSSI desce),
//                  spotA ou spotB (pessoa parada em dois sitios diferentes,
//                  para a vista Lugares)
//   MESH <cenario> so na variante Mesh Kit (EMULATOR_MESH): muda o estado do
//                  Meshtastic simulado (noregion, ready, nocap, txoff, down,
//                  wifi, msg, node; ver emulator_fakes/MeshtasticSim.h)
//   CC1101 <estado> nas duas variantes: present (omissao) ou missing, o
//                  Cap CC1101 simulado da app Sub-GHz (ver CardputerOS/Cc1101.cpp)
//   STATE          so devolve o estado atual, sem alterar nada
//   QUIT           termina o processo
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

#include "../../CardputerOS/Navigation.h"
#include "../../CardputerOS/Sabemos.h"
#include "../../CardputerOS/Sensors.h"
#include "../../CardputerOS/SensorApps.h"
#include "../../CardputerOS/Cc1101.h"
#include "../../CardputerOS/SubGhz.h"
#include "../../CardputerOS/AppStore.h"
#include "../../CardputerOS/FirmwareInstall.h"
#include "../../CardputerOS/Tempo.h"
#ifdef EMULATOR_MESH
#include "../../CardputerOS/MeshUi.h"
#include "../../CardputerOS/Market.h"
#include "../../CardputerOS/WifiCsi.h"
#include "../../CardputerOS/Gps.h"
#include "MeshtasticSim.h"
#else
#include "../../CardputerOS/Market.h"
#include "../../CardputerOS/WifiCsi.h"
#include "../../CardputerOS/Gps.h"
#include <esp_wifi.h>
#endif
#include <M5Cardputer.h>
#include <SD.h>
#include <WiFi.h>

#ifdef EMULATOR_MESH
constexpr const char* VARIANT = "mesh";
#else
constexpr const char* VARIANT = "lite";
#endif

void setup();
namespace CardputerOS {
void processKeys(const Keyboard_Class::KeysState& keys, bool pressed);
}

namespace {

std::string jsonEscape(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (char c : text) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) continue;
        out += c;
    }
  }
  return out;
}

const char* opKindName(TestDisplay::DrawOp::Kind kind) {
  using Kind = TestDisplay::DrawOp::Kind;
  switch (kind) {
    case Kind::FillScreen: return "fillScreen";
    case Kind::Rect: return "rect";
    case Kind::RoundRect: return "roundRect";
    case Kind::Circle: return "circle";
    case Kind::Line: return "line";
    case Kind::Text: return "text";
    case Kind::Outline: return "outline";
  }
  return "unknown";
}

const char* screenName(CardputerOS::Screen screen) {
  using Screen = CardputerOS::Screen;
  switch (screen) {
    case Screen::Menu: return "Menu";
    case Screen::Library: return "Library";
    case Screen::Reader: return "Reader";
    case Screen::Sensors: return "Sensors";
    case Screen::About: return "About";
    case Screen::KeyboardTest: return "KeyboardTest";
    case Screen::Sabemos: return "Sabemos";
    case Screen::Search: return "Pesquisa";
    case Screen::Meshtastic: return "Meshtastic";
    case Screen::Explorer: return "Explorer";
    case Screen::Settings: return "Settings";
    case Screen::FirmwareInstall: return "FirmwareInstall";
    case Screen::WifiCsi: return "WifiCsi";
    case Screen::Gps: return "Gps";
    case Screen::Market: return "Market";
    case Screen::SubGhz: return "SubGhz";
    case Screen::Rf: return "Rf";
    case Screen::Apps: return "Apps";
    case Screen::Tempo: return "Tempo";
    case Screen::BleScanner: return "BleScanner";
    case Screen::Level: return "Level";
    case Screen::SoundMeter: return "SoundMeter";
    case Screen::Battery: return "Battery";
    case Screen::Ultrasonic: return "Ultrasonic";
    case Screen::Processes: return "Processes";
    case Screen::Voice: return "Voice";
    case Screen::HamLocator: return "HamLocator";
    case Screen::HamCalc: return "HamCalc";
  }
  return "Unknown";
}

// Modificadores "mantidos premidos" ate ao proximo MOD do mesmo nome (ver
// comando MOD no protocolo acima). Aplicam-se a todos os KEY/SPECIAL
// seguintes, tal como premir e manter uma tecla no teclado real.
bool modCtrl = false;
bool modAlt = false;
bool modOpt = false;
bool modShift = false;
bool modFn = false;
bool modTab = false;

Keyboard_Class::KeysState baseKeys() {
  Keyboard_Class::KeysState keys;
  keys.ctrl = modCtrl;
  keys.alt = modAlt;
  keys.opt = modOpt;
  keys.shift = modShift;
  keys.fn = modFn;
  keys.tab = modTab;
  return keys;
}

// Escreve uma linha de JSON com o nome do ecra atual e todas as operacoes
// de desenho registadas desde o ultimo fillScreen (ver TestDisplay::DrawOp
// em tests/host/fakes/M5Cardputer.h).
bool cc1101Present = true;  // Cap CC1101 simulado (comando CC1101)

void printState() {
  auto& display = M5Cardputer.Display;
  std::ostringstream out;
  out << "{\"screen\": \"" << jsonEscape(screenName(CardputerOS::currentScreen()))
      << "\", \"variant\": \"" << VARIANT
#ifdef EMULATOR_MESH
      << "\", \"meshQueued\": " << MeshtasticSim::queuedCount()
      << ", \"meshLast\": \"" << jsonEscape(MeshtasticSim::lastQueued())
      << "\", \"meshTo\": " << MeshtasticSim::lastQueuedTo()
      << ", \"meshChannel\": " << MeshtasticSim::lastQueuedChannel()
      << ", \"meshRegion\": " << MeshtasticSim::region() << ", \"meshPad\": \"x"
#endif
      << "\", \"cc1101\": " << (cc1101Present ? "true" : "false")
      << ", \"subghzAntenna\": " << CardputerOS::SubGhz::currentAntenna()
      << ", \"pad\": \"x"
      << "\", \"width\": " << display.width() << ", \"height\": " << display.height()
      << ", \"wifi\": " << (wifiStatus == WL_CONNECTED ? "true" : "false")
      << ", \"mods\": {\"ctrl\": " << (modCtrl ? "true" : "false")
      << ", \"alt\": " << (modAlt ? "true" : "false")
      << ", \"opt\": " << (modOpt ? "true" : "false")
      << ", \"shift\": " << (modShift ? "true" : "false")
      << ", \"fn\": " << (modFn ? "true" : "false") << "}, \"ops\": [";
  for (size_t i = 0; i < display.ops.size(); ++i) {
    const auto& op = display.ops[i];
    out << "{\"kind\": \"" << opKindName(op.kind) << "\""
        << ", \"x\": " << op.x << ", \"y\": " << op.y
        << ", \"w\": " << op.width << ", \"h\": " << op.height
        << ", \"radius\": " << op.radius
        << ", \"x2\": " << op.x2 << ", \"y2\": " << op.y2
        << ", \"color\": " << op.color << ", \"bg\": " << op.bg
        << ", \"font\": " << op.font << ", \"size\": " << op.size
        << ", \"text\": \"" << jsonEscape(op.text) << "\"}";
    if (i + 1 < display.ops.size()) out << ",";
  }
  out << "]}";
  std::cout << out.str() << std::endl;  // newline + flush: uma resposta por comando
}

#ifndef EMULATOR_MESH
// CSI simulado: amplitudes estaveis com ruido pequeno; com uma pessoa, um
// grupo de subportadoras ondula. No modo "line" o RSSI desce 6 dB.
enum class CsiMode { Still, Move, Line, SpotA, SpotB };
CsiMode csiMode = CsiMode::Still;
uint32_t csiNoise = 12345;

void feedCsi() {
  if (!fakeCallback || WiFi.status() != WL_CONNECTED) return;
  int8_t data[128] = {};
  const float t = static_cast<float>(testMillis) / 1000.0f;
  for (int bin = 2; bin < 64; ++bin) {
    csiNoise = csiNoise * 1103515245u + 12345u;
    float amplitude = 20.0f + 4.0f * std::sin(static_cast<float>(bin) * 0.21f) +
                      static_cast<float>((csiNoise >> 16) % 3) * 0.3f;
    if (csiMode == CsiMode::Move || csiMode == CsiMode::Line) {
      const float strength = csiMode == CsiMode::Move ? 14.0f : 8.0f;
      amplitude += strength * std::sin(t * 5.0f + static_cast<float>(bin) * 0.45f);
    }
    // Pessoa parada: deforma sempre o mesmo grupo de subportadoras.
    if (csiMode == CsiMode::SpotA && bin >= 8 && bin < 16) amplitude += 7.0f;
    if (csiMode == CsiMode::SpotB && bin >= 42 && bin < 50) amplitude += 7.0f;
    if (amplitude < 1) amplitude = 1;
    data[bin * 2] = static_cast<int8_t>(amplitude);
  }
  wifi_csi_info_t info;
  info.buf = data;
  info.len = sizeof(data);
  info.rx_ctrl.rssi = csiMode == CsiMode::Line ? -61 : -55;
  std::memcpy(info.mac, fakeAp.bssid, sizeof(info.mac));
  fakeCallback(nullptr, &info);
}
#endif

// Chama o mesmo conjunto de atualizacoes periodicas que o loop() real faz
// (ver CardputerOS::loop), restrito ao que o ecra atual precisa.
void tick(uint32_t ms) {
#ifdef EMULATOR_MESH
  testMillis += ms;
  CardputerOS::Sensors::updateSensors();
  CardputerOS::SensorApps::background();
  CardputerOS::SensorApps::update();
  CardputerOS::Sabemos::updateSabemos();
  CardputerOS::MeshUi::update();
  const CardputerOS::Screen screen = CardputerOS::currentScreen();
  if (screen == CardputerOS::Screen::SubGhz || screen == CardputerOS::Screen::Rf)
    CardputerOS::SubGhz::update();
  if (screen == CardputerOS::Screen::Market) CardputerOS::Market::update();
  if (screen == CardputerOS::Screen::WifiCsi) CardputerOS::WifiCsi::update();
  if (screen == CardputerOS::Screen::Gps) CardputerOS::Gps::update();
  if (screen == CardputerOS::Screen::Tempo) CardputerOS::Tempo::update();
  CardputerOS::FirmwareInstall::update();
  CardputerOS::AppStore::update();
#else
  if (CardputerOS::currentScreen() == CardputerOS::Screen::WifiCsi) {
    // Uma amostra CSI a cada 50 ms (20/s, como os pings no aparelho).
    for (uint32_t step = 0; step < ms; step += 50) {
      testMillis += 50;
      feedCsi();
      CardputerOS::WifiCsi::update();
    }
    return;
  }
  testMillis += ms;
  CardputerOS::Sensors::updateSensors();
  CardputerOS::SensorApps::background();
  CardputerOS::SensorApps::update();
  CardputerOS::Sabemos::updateSabemos();
  if (CardputerOS::currentScreen() == CardputerOS::Screen::Market) {
    CardputerOS::Market::update();
  }
  if (CardputerOS::currentScreen() == CardputerOS::Screen::SubGhz ||
      CardputerOS::currentScreen() == CardputerOS::Screen::Rf) {
    CardputerOS::SubGhz::update();
  }
  if (CardputerOS::currentScreen() == CardputerOS::Screen::Tempo) {
    CardputerOS::Tempo::update();
  }
  if (CardputerOS::currentScreen() == CardputerOS::Screen::Gps) {
    CardputerOS::Gps::update();
  }
  // Instalador e app Apps (descargas, gravacao), como no loop() real.
  CardputerOS::FirmwareInstall::update();
  CardputerOS::AppStore::update();
#endif
}

void sendKey(char character) {
  Keyboard_Class::KeysState keys = baseKeys();
  keys.word = {character};
  CardputerOS::processKeys(keys, true);
  keys = baseKeys();
  CardputerOS::processKeys(keys, false);
  tick(0);
}

void sendSpecial(const std::string& name) {
  Keyboard_Class::KeysState keys = baseKeys();
  if (name == "ENTER") {
    keys.enter = true;
  } else if (name == "DEL") {
    keys.del = true;
  } else if (name == "TAB") {
    keys.tab = true;
  } else if (name == "FN_DEL") {
    keys.fn = true;
    keys.del = true;
  } else if (name == "UP") {
    keys.word = {';'};
  } else if (name == "DOWN") {
    keys.word = {'.'};
  } else if (name == "LEFT") {
    keys.word = {','};
  } else if (name == "RIGHT") {
    keys.word = {'/'};
  }
  CardputerOS::processKeys(keys, true);
  keys = baseKeys();
  CardputerOS::processKeys(keys, false);
  tick(0);
}

void setMod(const std::string& name, bool on) {
  if (name == "ctrl") modCtrl = on;
  else if (name == "alt") modAlt = on;
  else if (name == "opt") modOpt = on;
  else if (name == "shift") modShift = on;
  else if (name == "fn") modFn = on;
  else if (name == "tab") modTab = on;
}

}  // namespace

int main() {
  // O aparelho real comeca sem Wi-Fi ligado; o emulador simula a mesma
  // ligacao (instantanea, com quaisquer credenciais) atraves da app
  // Sabemos ou de "Mercado" + Enter quando ainda sem rede.
  wifiStatus = WL_DISCONNECTED;
#ifndef EMULATOR_MESH
  // Router simulado (a app Wi-Fi CSI le estes dados do AP).
  const uint8_t bssid[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};
  std::memcpy(fakeAp.bssid, bssid, sizeof(bssid));
  std::memcpy(fakeAp.ssid, "RedeDemo", 9);
  fakeAp.primary = 6;
  fakeAp.rssi = -55;
#endif
  SD.present = true;
  SD.add("/", true);
  SD.add("/books", true);
  SD.add("/books/bem-vindo.txt", false,
         "Bem-vindo ao Cardputer OS.\nEste livro existe apenas no emulador.\n");
  std::string example;
  for (int i = 1; i <= 25; ++i) {
    example += "Linha " + std::to_string(i) + ": exemplo de leitura.\n";
  }
  SD.add("/books/exemplo.txt", false, example);
  setup();
  printState();

  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream iss(line);
    std::string command;
    iss >> command;
    if (command == "KEY") {
      // O caracter pode ser um espaco: le-se o resto da linha, sem saltar espacos.
      std::string value = line.size() > 4 ? line.substr(4) : "";
      if (!value.empty()) sendKey(value[0]);
    } else if (command == "SPECIAL") {
      std::string name;
      iss >> name;
      sendSpecial(name);
    } else if (command == "MOD") {
      std::string name;
      std::string state;
      iss >> name >> state;
      setMod(name, state == "on");
      // Da feedback visual imediato no ecra "Teclado", que mostra o
      // estado de cada modificador em tempo real; nos outros ecras, so
      // o proximo KEY/SPECIAL reflete o modificador (tal como no
      // aparelho real, que so atualiza ao haver um evento de tecla).
      if (CardputerOS::currentScreen() == CardputerOS::Screen::KeyboardTest) {
        CardputerOS::processKeys(baseKeys(), false);
      }
    } else if (command == "TICK") {
      uint32_t ms = 1000;
      iss >> ms;
      tick(ms);
#ifdef EMULATOR_MESH
    } else if (command == "MESH") {
      std::string scenario;
      iss >> scenario;
      MeshtasticSim::apply(scenario);
      // Redesenha ja a vista principal (MeshUi so redesenha 1x por segundo).
      tick(1000);
#endif
    } else if (command == "WIFI") {
      // Rede simulada (como a guardada no microSD do aparelho): as apps
      // que precisam de Wi-Fi (Apps, Mercado) passam a "ter rede".
      std::string mode;
      iss >> mode;
      wifiStatus = mode == "off" ? WL_DISCONNECTED : WL_CONNECTED;
      tick(100);
    } else if (command == "CC1101") {
      std::string mode;
      iss >> mode;
      CardputerOS::Cc1101::simulateMissing(mode == "missing");
      cc1101Present = mode != "missing";
#ifndef EMULATOR_MESH
    } else if (command == "CSI") {
      std::string mode;
      iss >> mode;
      csiMode = mode == "move" ? CsiMode::Move
              : mode == "line" ? CsiMode::Line
              : mode == "spotA" ? CsiMode::SpotA
              : mode == "spotB" ? CsiMode::SpotB : CsiMode::Still;
#endif
    } else if (command == "QUIT") {
      break;
    }
    // "STATE" e qualquer comando desconhecido so devolvem o estado atual.
    printState();
  }
  return 0;
}
