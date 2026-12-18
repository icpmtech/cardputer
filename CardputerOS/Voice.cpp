#include "Voice.h"

#include "Navigation.h"
#include "Sabemos.h"
#include "Sound.h"
#include "Ui.h"

#ifdef ARDUINO
#include <Preferences.h>
#include <cctype>
#include <cstring>
#ifdef ARDUINO
#include <SD.h>
#include "SdBus.h"
#endif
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
constexpr char CONTACTS_PATH[] = "/voz-contactos.txt";  // formato: nome:id;nome:id;... (SD, nao NVS)

struct Contact {
  char name[NAME_CAPACITY + 1];
  char id[ID_CAPACITY + 1];
};

enum class View : uint8_t { Contacts, Call, NewContact };
enum class CallState : uint8_t { Idle, Calling, Ringing, InCall };
// Nome da maquina que esta a ligar ao aparelho (campo "de" do sinal do PC).
char vozChamador[24] = "PC";
uint8_t vozPisca = 0;
// Motivo do fim da chamada (vem do servidor) e aviso mostrado no ecra de chamada.
char vozMotivo[24] = "";
char vozAviso[24] = "";
uint32_t vozAvisoAte = 0;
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
  String text;
  if (SdBus::mount(true) && SD.exists(CONTACTS_PATH)) {
    File file = SD.open(CONTACTS_PATH, FILE_READ);
    if (file) {
      text = file.readString();
      file.close();
    }
  }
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
  if (!SdBus::mount(true)) return;
  if (SD.exists(CONTACTS_PATH)) SD.remove(CONTACTS_PATH);
  File file = SD.open(CONTACTS_PATH, FILE_WRITE);
  if (file) {
    file.print(text);
    file.close();
  }
#endif
}

// ---------- Icones (desenhados com primitivas, sem ficheiros) ----------
// Guarda o PC que ligou como contacto, para o poder chamar de volta.
void addCallerContact() {
  loadContacts();
  if (!vozChamador[0] || std::strcmp(vozChamador, "PC") == 0) return;
  for (size_t i = 0; i < contactCount; ++i) {
    bool igual = true;
    for (size_t k = 0;; ++k) {
      const int a = std::tolower(static_cast<unsigned char>(contacts[i].name[k]));
      const int b = std::tolower(static_cast<unsigned char>(vozChamador[k]));
      if (a != b) { igual = false; break; }
      if (!a) break;
    }
    if (igual) return;  // ja existe
  }
  if (contactCount >= MAX_CONTACTS) return;
  Contact& c = contacts[contactCount];
  std::snprintf(c.name, sizeof(c.name), "%s", vozChamador);
  char tres[4] = {0, 0, 0, 0};
  for (int k = 0; k < 3 && vozChamador[k]; ++k) {
    tres[k] = static_cast<char>(std::toupper(static_cast<unsigned char>(vozChamador[k])));
  }
  std::snprintf(c.id, sizeof(c.id), "%s-%02u", tres, static_cast<unsigned>(contactCount + 1));
  ++contactCount;
  saveContacts();
}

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
  Ui::frame("VOZ | CONTACTOS", "setas escolher  ENTER ligar  N novo  X apagar");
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
  // Microfone e altifalante nao podem partilhar o mesmo I2S (I2S_NUM_0 por omissao):
  // o begin de um desfaz o do outro. O microfone usa o I2S_NUM_1 durante a chamada.
  auto micCfg = M5Cardputer.Mic.config();
  micCfg.i2s_port = I2S_NUM_1;
  M5Cardputer.Mic.config(micCfg);
  // Tarefa do altifalante (M5Unified): pilha = 1536 + dma_buf_len*4. Com 256 estourava
  // ao escrever um log (canario, PANIC). 512 x 4 da pilha maior e a mesma memoria DMA.
  auto speakerCfg = M5Cardputer.Speaker.config();
  speakerCfg.dma_buf_len = 512;
  speakerCfg.dma_buf_count = 4;
  M5Cardputer.Speaker.config(speakerCfg);
  if (!M5Cardputer.Mic.begin() || !M5Cardputer.Speaker.begin()) return false;
  M5Cardputer.Speaker.setVolume(255);  // volume maximo para o toque e o audio da chamada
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
uint32_t vozLastRing = 0;

// Estado da chamada no PC: "livre", "pc_liga_aparelho", "aparelho_liga_pc", "ativa" ou "" (sem rede).
// Sem String no ciclo de 1 s: a resposta (~40 bytes) le-se para um buffer fixo,
// para nao fragmentar a heap a cada consulta.
const char* vozSinal() {
  if (WiFi.status() != WL_CONNECTED) return "";
  static char corpo[160];
  size_t lidos = 0;
  HTTPClient http;
  http.begin(String(VOZ_SERVIDOR) + "/voz/aparelho/sinal");
  http.setTimeout(800);
  if (http.GET() == HTTP_CODE_OK) {
    WiFiClient* stream = http.getStreamPtr();
    const uint32_t deadline = millis() + 800;
    while (lidos < sizeof(corpo) - 1 && millis() < deadline) {
      const int disponivel = stream ? stream->available() : 0;
      if (disponivel <= 0) {
        if (!http.connected()) break;
        delay(2);
        continue;
      }
      lidos += stream->readBytes(corpo + lidos,
                                 min(static_cast<size_t>(disponivel), sizeof(corpo) - 1 - lidos));
    }
  }
  http.end();
  corpo[lidos] = '\0';
  const char* de = std::strstr(corpo, "\"de\":\"");
  if (de) {
    const char* inicio = de + 6;
    const char* fim = std::strchr(inicio, '"');
    if (fim && fim > inicio) {
      const size_t n = min(static_cast<size_t>(fim - inicio), static_cast<size_t>(23));
      std::snprintf(vozChamador, sizeof(vozChamador), "%.*s", static_cast<int>(n), inicio);
    }
  }
  vozMotivo[0] = '\0';
  const char* mot = std::strstr(corpo, "\"motivo\":\"");
  if (mot) {
    const char* ini = mot + 10;
    const char* fim = std::strchr(ini, '"');
    if (fim && fim > ini) {
      std::snprintf(vozMotivo, sizeof(vozMotivo), "%.*s", static_cast<int>(min(static_cast<size_t>(fim - ini), sizeof(vozMotivo) - 1)), ini);
    }
  }
  if (std::strstr(corpo, "pc_liga_aparelho")) return "pc_liga_aparelho";
  if (std::strstr(corpo, "aparelho_liga_pc")) return "aparelho_liga_pc";
  if (std::strstr(corpo, "ativa")) return "ativa";
  if (std::strstr(corpo, "livre")) return "livre";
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
  if (call != CallState::Idle && transport == Transport::Wifi) vozPost("/voz/aparelho/desligar");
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

// Janela modal sobre o ecra de chamada quando o PC esta a ligar ao aparelho.
void drawRingWindow() {
  auto& d = M5Cardputer.Display;
  const uint16_t janela = 0x1947, cabeca = 0x3C1E, texto = 0xFFFF, sub = 0xCE79;
  const uint16_t verde = 0x07E0, vermelho = 0xF800;
  // Sombra e janela arredondada, centrada no ecra.
  d.fillRoundRect(26, 22, 192, 96, 8, 0x0000);
  d.fillRoundRect(24, 20, 192, 96, 8, janela);
  d.drawRoundRect(24, 20, 192, 96, 8, cabeca);
  // Barra de titulo com pontos a piscar (mudam a cada toque).
  d.fillRoundRect(24, 20, 192, 18, 8, cabeca);
  d.fillRect(24, 28, 192, 10, cabeca);
  d.setTextColor(texto, cabeca);
  d.setTextSize(1);
  d.setCursor(32, 25);
  d.print("CHAMADA DO PC");
  for (int i = 0; i < 3; ++i) {
    d.fillCircle(192 + i * 8, 29, 2, ((vozPisca + i) % 3 == 0) ? verde : sub);
  }
  // Nome da maquina em grande (ate 15 caracteres cabem na janela).
  char nome[16];
  std::snprintf(nome, sizeof(nome), "%s", vozChamador);
  d.setTextSize(2);
  d.setTextColor(texto, janela);
  d.setCursor(32, 46);
  d.print(nome);
  d.setTextSize(1);
  d.setTextColor(sub, janela);
  d.setCursor(32, 72);
  d.print("a ligar-te agora...");
  // Botoes: Enter atende (verde), Backspace recusa (vermelho).
  d.fillRoundRect(32, 90, 84, 18, 6, verde);
  d.setTextColor(0x0000, verde);
  d.setCursor(40, 95);
  d.print("ENTER atender");
  d.fillRoundRect(124, 90, 84, 18, 6, vermelho);
  d.setTextColor(texto, vermelho);
  d.setCursor(132, 95);
  d.print("BACK recusar");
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
  d.print(vozAvisoAte && vozAviso[0] ? vozAviso : state);
  d.setCursor(56, 82);
  d.printf("Transporte: %s", transportName());
  d.setCursor(56, 98);
  d.print(active ? "vermelho: desligar" : "verde: ligar");
  if (call == CallState::Ringing) drawRingWindow();
}

void draw() {
  loadContacts();
  if (view == View::Contacts) drawContacts();
  else if (view == View::NewContact) drawNewContact();
  else drawCall();
}

}  // namespace

// Ao sair da app: o microfone para e o altifalante volta ao estado normal (sons das teclas).
void close() {
#ifdef ARDUINO
  if (vozAudioReady) {
    M5Cardputer.Mic.end();
    M5Cardputer.Speaker.end();
    vozAudioReady = false;
  }
  CardputerOS::Sound::begin();
#endif
}

void open() {
  view = View::Contacts;
#ifdef ARDUINO
  // Para receber chamadas do PC, a app Voz precisa do Wi-Fi ligado (mesmo com LoRa).
  if (WiFi.status() != WL_CONNECTED) Sabemos::autoConnectSaved();
#endif
  draw();
}

void handleDirection(Direction direction) {
  if (view != View::Contacts) return;
  loadContacts();
  if (direction == Direction::Up && selected > 0) {
    --selected;
  } else if (direction == Direction::Down && selected + 1 < contactCount) {
    ++selected;
  } else {
    return;
  }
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

// Aviso no ecra de chamada quando o PC recusa ou nao atende a chamada do aparelho.
void vozAvisoDeMotivo() {
  const char* texto = "";
  if (std::strcmp(vozMotivo, "recusada") == 0) texto = "Recusada pelo PC";
  else if (std::strcmp(vozMotivo, "nao_atendida") == 0) texto = "Nao atendida";
  else if (std::strcmp(vozMotivo, "sem_resposta") == 0) texto = "Sem resposta";
  std::snprintf(vozAviso, sizeof(vozAviso), "%s", texto);
  vozAvisoAte = millis() + 4000;
}

void update() {
#ifdef ARDUINO
  if (WiFi.status() != WL_CONNECTED) return;
  if (vozAvisoAte && millis() >= vozAvisoAte) {
    vozAvisoAte = 0;
    vozAviso[0] = '\0';
    if (view == View::Call) draw();
  }
  // Chamada do PC a tocar: toque de 400 ms a cada 2 s, ate atender ou recusar.
  if (call == CallState::Ringing && vozAudioStart() && millis() - vozLastRing >= 2000) {
    vozLastRing = millis();
    M5Cardputer.Speaker.setVolume(255);
    M5Cardputer.Speaker.tone(1000, 450);  // tom mais alto e um pouco mais longo
    ++vozPisca;
    if (view == View::Call) draw();
  }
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
  const char* sinal = vozSinal();
  if (sinal[0] == '\0') return;
  // PC a ligar ao aparelho: toca mesmo que o aparelho estivesse a «chamar» (estado preso).
  if (std::strcmp(sinal, "pc_liga_aparelho") == 0 && (call == CallState::Idle || call == CallState::Calling)) {
    call = CallState::Ringing;
    view = View::Call;
    addCallerContact();
    draw();
    return;
  }
  if (call == CallState::Idle) return;
  bool mudou = false;
  if (std::strcmp(sinal, "livre") == 0) {
    if (call == CallState::Calling) vozAvisoDeMotivo();
    call = CallState::Idle;  // PC desligou, recusou ou o toque expirou
    mudou = true;
  } else if (std::strcmp(sinal, "ativa") == 0 && call == CallState::Calling) {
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
