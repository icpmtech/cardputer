// Espelho de depuracao: ver DebugMirror.h para o protocolo. So compilado na
// variante cardputer-os-debug (CARDPUTER_DEBUG_MIRROR).
#ifdef CARDPUTER_DEBUG_MIRROR

#include "DebugMirror.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mbedtls/sha256.h>

#include "Navigation.h"
#include "Launcher.h"
#include "MemoryManager.h"
#include "MicroKernel.h"
#include "SdBus.h"
#ifdef CARDPUTER_BLE_SCANNER
#include "BleScanner.h"
#endif
#include <SD.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <driver/gpio.h>

#ifdef CARDPUTER_OS_NO_MESH
#define CPOS_MIRROR_VARIANT "debug"
#else
#define CPOS_MIRROR_VARIANT "debug mesh"
#endif
#include <mbedtls/base64.h>
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
#include <hal/usb_serial_jtag_ll.h>
#endif

extern "C" {
RTC_NOINIT_ATTR volatile uint32_t cpos_stage;
RTC_NOINIT_ATTR volatile uint32_t cpos_loops;
RTC_NOINIT_ATTR volatile uint32_t cpos_mirror_stage;
RTC_NOINIT_ATTR volatile uint32_t cpos_commands;
}

namespace CardputerOS {
void processKeys(const Keyboard_Class::KeysState& keys, bool pressed);

namespace DebugMirror {
namespace {

constexpr uint32_t SESSION_TIMEOUT_MS = 5000;
constexpr uint32_t FRAME_INTERVAL_MS = 120;
constexpr uint32_t HEARTBEAT_INTERVAL_MS = 1000;
constexpr uint32_t BOOT_MAGIC = 0xC4D90A51;

// Painel "em T": cada escrita vai para o LCD real e, quando as dimensoes
// coincidem, tambem para o painel em RAM do sprite sombra. A biblioteca
// trata o painel atual como Panel_Device (reinterpret_cast em LGFXBase),
// por isso o envelope tem de derivar de Panel_Device e reencaminhar todos
// os metodos virtuais. O estado em linha de IPanel (largura, altura,
// rotacao, profundidade) e copiado do painel real apos cada alteracao.
// A copia do ecra no aparelho e RGB332 (1 byte por pixel): 240x135 = 32 KB, cabe no maior bloco
// livre (RGB565 seriam 63 KB e nao cabem sem PSRAM). O PC converte para RGB565 (device.js).
constexpr uint8_t SHADOW_BYTES_PER_PIXEL = 1;

// Diagnostico: quantas escritas foram encaminhadas para a copia (aparece em @@HB como "sw").
uint32_t shadowWrites = 0;

// Cor RGB565 (formato do painel) -> RGB332 (formato da copia).
inline uint32_t raw565ToRaw332(uint32_t raw) {
  const uint32_t r5 = (raw >> 11) & 0x1F;
  const uint32_t g6 = (raw >> 5) & 0x3F;
  const uint32_t b5 = raw & 0x1F;
  return ((r5 >> 2) << 5) | ((g6 >> 3) << 2) | (b5 >> 3);
}

class MirrorPanel : public lgfx::Panel_Device {
 public:
  MirrorPanel(lgfx::Panel_Device* real, lgfx::IPanel* shadow, uint16_t shadowWidth,
              uint16_t shadowHeight)
      : real_(real), shadow_(shadow), shadowWidth_(shadowWidth), shadowHeight_(shadowHeight) {
    config(real->config());
    setLight(real->light());
    sync();
  }

  bool shadowActive() const {
    return shadow_ != nullptr && _width == shadowWidth_ && _height == shadowHeight_ &&
           _write_depth == lgfx::rgb565_2Byte;
  }

  bool init(bool useReset) override {
    const bool ok = real_->init(useReset);
    sync();
    return ok;
  }
  bool initTouch(void) override { return real_->initTouch(); }
  void initBus(void) override { real_->initBus(); }
  void releaseBus(void) override { real_->releaseBus(); }
  uint_fast8_t getTouchRaw(lgfx::touch_point_t* tp, uint_fast8_t count) override {
    return real_->getTouchRaw(tp, count);
  }

  // A contagem de startWrite/endWrite do envelope decide quando abrir e
  // fechar a transacao; o painel real mantem a sua propria contagem.
  void beginTransaction(void) override { real_->startWrite(); }
  void endTransaction(void) override { real_->endWrite(); }

  void setBrightness(uint8_t brightness) override { real_->setBrightness(brightness); }
  lgfx::color_depth_t setColorDepth(lgfx::color_depth_t depth) override {
    const auto result = real_->setColorDepth(depth);
    sync();
    return result;
  }
  void setInvert(bool invert) override {
    real_->setInvert(invert);
    sync();
  }
  void setRotation(uint_fast8_t rotation) override {
    real_->setRotation(rotation);
    sync();
  }
  void setSleep(bool sleep) override { real_->setSleep(sleep); }
  void setPowerSave(bool powerSave) override { real_->setPowerSave(powerSave); }
  void writeCommand(uint32_t cmd, uint_fast8_t length) override { real_->writeCommand(cmd, length); }
  void writeData(uint32_t data, uint_fast8_t length) override { real_->writeData(data, length); }
  void initDMA(void) override { real_->initDMA(); }
  void waitDMA(void) override { real_->waitDMA(); }
  bool dmaBusy(void) override { return real_->dmaBusy(); }
  void waitDisplay(void) override { real_->waitDisplay(); }
  bool displayBusy(void) override { return real_->displayBusy(); }
  void display(uint_fast16_t x, uint_fast16_t y, uint_fast16_t w, uint_fast16_t h) override {
    real_->display(x, y, w, h);
  }
  bool isReadable(void) const override { return real_->isReadable(); }
  bool isBusShared(void) const override { return real_->isBusShared(); }
  int32_t getScanLine(void) override { return real_->getScanLine(); }

  void writeBlock(uint32_t rawcolor, uint32_t length) override {
    if (shadowActive()) shadow_->writeBlock(raw565ToRaw332(rawcolor), length);
    real_->writeBlock(rawcolor, length);
    markDirty();
  }
  void setWindow(uint_fast16_t xs, uint_fast16_t ys, uint_fast16_t xe, uint_fast16_t ye) override {
    if (shadowActive()) shadow_->setWindow(xs, ys, xe, ye);
    real_->setWindow(xs, ys, xe, ye);
  }
  void drawPixelPreclipped(uint_fast16_t x, uint_fast16_t y, uint32_t rawcolor) override {
    if (shadowActive()) {
      ++shadowWrites;
      shadow_->drawPixelPreclipped(x, y, raw565ToRaw332(rawcolor));
    }
    real_->drawPixelPreclipped(x, y, rawcolor);
    markDirty();
  }
  void writeFillRectPreclipped(uint_fast16_t x, uint_fast16_t y, uint_fast16_t w, uint_fast16_t h,
                               uint32_t rawcolor) override {
    if (shadowActive()) {
      ++shadowWrites;
      shadow_->writeFillRectPreclipped(x, y, w, h, raw565ToRaw332(rawcolor));
    }
    real_->writeFillRectPreclipped(x, y, w, h, rawcolor);
    markDirty();
  }
  // As funcoes com pixelcopy_t avancam a posicao de leitura do parametro:
  // o sombra recebe uma copia para o LCD real ler a mesma imagem desde o
  // inicio.
  void writeImage(uint_fast16_t x, uint_fast16_t y, uint_fast16_t w, uint_fast16_t h,
                  lgfx::pixelcopy_t* param, bool useDma) override {
    if (shadowActive()) {
      lgfx::pixelcopy_t copy = *param;
      copy.dst_depth = lgfx::rgb332_1Byte;  // a copia e RGB332: o pixelcopy converte da origem
      ++shadowWrites;
      shadow_->writeImage(x, y, w, h, &copy, false);
    }
    real_->writeImage(x, y, w, h, param, useDma);
    markDirty();
  }
  void writeImageARGB(uint_fast16_t x, uint_fast16_t y, uint_fast16_t w, uint_fast16_t h,
                      lgfx::pixelcopy_t* param) override {
    if (shadowActive()) {
      lgfx::pixelcopy_t copy = *param;
      copy.dst_depth = lgfx::rgb332_1Byte;
      shadow_->writeImageARGB(x, y, w, h, &copy);
    }
    real_->writeImageARGB(x, y, w, h, param);
    markDirty();
  }
  void writePixels(lgfx::pixelcopy_t* param, uint32_t length, bool useDma) override {
    if (shadowActive()) {
      lgfx::pixelcopy_t copy = *param;
      copy.dst_depth = lgfx::rgb332_1Byte;
      shadow_->writePixels(&copy, length, false);
    }
    real_->writePixels(param, length, useDma);
    markDirty();
  }
  uint32_t readCommand(uint_fast16_t cmd, uint_fast8_t index, uint_fast8_t length) override {
    return real_->readCommand(cmd, index, length);
  }
  uint32_t readData(uint_fast8_t index, uint_fast8_t length) override {
    return real_->readData(index, length);
  }
  void readRect(uint_fast16_t x, uint_fast16_t y, uint_fast16_t w, uint_fast16_t h, void* dst,
                lgfx::pixelcopy_t* param) override {
    real_->readRect(x, y, w, h, dst, param);
  }
  void copyRect(uint_fast16_t dstX, uint_fast16_t dstY, uint_fast16_t w, uint_fast16_t h,
                uint_fast16_t srcX, uint_fast16_t srcY) override {
    if (shadowActive()) shadow_->copyRect(dstX, dstY, w, h, srcX, srcY);
    real_->copyRect(dstX, dstY, w, h, srcX, srcY);
    markDirty();
  }

  bool takeDirty() {
    const bool wasDirty = dirty_;
    dirty_ = false;
    return wasDirty;
  }

 private:
  void sync() {
    _width = real_->width();
    _height = real_->height();
    _rotation = real_->getRotation();
    _write_depth = real_->getWriteDepth();
    _read_depth = real_->getReadDepth();
    _invert = real_->getInvert();
  }
  void markDirty() { dirty_ = true; }

  lgfx::Panel_Device* real_;
  lgfx::IPanel* shadow_;
  uint16_t shadowWidth_;
  uint16_t shadowHeight_;
  volatile bool dirty_ = true;
};

// Sobrevive a um reinicio por software, panico ou watchdog (mas nao a um
// corte de energia): diz em que ecra estava o aparelho antes de reiniciar.
struct BootRecord {
  uint32_t magic;
  uint8_t screen;
  char lastKey[12];
};
RTC_NOINIT_ATTR BootRecord bootRecord;

// O sprite guarda o seu painel em memoria num membro protegido de
// LGFXBase; esta subclasse so o expoe.
class ShadowCanvas : public M5Canvas {
 public:
  lgfx::IPanel* memoryPanel() { return _panel; }
};

ShadowCanvas shadowCanvas;
MirrorPanel* mirrorPanel = nullptr;
bool mirrorEnabled = true;
bool forceFullFrame = true;
uint32_t lastHostMs = 0;
bool hostActive = false;
uint32_t lastFrameMs = 0;
uint32_t lastHeartbeatMs = 0;
uint32_t frameSeq = 0;
uint32_t framesSent = 0;
uint32_t bytesSent = 0;
uint32_t lastLoopMs = 0;
uint32_t loopMaxMs = 0;
uint32_t loopSumMs = 0;
uint32_t loopCount = 0;
Screen lastScreen = Screen::Menu;
uint32_t* rowHashes = nullptr;
char bootJson[200];
char commandLine[96];
size_t commandLength = 0;

const char* screenName(Screen screen) {
  switch (screen) {
    case Screen::Menu: return "Menu";
    case Screen::Library: return "Library";
    case Screen::Reader: return "Reader";
    case Screen::Sensors: return "Sensors";
    case Screen::About: return "About";
    case Screen::KeyboardTest: return "KeyboardTest";
    case Screen::Sabemos: return "Sabemos";
    case Screen::Processes: return "Processos";
    case Screen::Voice: return "Voz";
    case Screen::Meshtastic: return "Meshtastic";
    case Screen::Explorer: return "Explorer";
    case Screen::Settings: return "Settings";
    case Screen::FirmwareInstall: return "FirmwareInstall";
    case Screen::WifiCsi: return "WifiCsi";
    case Screen::BleScanner: return "BleScanner";
    case Screen::Gps: return "Gps";
    case Screen::HamLocator: return "HamLocator";
    case Screen::HamCalc: return "HamCalc";
    case Screen::Market: return "Market";
    case Screen::SubGhz: return "SubGhz";
    case Screen::Rf: return "Rf";
    case Screen::Apps: return "Apps";
    case Screen::Tempo: return "Tempo";
    case Screen::Level: return "Level";
    case Screen::SoundMeter: return "SoundMeter";
    case Screen::Battery: return "Battery";
    case Screen::Ultrasonic: return "Ultrasonic";
    case Screen::Search: return "Search";
  }
  return "Unknown";
}

const char* resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "POWERON";
    case ESP_RST_EXT: return "EXT";
    case ESP_RST_SW: return "SW";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_SDIO: return "SDIO";
    default: return "UNKNOWN";
  }
}

bool abnormalReset(esp_reset_reason_t reason) {
  return reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT ||
         reason == ESP_RST_WDT || reason == ESP_RST_BROWNOUT;
}

void writeLine(const char* text, size_t length) {
  Serial.write(reinterpret_cast<const uint8_t*>(text), length);
  bytesSent += length;
}

void sendInfo() {
  char line[160];
  const int n = std::snprintf(
      line, sizeof(line),
      "@@INFO {\"w\":%d,\"h\":%d,\"mirror\":%s,\"shadow\":%s,\"fw\":\"Cardputer OS v0.3 " CPOS_MIRROR_VARIANT "\"}\n",
      M5Cardputer.Display.width(), M5Cardputer.Display.height(), mirrorEnabled ? "true" : "false",
      (mirrorPanel && mirrorPanel->shadowActive()) ? "true" : "false");
  writeLine(line, static_cast<size_t>(n));
}

void sendBoot() {
  char line[sizeof(bootJson) + 16];
  const int n = std::snprintf(line, sizeof(line), "@@BOOT %s\n", bootJson);
  writeLine(line, static_cast<size_t>(n));
}

void sendEvent(const char* type, const char* data) {
  if (!hostActive) return;
  char line[96];
  const int n = std::snprintf(line, sizeof(line), "@@EV %s %s\n", type, data);
  writeLine(line, static_cast<size_t>(n));
}

uint32_t hashRow(const uint8_t* row, size_t length) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < length; ++i) {
    hash ^= row[i];
    hash *= 16777619u;
  }
  return hash;
}

// Codifica uma linha de pixeis (bytes RGB565 tal como estao no sprite,
// byte alto primeiro) como pares [repeticoes 1..255][alto][baixo]. Devolve
// 0 se o resultado nao couber, para se enviar a linha em bruto.
// Com RGB332 (bpp = 1) cada repeticao ocupa [repeticoes][pixel] (2 bytes).
size_t encodeRle(const uint8_t* row, size_t pixels, uint8_t* out, size_t capacity, size_t bpp) {
  size_t used = 0;
  size_t i = 0;
  while (i < pixels) {
    size_t run = 1;
    while (i + run < pixels && run < 255 &&
           std::memcmp(row + i * bpp, row + (i + run) * bpp, bpp) == 0) {
      ++run;
    }
    if (used + 1 + bpp > capacity) return 0;
    out[used++] = static_cast<uint8_t>(run);
    for (size_t k = 0; k < bpp; ++k) out[used++] = row[i * bpp + k];
    i += run;
  }
  return used;
}

void sendFrame(bool full) {
  if (!mirrorPanel || !mirrorPanel->shadowActive()) return;
  const int width = shadowCanvas.width();
  const int height = shadowCanvas.height();
  const size_t rowBytes = static_cast<size_t>(width) * SHADOW_BYTES_PER_PIXEL;
  const uint8_t* pixels = static_cast<const uint8_t*>(shadowCanvas.getBuffer());
  if (!pixels || !rowHashes) return;

  // Primeiro decide que linhas mudaram, para o cabecalho dizer quantas vem.
  int changed = 0;
  static bool rowChanged[240];
  for (int y = 0; y < height && y < 240; ++y) {
    const uint32_t hash = hashRow(pixels + y * rowBytes, rowBytes);
    rowChanged[y] = full || hash != rowHashes[y];
    rowHashes[y] = hash;
    if (rowChanged[y]) ++changed;
  }
  if (changed == 0) return;

  ++frameSeq;
  char line[64];
  // Ultimo campo: formato dos pixeis. 332 = RGB332 (1 byte); sem campo = RGB565 (2 bytes).
  int n = std::snprintf(line, sizeof(line), "@@FB %lu %d %d %d 332\n",
                        static_cast<unsigned long>(frameSeq), width, height, changed);
  writeLine(line, static_cast<size_t>(n));

  static uint8_t encoded[480];
  static char rowLine[700];
  for (int y = 0; y < height && y < 240; ++y) {
    if (!rowChanged[y]) continue;
    const uint8_t* row = pixels + y * rowBytes;
    size_t encodedLength = encodeRle(row, width, encoded, rowBytes, SHADOW_BYTES_PER_PIXEL);
    const bool rle = encodedLength > 0 && encodedLength < rowBytes;
    const uint8_t* source = rle ? encoded : row;
    if (!rle) encodedLength = rowBytes;
    int prefix = std::snprintf(rowLine, sizeof(rowLine), "@@FR %lu %d %c ",
                               static_cast<unsigned long>(frameSeq), y, rle ? 'R' : 'P');
    size_t written = 0;
    if (mbedtls_base64_encode(reinterpret_cast<unsigned char*>(rowLine + prefix),
                              sizeof(rowLine) - prefix - 2, &written, source,
                              encodedLength) != 0) {
      continue;
    }
    size_t total = prefix + written;
    rowLine[total++] = '\n';
    writeLine(rowLine, total);
  }
  n = std::snprintf(line, sizeof(line), "@@FE %lu\n", static_cast<unsigned long>(frameSeq));
  writeLine(line, static_cast<size_t>(n));
  ++framesSent;
}

void sendHeartbeat(uint32_t now) {
  const uint32_t loopAvg = loopCount ? loopSumMs / loopCount : 0;
  char line[256];
  const int n = std::snprintf(
      line, sizeof(line),
      "@@HB {\"up\":%lu,\"heap\":%lu,\"minHeap\":%lu,\"maxBlock\":%lu,\"screen\":\"%s\","
      "\"loopMax\":%lu,\"loopAvg\":%lu,\"frames\":%lu,\"bytes\":%lu,\"sw\":%lu,\"mirror\":%s}\n",
      static_cast<unsigned long>(now), static_cast<unsigned long>(ESP.getFreeHeap()),
      static_cast<unsigned long>(ESP.getMinFreeHeap()),
      static_cast<unsigned long>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)),
      screenName(currentScreen()), static_cast<unsigned long>(loopMaxMs),
      static_cast<unsigned long>(loopAvg), static_cast<unsigned long>(framesSent),
      static_cast<unsigned long>(bytesSent), static_cast<unsigned long>(shadowWrites),
      mirrorEnabled ? "true" : "false");
  writeLine(line, static_cast<size_t>(n));
  loopMaxMs = 0;
  loopSumMs = 0;
  loopCount = 0;
}

void rememberKey(const char* key) {
  std::snprintf(bootRecord.lastKey, sizeof(bootRecord.lastKey), "%s", key);
}

void injectKey(const Keyboard_Class::KeysState& keys) {
  processKeys(keys, true);
  processKeys(Keyboard_Class::KeysState(), false);
}

// Contorno para o HWCDC do arduino-esp32 2.0.x: se a flag interna
// "connected" ficar a false (por exemplo apos a USB voltar a enumerar),
// write() deixa de reativar a interrupcao de envio, e so essa interrupcao a
// volta a pôr a true: o envio pela USB fica morto para sempre. Reativa-la
// periodicamente com a USB ligada desbloqueia-o.
void kickUsbTx() {
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  if (HWCDC::isPlugged()) usb_serial_jtag_ll_ena_intr_mask(USB_SERIAL_JTAG_INTR_SERIAL_IN_EMPTY);
#endif
}

// Diagnostico do microSD (@@SDDIAG): mede o nivel da linha MISO com o
// barramento livre e tenta montar o cartao a varias frequencias. Serve para
// distinguir "MISO preso" (curto/contencao/cartao mal inserido) de um cartao
// que so falha a velocidades altas (integridade do sinal).
void runSdDiagnostics() {
  Serial.println("[I] sd-diag: inicio");
  SD.end();
  SdBus::bus().end();
  // Repor o pino desliga-o de qualquer periferico (SPI, I2S, LCD...) que o
  // tenha reclamado: se mesmo assim ler 0, quem puxa a linha esta fora do chip.
  gpio_reset_pin(static_cast<gpio_num_t>(BoardPins::SD_MISO));
  delay(2);
  Serial.printf("[I] sd-diag: GPIO%d apos gpio_reset_pin (pull-up) = %d\n",
                BoardPins::SD_MISO,
                gpio_get_level(static_cast<gpio_num_t>(BoardPins::SD_MISO)));
  pinMode(BoardPins::SD_CS, OUTPUT);
  digitalWrite(BoardPins::SD_CS, HIGH);
  pinMode(BoardPins::SD_SCK, OUTPUT);
  digitalWrite(BoardPins::SD_SCK, LOW);
  pinMode(BoardPins::SD_MOSI, OUTPUT);
  digitalWrite(BoardPins::SD_MOSI, HIGH);
  pinMode(BoardPins::SD_MISO, INPUT_PULLUP);
  delay(2);
  const int idlePullUp = digitalRead(BoardPins::SD_MISO);
  pinMode(BoardPins::SD_MISO, INPUT_PULLDOWN);
  delay(2);
  const int idlePullDown = digitalRead(BoardPins::SD_MISO);
  pinMode(BoardPins::SD_MISO, INPUT_PULLUP);
  // 80 ciclos de relogio com CS em alto (sequencia de arranque do cartao),
  // depois CS em baixo e mais 16 bytes a ler o MISO: um cartao vivo deixa
  // a linha em 1 (0xFF) enquanto nao tem nada para enviar.
  for (int i = 0; i < 80; ++i) {
    digitalWrite(BoardPins::SD_SCK, HIGH);
    delayMicroseconds(5);
    digitalWrite(BoardPins::SD_SCK, LOW);
    delayMicroseconds(5);
  }
  digitalWrite(BoardPins::SD_CS, LOW);
  int ones = 0;
  for (int i = 0; i < 128; ++i) {
    digitalWrite(BoardPins::SD_SCK, HIGH);
    delayMicroseconds(5);
    ones += digitalRead(BoardPins::SD_MISO);
    digitalWrite(BoardPins::SD_SCK, LOW);
    delayMicroseconds(5);
  }
  digitalWrite(BoardPins::SD_CS, HIGH);
  Serial.printf("[I] sd-diag: MISO livre pull-up=%d pull-down=%d; com CS=0: %d/128 bits a 1\n",
                idlePullUp, idlePullDown, ones);
  // O veredicto usa a leitura com CS ativo: um cartao saudavel responde 0xFF
  // (tudo a 1). Com CS inativo, alguns cartoes continuam a conduzir o MISO,
  // por isso essa leitura e so informativa. Tudo a 0 com CS ativo = cartao
  // bloqueado (DAT0 "ocupado"), mal inserido ou curto na linha.
  if (ones == 0) {
    Serial.println("[E] sd-diag: cartao nao responde (MISO sempre 0 com CS ativo): "
                   "desligue o aparelho no interruptor e reinsira o cartao");
  } else if (ones < 128) {
    Serial.println("[W] sd-diag: resposta irregular no MISO (contactos ou sinal fraco)");
  } else {
    Serial.println("[I] sd-diag: cartao responde (0xFF com CS ativo)");
  }
  SdBus::begin();
  // A reserva do Wi-Fi ocupa o maior bloco contiguo: sem a libertar, a montagem
  // falha com 0x101 (sem memoria) mesmo com o cartao bom (ver SdBus::mount).
  MemoryManager::releaseReserveForWifi();
  static const uint32_t frequencies[] = {400000, 1000000, 4000000, 10000000, 20000000, 25000000};
  for (uint32_t frequency : frequencies) {
    const bool mounted = SD.begin(BoardPins::SD_CS, SdBus::bus(), frequency);
    const uint8_t type = mounted ? SD.cardType() : CARD_NONE;
    if (mounted && type != CARD_NONE) {
      Serial.printf("[I] sd-diag: %lu Hz -> montado, tipo %u, %llu MB, livre %llu MB\n",
                    static_cast<unsigned long>(frequency), static_cast<unsigned>(type),
                    SD.cardSize() / (1024ULL * 1024ULL),
                    (SD.totalBytes() - SD.usedBytes()) / (1024ULL * 1024ULL));
    } else {
      Serial.printf("[E] sd-diag: %lu Hz -> falhou (montado=%d tipo=%u)\n",
                    static_cast<unsigned long>(frequency), mounted ? 1 : 0,
                    static_cast<unsigned>(type));
    }
    SD.end();
    delay(20);
  }
  // O diagnostico deixa o cartao desmontado: repor a reserva e voltar a montar,
  // para o resto da app (Biblioteca, mapa offline, mensagens) continuar a ler o SD.
  MemoryManager::reserveForWifi();
  const bool back = SdBus::mount(true);
  Serial.printf("[I] sd-diag: montagem normal depois do diagnostico -> %s\n", back ? "ok" : "falhou");
  Serial.println("[I] sd-diag: fim");
}

// O espelho copia o ecra para um sprite de ~65 KB na memoria interna (o
// aparelho nao tem PSRAM). So existe enquanto ha uma sessao com o PC: cria-se
// ao iniciar a sessao e liberta-se ao terminar, para o firmware voltar a ter
// a memoria normal.
lgfx::Panel_Device* realPanel = nullptr;

bool installMirror() {
  if (mirrorPanel) return true;
  auto& display = M5Cardputer.Display;
  const int width = display.width();
  const int height = display.height();
  cpos_mirror_stage = 1;
  shadowCanvas.setPsram(false);
  shadowCanvas.setColorDepth(8);  // RGB332: ver SHADOW_BYTES_PER_PIXEL
  if (!shadowCanvas.createSprite(width, height)) {
    Serial.printf("[E] espelho: sem memoria para a copia do ecra (%dx%d)\n", width, height);
    return false;
  }
  rowHashes = static_cast<uint32_t*>(calloc(height, sizeof(uint32_t)));
  if (!rowHashes) {
    Serial.println("[E] espelho: sem memoria para as linhas");
    shadowCanvas.deleteSprite();
    return false;
  }
  cpos_mirror_stage = 2;
  realPanel = display.getPanel();
  mirrorPanel = new MirrorPanel(realPanel, shadowCanvas.memoryPanel(), width, height);
  display.setPanel(mirrorPanel);
  cpos_mirror_stage = 3;
  // Reaplica a rotacao para o LGFXBase recalcular o recorte com o painel novo.
  display.setRotation(display.getRotation());
  forceFullFrame = true;
  // A copia nasce preta e o ecra so se redesenha quando algo muda: redesenha o menu
  // (mesmo conteudo no LCD) para o espelho receber a imagem atual.
  if (currentScreen() == Screen::Menu) CardputerOS::Launcher::drawMenu();
  Serial.printf("[I] espelho: ativo %dx%d, heap livre %lu\n", width, height,
                static_cast<unsigned long>(ESP.getFreeHeap()));
  return true;
}

void removeMirror() {
  if (!mirrorPanel) return;
  auto& display = M5Cardputer.Display;
  display.setPanel(realPanel);
  display.setRotation(display.getRotation());
  delete mirrorPanel;
  mirrorPanel = nullptr;
  shadowCanvas.deleteSprite();
  free(rowHashes);
  rowHashes = nullptr;
  Serial.printf("[I] espelho: parado, heap livre %lu\n",
                static_cast<unsigned long>(ESP.getFreeHeap()));
}

// Transferencia de ficheiros para o microSD (so no ambiente de depuracao).
// Protocolo por linhas (limite de 96 caracteres por comando):
//   @@SDMKDIR /pasta            cria uma pasta
//   @@SDPUT /caminho tamanho    abre (recria) o ficheiro
//   @@SDDATA <base64 de <=60 B> escreve um bloco; confirma com @@SDACK <bytes>
//                               a cada 8 blocos
//   @@SDEND <sha256 hex>        fecha e verifica; responde @@SDOK <bytes> ou @@SDERR
bool sameHexIgnoreCase(const char* a, const char* b) {
  for (; *a && *b; ++a, ++b) {
    if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
      return false;
  }
  return *a == *b;
}

// Epoca da transferencia: cada @@SDRESET incrementa-a e todas as respostas
// levam-na. O PC ignora respostas de outra epoca (restos de execucoes antigas).
uint32_t sdUpEpoch = 0;
bool sdUpOpen = false;
File sdUp;
size_t sdUpExpected = 0;
size_t sdUpWritten = 0;
uint32_t sdUpBlocks = 0;
mbedtls_sha256_context sdUpSha;

// Upload de depuracao: desmonta antes de montar. Com o cartao "vivo" de uma montagem
// anterior, o mkdir falhava com "File system is not mounted" (vfs_api.cpp).
bool sdUpMontar() {
  SD.end();
  return SdBus::mount(true);
}

void sdUpAbort(const char* why) {
  if (sdUpOpen) {
    sdUp.close();
    sdUpOpen = false;
    mbedtls_sha256_free(&sdUpSha);
  }
  Serial.printf("@@SDERR %lu %s\n", static_cast<unsigned long>(sdUpEpoch), why);
}

// Devolve false se o comando nao for da transferencia.
bool handleSdPut(const char* command) {
  if (std::strcmp(command, "@@SDRESET") == 0) {
    if (sdUpOpen) {
      sdUp.close();
      sdUpOpen = false;
      mbedtls_sha256_free(&sdUpSha);
    }
    // Nova epoca e receção esvaziada: restos de comandos antigos desaparecem.
    ++sdUpEpoch;
    while (Serial.available() > 0) Serial.read();
    commandLength = 0;
    Serial.printf("@@SDOK %lu reset\n", static_cast<unsigned long>(sdUpEpoch));
    return true;
  }
  if (std::strncmp(command, "@@SDMKDIR ", 10) == 0) {
    const char* path = command + 10;
    if (path[0] != '/' || std::strstr(path, "..") || !sdUpMontar()) {
      sdUpAbort("mkdir: caminho invalido ou sem SD");
    } else if (!SD.exists(path) && !SD.mkdir(path)) {
      sdUpAbort("mkdir falhou");
    } else {
      Serial.printf("@@SDOK %lu mkdir %s\n", static_cast<unsigned long>(sdUpEpoch), path);
    }
    return true;
  }
  if (std::strncmp(command, "@@SDPUT ", 8) == 0) {
    const char* args = command + 8;
    const char* space = std::strrchr(args, ' ');
    if (!space || space == args || space - args >= 80) {
      sdUpAbort("uso: @@SDPUT /caminho tamanho");
      return true;
    }
    char path[80];
    std::memcpy(path, args, space - args);
    path[space - args] = '\0';
    if (path[0] != '/' || std::strstr(path, "..")) {
      sdUpAbort("caminho invalido");
      return true;
    }
    if (sdUpOpen) sdUpAbort("transferencia anterior cancelada");
    if (!sdUpMontar()) {
      sdUpAbort("sem microSD");
      return true;
    }
    if (SD.exists(path)) SD.remove(path);
    sdUp = SD.open(path, FILE_WRITE);
    if (!sdUp) {
      sdUpAbort("nao foi possivel criar o ficheiro");
      return true;
    }
    sdUpExpected = std::strtoul(space + 1, nullptr, 10);
    sdUpWritten = 0;
    sdUpBlocks = 0;
    mbedtls_sha256_init(&sdUpSha);
    mbedtls_sha256_starts_ret(&sdUpSha, 0);
    sdUpOpen = true;
    Serial.printf("@@SDOK %lu aberto %s %u\n", static_cast<unsigned long>(sdUpEpoch), path,
                  static_cast<unsigned>(sdUpExpected));
    return true;
  }
  if (std::strncmp(command, "@@SDDATA ", 9) == 0) {
    if (!sdUpOpen) {
      sdUpAbort("nenhum ficheiro aberto");
      return true;
    }
    unsigned char block[60];
    size_t length = 0;
    const char* text = command + 9;
    if (mbedtls_base64_decode(block, sizeof(block), &length,
                              reinterpret_cast<const unsigned char*>(text),
                              std::strlen(text)) != 0 ||
        sdUpWritten + length > sdUpExpected) {
      sdUpAbort("bloco invalido ou acima do tamanho");
      return true;
    }
    if (sdUp.write(block, length) != length) {
      sdUpAbort("erro de escrita no microSD");
      return true;
    }
    mbedtls_sha256_update_ret(&sdUpSha, block, length);
    sdUpWritten += length;
    // Confirmacao por bloco: o PC so envia o seguinte depois de @@SDACK.
    ++sdUpBlocks;
    Serial.printf("@@SDACK %lu %u\n", static_cast<unsigned long>(sdUpEpoch),
                  static_cast<unsigned>(sdUpWritten));
    return true;
  }
  if (std::strncmp(command, "@@SDEND ", 8) == 0) {
    if (!sdUpOpen) {
      sdUpAbort("nenhum ficheiro aberto");
      return true;
    }
    unsigned char digest[32];
    mbedtls_sha256_finish_ret(&sdUpSha, digest);
    mbedtls_sha256_free(&sdUpSha);
    sdUp.close();
    sdUpOpen = false;
    char hex[65];
    for (int i = 0; i < 32; ++i) std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
    if (sdUpWritten != sdUpExpected) {
      Serial.printf("@@SDERR %lu tamanho %u de %u\n", static_cast<unsigned long>(sdUpEpoch),
                    static_cast<unsigned>(sdUpWritten), static_cast<unsigned>(sdUpExpected));
    } else if (!sameHexIgnoreCase(command + 8, hex)) {
      Serial.printf("@@SDERR %lu sha256 nao coincide\n", static_cast<unsigned long>(sdUpEpoch));
    } else {
      Serial.printf("@@SDOK %lu %u\n", static_cast<unsigned long>(sdUpEpoch),
                    static_cast<unsigned>(sdUpWritten));
    }
    return true;
  }
  return false;
}

void handleCommand(const char* command) {
  ++cpos_commands;
  lastHostMs = millis();
  if (handleSdPut(command)) return;
  const bool wasActive = hostActive;
  const bool enableMirror = std::strcmp(command, "@@MIRROR 1") == 0;
  const bool disableMirror = std::strcmp(command, "@@MIRROR 0") == 0;
  const bool closeSession = std::strcmp(command, "@@BYE") == 0;
  hostActive = true;
  bool bleActive = false;
#ifdef CARDPUTER_BLE_SCANNER
  bleActive = currentScreen() == Screen::BleScanner && BleScanner::radioActive();
#endif
  if (enableMirror && !bleActive) mirrorEnabled = true;
  else if (enableMirror) Serial.println("[W] espelho: indisponivel durante BLE");
  else if (disableMirror) mirrorEnabled = false;
  if ((!wasActive || enableMirror) && mirrorEnabled && !closeSession) installMirror();
  if (std::strcmp(command, "@@HELLO") == 0) {
    sendBoot();
    sendInfo();
    forceFullFrame = true;
  } else if (std::strcmp(command, "@@PING") == 0) {
    // Sessao iniciada por um PING (o HELLO pode ter chegado durante o
    // arranque, antes de o Serial existir): envia tambem BOOT e INFO.
    if (!wasActive) {
      sendBoot();
      sendInfo();
      forceFullFrame = true;
    }
  } else if (std::strcmp(command, "@@BYE") == 0) {
    hostActive = false;
    removeMirror();
  } else if (std::strcmp(command, "@@MIRROR 1") == 0) {
    forceFullFrame = true;
    sendInfo();
  } else if (std::strcmp(command, "@@MIRROR 0") == 0) {
    mirrorEnabled = false;
    removeMirror();
    sendInfo();
  } else if (std::strcmp(command, "@@FRAME") == 0) {
    forceFullFrame = true;
  } else if (std::strcmp(command, "@@PROC") == 0) {
    // Micro-kernel (fase 1): bytes por processo, pico e orcamento.
    for (uint8_t index = 0; index < static_cast<uint8_t>(MicroKernel::Proc::Count); ++index) {
      const MicroKernel::Proc process = static_cast<MicroKernel::Proc>(index);
      const MicroKernel::Usage usage = MicroKernel::usage(process);
      Serial.printf("@@PROC %s bytes=%u pico=%u orcamento=%u blocos=%u\n",
                    MicroKernel::name(process), static_cast<unsigned>(usage.bytes),
                    static_cast<unsigned>(usage.peak), static_cast<unsigned>(usage.budget),
                    static_cast<unsigned>(usage.blocks));
    }
  } else if (std::strcmp(command, "@@MEM") == 0) {
    // Fase 1 do micro-kernel: memoria por leitura, sem alterar comportamento.
    // frag = fracao do heap livre que nao esta num bloco contiguo.
    const MemoryManager::Stats stats = MemoryManager::stats();
    const uint32_t minimum = ESP.getMinFreeHeap();
    const uint32_t frag = stats.freeHeap
                              ? (stats.freeHeap - stats.largestBlock) * 100u / stats.freeHeap
                              : 0u;
    Serial.printf("@@MEM heap=%u maior=%u minimo=%u frag=%u%% wifi=%d up=%lu\n", stats.freeHeap,
                  stats.largestBlock, minimum, frag, stats.wifiOn ? 1 : 0,
                  static_cast<unsigned long>(millis()));
  } else if (std::strcmp(command, "@@SDDIAG") == 0) {
    runSdDiagnostics();
  } else if (std::strcmp(command, "@@REBOOT") == 0) {
    // Reinicio por software: arranca sempre a aplicacao. Um reinicio por
    // RTS na porta USB deixa o Cardputer ADV no modo de gravacao.
    Serial.println("[I] espelho: reinicio pedido pelo PC");
    Serial.flush();
    delay(50);
    ESP.restart();
  } else if (std::strncmp(command, "@@KEY ", 6) == 0 && command[6] != '\0') {
    Keyboard_Class::KeysState keys;
    keys.word.push_back(command[6]);
    const char text[2] = {command[6], '\0'};
    rememberKey(text);
    sendEvent("remote-key", text);
    injectKey(keys);
  } else if (std::strncmp(command, "@@SPECIAL ", 10) == 0) {
    const char* name = command + 10;
    Keyboard_Class::KeysState keys;
    if (std::strcmp(name, "ENTER") == 0) keys.enter = true;
    else if (std::strcmp(name, "DEL") == 0) keys.del = true;
    else if (std::strcmp(name, "TAB") == 0) keys.tab = true;
    else if (std::strcmp(name, "FN_DEL") == 0) { keys.fn = true; keys.del = true; }
    else if (std::strcmp(name, "UP") == 0) keys.word.push_back(';');
    else if (std::strcmp(name, "DOWN") == 0) keys.word.push_back('.');
    else if (std::strcmp(name, "LEFT") == 0) keys.word.push_back(',');
    else if (std::strcmp(name, "RIGHT") == 0) keys.word.push_back('/');
    else {
      sendEvent("error", "tecla especial desconhecida");
      return;
    }
    rememberKey(name);
    sendEvent("remote-key", name);
    injectKey(keys);
  } else {
    sendEvent("error", "comando desconhecido");
  }
}

void readCommands() {
  while (Serial.available() > 0) {
    const int c = Serial.read();
    if (c < 0) break;
    if (c == '\r') continue;
    if (c == '\n') {
      commandLine[commandLength] = '\0';
      if (commandLength >= 2 && commandLine[0] == '@' && commandLine[1] == '@') {
        handleCommand(commandLine);
      }
      commandLength = 0;
      continue;
    }
    if (commandLength + 1 < sizeof(commandLine)) commandLine[commandLength++] = static_cast<char>(c);
  }
}

}  // namespace

void begin() {
  const esp_reset_reason_t reason = esp_reset_reason();
  const bool recordValid = bootRecord.magic == BOOT_MAGIC;
  const char* previousScreen =
      recordValid ? screenName(static_cast<Screen>(bootRecord.screen)) : "";
  char previousKey[sizeof(bootRecord.lastKey) + 1] = "";
  if (recordValid) {
    std::memcpy(previousKey, bootRecord.lastKey, sizeof(bootRecord.lastKey));
    previousKey[sizeof(bootRecord.lastKey)] = '\0';
    for (char& c : previousKey) {
      if (c == '"' || c == '\\' || (c != '\0' && static_cast<unsigned char>(c) < 0x20)) c = '?';
    }
  }
  std::snprintf(bootJson, sizeof(bootJson),
                "{\"reason\":\"%s\",\"abnormal\":%s,\"prevScreen\":\"%s\",\"prevKey\":\"%s\","
                "\"heap\":%lu}",
                resetReasonName(reason), abnormalReset(reason) ? "true" : "false", previousScreen,
                previousKey, static_cast<unsigned long>(ESP.getFreeHeap()));
  bootRecord.magic = BOOT_MAGIC;
  bootRecord.screen = static_cast<uint8_t>(Screen::Menu);
  bootRecord.lastKey[0] = '\0';
  cpos_commands = 0;
  cpos_mirror_stage = 0x100;
  sendBoot();
  cpos_mirror_stage = 0x101;
  if (abnormalReset(reason)) {
    Serial.printf("[E] boot: reinicio anormal (%s) no ecra %s\n", resetReasonName(reason),
                  previousScreen[0] ? previousScreen : "?");
  }

  // O espelho NAO se cria no arranque: ocupa ~65 KB da heap. Cria-se quando a
  // ponte se liga (@@HELLO/@@MIRROR 1, ver handleHostCommand) e remove-se ao sair.
}

void pauseForWifi() {
  mirrorEnabled = false;
  removeMirror();
  Serial.println("[I] espelho: pausado para Wi-Fi CSI");
  if (hostActive) sendInfo();
}

void pauseForBle() {
  mirrorEnabled = false;
  removeMirror();
  Serial.println("[I] espelho: pausado para BLE");
  if (hostActive) sendInfo();
}

void pauseForTempo() {
  mirrorEnabled = false;
  removeMirror();
  Serial.println("[I] espelho: pausado para Tempo");
  if (hostActive) sendInfo();
}

void notifyKeys(const Keyboard_Class::KeysState& keys, bool pressed) {
  if (!pressed) return;
  char text[sizeof(bootRecord.lastKey)];
  if (keys.enter) std::snprintf(text, sizeof(text), "ENTER");
  else if (keys.del) std::snprintf(text, sizeof(text), keys.fn ? "FN_DEL" : "DEL");
  else if (!keys.word.empty()) {
    // Letras e digitos podem fazer parte de um SSID, palavra-passe ou
    // pesquisa: nunca vao para o registo (fica "*"). As teclas de
    // navegacao (; . , /) e outros simbolos continuam visiveis.
    const char c = keys.word.front();
    const bool secret = std::isalnum(static_cast<unsigned char>(c)) != 0;
    std::snprintf(text, sizeof(text), "%c", secret ? '*' : c);
  }
  else return;
  rememberKey(text);
  sendEvent("key", text);
}

void update() {
  const uint32_t now = millis();
  if (lastLoopMs != 0) {
    const uint32_t loopMs = now - lastLoopMs;
    if (loopMs > loopMaxMs) loopMaxMs = loopMs;
    loopSumMs += loopMs;
    ++loopCount;
    if (loopMs > 1000 && hostActive) {
      Serial.printf("[W] ciclo: interface bloqueada %lu ms no ecra %s\n",
                    static_cast<unsigned long>(loopMs), screenName(currentScreen()));
    }
  }
  lastLoopMs = now;

  cpos_mirror_stage = 10;
  static uint32_t lastKickMs = 0;
  if (now - lastKickMs >= 200) {
    lastKickMs = now;
    kickUsbTx();
  }
  readCommands();
  cpos_mirror_stage = 11;
  // Os comandos podem atualizar lastHostMs depois da amostra inicial de now.
  if (hostActive && millis() - lastHostMs > SESSION_TIMEOUT_MS) {
    hostActive = false;
    removeMirror();
  }

  const Screen screen = currentScreen();
  if (screen != lastScreen) {
    lastScreen = screen;
    bootRecord.screen = static_cast<uint8_t>(screen);
    sendEvent("screen", screenName(screen));
  }

  if (!hostActive) return;
  if (now - lastHeartbeatMs >= HEARTBEAT_INTERVAL_MS) {
    lastHeartbeatMs = now;
    sendHeartbeat(now);
  }
  if (mirrorEnabled && mirrorPanel && now - lastFrameMs >= FRAME_INTERVAL_MS) {
    const bool dirty = mirrorPanel->takeDirty();
    if (dirty || forceFullFrame) {
      lastFrameMs = now;
      cpos_mirror_stage = 12;
      sendFrame(forceFullFrame);
      cpos_mirror_stage = 13;
      forceFullFrame = false;
    }
  }
}

}  // namespace DebugMirror
}  // namespace CardputerOS

#endif  // CARDPUTER_DEBUG_MIRROR
