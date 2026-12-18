#include "Voice.h"

#include "Navigation.h"
#include "Sabemos.h"
#include "Ui.h"

#ifdef ARDUINO
#include <Preferences.h>
#ifdef ARDUINO
#include <HTTPClient.h>
#include <WiFi.h>
#endif
#endif

#include <cstdio>
#include <cstring>

namespace CardputerOS {
namespace Voice {
namespace {

constexpr size_t MAX_CONTACTS = 8;
constexpr size_t NAME_CAPACITY = 12;
constexpr size_t ID_CAPACITY = 8;
constexpr char PREF_KEY[] = "voice_ct";  // formato: nome:id;nome:id;...

struct Contact {
  char name[NAME_CAPACITY + 1];
  char id[ID_CAPACITY + 1];
};

enum class View : uint8_t { Contacts, Call, NewContact };
enum class CallState : uint8_t { Idle, Calling, Ringing, InCall };
enum class Transport : uint8_t { LoRa, Wifi };

Contact contacts[MAX_CONTACTS];
size_t contactCount = 0;
bool loaded = false;

View view = View::Contacts;
CallState call = CallState::Idle;
Transport transport = Transport::LoRa;
size_t selected = 0;
char newName[NAME_CAPACITY + 1] = {};
size_t newNameLength = 0;

const char* transportName() { return transport == Transport::LoRa ? "LoRa" : "Wi-Fi"; }

// ---------- Persistencia (NVS, espaco "cpos") ----------
void loadContacts() {
  if (loaded) return;
  loaded = true;
  contactCount = 0;
#ifdef ARDUINO
  Preferences preferences;
  if (!preferences.begin("cpos", true)) return;
  String text = preferences.getString(PREF_KEY, "");
  preferences.end();
  size_t start = 0;
  while (start < text.length() && contactCount < MAX_CONTACTS) {
    int end = text.indexOf(';', start);
    if (end < 0) end = text.length();
    String item = text.substring(start, end);
    int colon = item.indexOf(':');
    if (colon > 0) {
      Contact& c = contacts[contactCount];
      std::snprintf(c.name, sizeof(c.name), "%s", item.substring(0, colon).c_str());
      std::snprintf(c.id, sizeof(c.id), "%s", item.substring(colon + 1).c_str());
      ++contactCount;
    }
    start = end + 1;
  }
#endif
  if (contactCount == 0) {
    // Lista inicial, so na primeira utilizacao.
    std::snprintf(contacts[0].name, sizeof(contacts[0].name), "Ana");
    std::snprintf(contacts[0].id, sizeof(contacts[0].id), "ANA-01");
    std::snprintf(contacts[1].name, sizeof(contacts[1].name), "Bruno");
    std::snprintf(contacts[1].id, sizeof(contacts[1].id), "BRU-02");
    contactCount = 2;
  }
}

void saveContacts() {
#ifdef ARDUINO
  String text;
  for (size_t i = 0; i < contactCount; ++i) {
    if (i) text += ';';
    text += contacts[i].name;
    text += ':';
    text += contacts[i].id;
  }
  Preferences preferences;
  if (!preferences.begin("cpos", false)) return;
  preferences.putString(PREF_KEY, text);
  preferences.end();
#endif
}

// ---------- Icones (desenhados com primitivas, sem ficheiros) ----------
void drawPhoneIcon(int x, int y, uint16_t color) {
  auto& d = M5Cardputer.Display;
  // Auscultador: duas bolas e uma curva.
  d.fillCircle(x + 4, y + 4, 4, color);
  d.fillCircle(x + 12, y + 12, 4, color);
  d.fillRect(x + 4, y + 3, 9, 10, color);
  d.fillRect(x + 7, y + 6, 9, 9, BLACK);
  d.fillRect(x + 9, y + 9, 6, 6, color);
}

void drawPersonIcon(int x, int y, uint16_t color) {
  auto& d = M5Cardputer.Display;
  d.fillCircle(x + 8, y + 5, 4, color);      // cabeca
  d.fillRoundRect(x + 2, y + 10, 12, 6, 3, color);  // corpo
}

void drawContacts() {
  Ui::frame("VOZ | CONTACTOS", "1/2 escolher  ENTER ligar  N novo  X apagar");
  auto& d = M5Cardputer.Display;
  char line[48];
  for (size_t i = 0; i < contactCount; ++i) {
    const int y = 24 + static_cast<int>(i) * 14;
    drawPersonIcon(4, y - 2, i == selected ? 0xFFE0 : 0x7BEF);
    std::snprintf(line, sizeof(line), "%-8s %s", contacts[i].name, contacts[i].id);
    d.setCursor(24, y);
    d.print(line);
  }
  if (contactCount == 0) {
    d.setCursor(4, 40);
    d.print("Sem contactos. Carregue em N.");
  }
  std::snprintf(line, sizeof(line), "Transporte: %s", transportName());
  d.setCursor(4, 104);
  d.print(line);
}

void drawNewContact() {
  Ui::frame("VOZ | NOVO CONTACTO", "escreva o nome  ENTER guardar  BACKSPACE");
  auto& d = M5Cardputer.Display;
  d.setCursor(4, 36);
  d.print("Nome:");
  d.setCursor(4, 54);
  d.print(newName);
  d.print("_");
  d.setCursor(4, 90);
  d.print("Limite: 12 caracteres");
}

// Botao de chamada: verde para ligar, vermelho com icone de desligar para terminar.
void drawCallButton(int x, int y, bool hangup) {
  auto& d = M5Cardputer.Display;
  const uint16_t color = hangup ? 0xF800 : 0x07E0;  // vermelho / verde
  d.fillCircle(x, y, 13, color);
  if (hangup) {
    // Telefone inclinado com um traco: "desligar".
    d.fillCircle(x - 4, y - 4, 3, 0xFFFF);
    d.fillCircle(x + 4, y + 4, 3, 0xFFFF);
    d.fillRect(x - 5, y - 2, 11, 6, 0xFFFF);
    d.drawLine(x - 9, y + 9, x + 9, y - 9, 0xFFFF);
    d.drawLine(x - 8, y + 9, x + 10, y - 9, 0xFFFF);
  } else {
    drawPhoneIcon(x - 9, y - 9, 0xFFFF);
  }
}

#ifdef ARDUINO
// Servidor de voz no PC (rede local). Se o IP do PC mudar, ajustar aqui.
constexpr char VOZ_SERVIDOR[] = "http://192.168.1.107:4181";
constexpr uint32_t VOZ_RATE = 8000;
constexpr size_t VOZ_SAMPLES = 512;  // 64 ms por bloco
int16_t vozMic[VOZ_SAMPLES];
uint8_t vozRx[2048];
bool vozAudioReady = false;

bool vozAudioStart() {
  if (vozAudioReady) return true;
  if (!M5Cardputer.Mic.begin() || !M5Cardputer.Speaker.begin()) return false;
  vozAudioReady = true;
  return true;
}

// Um ciclo de chamada: envia um bloco do microfone e toca o que o telemovel mandou.
void vozCycle() {
  if (M5Cardputer.Mic.record(vozMic, VOZ_SAMPLES, VOZ_RATE)) {
    HTTPClient http;
    http.begin(String(VOZ_SERVIDOR) + "/voz/aparelho/enviar");
    http.setTimeout(1500);
    http.addHeader("Content-Type", "application/octet-stream");
    http.POST(reinterpret_cast<uint8_t*>(vozMic), VOZ_SAMPLES * sizeof(int16_t));
    http.end();
  }
  HTTPClient http;
  http.begin(String(VOZ_SERVIDOR) + "/voz/aparelho/receber");
  http.setTimeout(1500);
  if (http.GET() == HTTP_CODE_OK) {
    WiFiClient* stream = http.getStreamPtr();
    size_t got = 0;
    const uint32_t deadline = millis() + 1500;
    while (got < sizeof(vozRx) && millis() < deadline) {
      const int available = stream ? stream->available() : 0;
      if (available <= 0) {
        if (!http.connected()) break;
        delay(2);
        continue;
      }
      got += stream->readBytes(vozRx + got, min(static_cast<size_t>(available), sizeof(vozRx) - got));
    }
    got &= ~static_cast<size_t>(1);  // amostras de 16 bits completas
    if (got >= 2) M5Cardputer.Speaker.playRaw(reinterpret_cast<const int16_t*>(vozRx), got / 2, VOZ_RATE, false, 1, 0);
  }
  http.end();
}

uint32_t vozLastPoll = 0;

// Estado da chamada no PC: "livre", "pc_liga_aparelho", "aparelho_liga_pc", "ativa" ou "" (sem rede).
String vozSinal() {
  if (WiFi.status() != WL_CONNECTED) return "";
  HTTPClient http;
  http.begin(String(VOZ_SERVIDOR) + "/voz/aparelho/sinal");
  http.setTimeout(800);
  String corpo;
  if (http.GET() == HTTP_CODE_OK) corpo = http.getString();
  http.end();
  if (corpo.indexOf("pc_liga_aparelho") >= 0) return "pc_liga_aparelho";
  if (corpo.indexOf("aparelho_liga_pc") >= 0) return "aparelho_liga_pc";
  if (corpo.indexOf("ativa") >= 0) return "ativa";
  if (corpo.indexOf("livre") >= 0) return "livre";
  return "";
}

// Pedido POST sem corpo ao servidor de voz; true se respondeu 200.
bool vozPost(const char* caminho) {
  if (WiFi.status() != WL_CONNECTED) return false;
  HTTPClient http;
  http.begin(String(VOZ_SERVIDOR) + caminho);
  http.setTimeout(1500);
  const int codigo = http.POST(String(""));
  http.end();
  return codigo == HTTP_CODE_OK;
}
#endif

void startCall() {
  call = CallState::Calling;
#ifdef ARDUINO
  if (transport == Transport::Wifi) {
    if (WiFi.status() != WL_CONNECTED) Sabemos::autoConnectSaved();
    if (!vozPost("/voz/aparelho/ligar")) call = CallState::Idle;
  }
#endif
}

void endCall() {
#ifdef ARDUINO
  if (call != CallState::Idle && transport == Transport::Wifi) vozPost("/voz/desligar");
#endif
  call = CallState::Idle;
}

void answerCall() {
#ifdef ARDUINO
  if (!vozPost("/voz/aparelho/atender")) {
    endCall();
    return;
  }
#endif
  call = CallState::InCall;
}

void drawCall() {
  const bool active = call != CallState::Idle;
  const char* state = call == CallState::Calling ? "A chamar..."
                      : call == CallState::Ringing ? "Chamada do PC!"
                      : call == CallState::InCall ? "Em chamada"
                                                  : "Pronto para ligar";
  Ui::frame("VOZ | CHAMADA", call == CallState::Ringing ? "ENTER atender  BACKSPACE recusar"
                             : active ? "ENTER desligar  BACKSPACE contactos"
                                      : "ENTER ligar  BACKSPACE contactos");
  auto& d = M5Cardputer.Display;
  d.setCursor(4, 24);
  d.print(contacts[selected].name);
  d.setCursor(4, 40);
  d.print(contacts[selected].id);
  drawCallButton(34, 74, active);
  d.setCursor(56, 66);
  d.print(state);
  d.setCursor(56, 82);
  d.printf("Transporte: %s", transportName());
  d.setCursor(56, 98);
  d.print(active ? "vermelho: desligar" : "verde: ligar");
}

void draw() {
  loadContacts();
  if (view == View::Contacts) drawContacts();
  else if (view == View::NewContact) drawNewContact();
  else drawCall();
}

}  // namespace

void open() {
  view = View::Contacts;
  draw();
}

void processKeys(const Keyboard_Class::KeysState& keys) {
  loadContacts();
  bool changed = false;

  if (view == View::NewContact) {
    for (char character : keys.word) {
      if (character < 32 || character > 126 || newNameLength >= NAME_CAPACITY) continue;
      newName[newNameLength++] = character;
      newName[newNameLength] = '\0';
      changed = true;
    }
    if (keys.enter && newNameLength > 0 && contactCount < MAX_CONTACTS) {
      Contact& c = contacts[contactCount];
      std::snprintf(c.name, sizeof(c.name), "%s", newName);
      std::snprintf(c.id, sizeof(c.id), "%c%c%c-%02u", newName[0],
                    newNameLength > 1 ? newName[1] : 'X',
                    newNameLength > 2 ? newName[2] : 'X',
                    static_cast<unsigned>(contactCount + 1));
      ++contactCount;
      selected = contactCount - 1;
      saveContacts();
      newNameLength = 0;
      newName[0] = '\0';
      view = View::Contacts;
      changed = true;
    }
    if (changed) draw();
    return;
  }

  if (view == View::Contacts) {
    for (char character : keys.word) {
      if (character == '1' && selected > 0) {
        --selected;
        changed = true;
      } else if (character == '2' && selected + 1 < contactCount) {
        ++selected;
        changed = true;
      } else if (character == 't' || character == 'T') {
        transport = transport == Transport::LoRa ? Transport::Wifi : Transport::LoRa;
        changed = true;
      } else if (character == 'n' || character == 'N') {
        if (contactCount < MAX_CONTACTS) {
          newNameLength = 0;
          newName[0] = '\0';
          view = View::NewContact;
          changed = true;
        }
      } else if (character == 'x' || character == 'X') {
        if (contactCount > 0) {
          for (size_t i = selected; i + 1 < contactCount; ++i) contacts[i] = contacts[i + 1];
          --contactCount;
          if (selected >= contactCount && selected > 0) --selected;
          saveContacts();
          changed = true;
        }
      }
    }
    if (keys.enter && contactCount > 0) {
      view = View::Call;
      startCall();
      changed = true;
    }
  } else {  // View::Call
    if (keys.enter) {
      if (call == CallState::Idle) startCall();
      else if (call == CallState::Ringing) answerCall();
      else endCall();
      changed = true;
    }
  }
  if (changed) draw();
}

void update() {
#ifdef ARDUINO
  if (WiFi.status() != WL_CONNECTED) return;
  if (call == CallState::InCall) {
    if (!vozAudioStart()) {
      endCall();
      if (view == View::Call) draw();
      return;
    }
    vozCycle();
  }
  // Sinalizacao: uma consulta por segundo.
  if (millis() - vozLastPoll < 1000) return;
  vozLastPoll = millis();
  const String sinal = vozSinal();
  if (sinal.isEmpty()) return;
  if (call == CallState::Idle) {
    if (sinal == "pc_liga_aparelho") {
      call = CallState::Ringing;
      view = View::Call;
      draw();
    }
    return;
  }
  bool mudou = false;
  if (sinal == "livre") {
    call = CallState::Idle;  // PC desligou, recusou ou o toque expirou
    mudou = true;
  } else if (sinal == "ativa" && call == CallState::Calling) {
    call = CallState::InCall;
    mudou = true;
  }
  if (mudou && view == View::Call) draw();
#endif
}

bool handleBack() {
  if (view == View::NewContact) {
    view = View::Contacts;
    draw();
    return true;
  }
  if (view == View::Call) {
    endCall();
    view = View::Contacts;
    draw();
    return true;
  }
  return false;
}

}  // namespace Voice
}  // namespace CardputerOS
