#include "SensorApps.h"
#include "DebugLog.h"
#include "AppTask.h"
#include "SensorMath.h"
#include "Sound.h"
#include "Ui.h"
#include <M5Cardputer.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#if CPOS_SENSOR_HW
#include <Preferences.h>
#endif

namespace CardputerOS {
namespace SensorApps {
using namespace Ui;
using namespace SensorMath;
namespace {

Screen active = Screen::Menu;
uint32_t lastDraw = 0;

// ---------------------------------------------------------------- Nivel
constexpr int LEVEL_CX = 52;
constexpr int LEVEL_CY = 66;
constexpr int LEVEL_R = 44;
constexpr float LEVEL_PX_PER_DEG = 3.0f;
float zeroX = 0;
float zeroY = 0;
float peakG = 0;
Tilt lastTilt = {0, 0};
float lastG = 0;
bool imuOk = false;

void loadZero() {
#if CPOS_SENSOR_HW
  Preferences preferences;
  if (preferences.begin("cpos", true)) {
    zeroX = static_cast<int32_t>(preferences.getUInt("nivel_zx", 0)) / 100.0f;
    zeroY = static_cast<int32_t>(preferences.getUInt("nivel_zy", 0)) / 100.0f;
    preferences.end();
  }
#endif
}
void saveZero() {
#if CPOS_SENSOR_HW
  Preferences preferences;
  if (preferences.begin("cpos", false)) {
    preferences.putUInt("nivel_zx", static_cast<uint32_t>(static_cast<int32_t>(zeroX * 100)));
    preferences.putUInt("nivel_zy", static_cast<uint32_t>(static_cast<int32_t>(zeroY * 100)));
    preferences.end();
  }
#endif
}

bool readAccel(float* ax, float* ay, float* az) {
  if (!M5.Imu.isEnabled()) return false;
  if ((M5.Imu.update() & m5::IMU_Class::sensor_mask_accel) == 0) return false;
  const auto& data = M5.Imu.getImuData();
  *ax = data.accel.value[0];
  *ay = data.accel.value[1];
  *az = data.accel.value[2];
  return std::isfinite(*ax) && std::isfinite(*ay) && std::isfinite(*az);
}

void drawLevel() {
  auto& d = M5Cardputer.Display;
  d.fillRect(0, 19, d.width(), 97, UI_BACKGROUND);
  if (!imuOk) {
    d.setTextColor(UI_NEGATIVE, UI_BACKGROUND);
    d.setCursor(8, 40);
    d.print("IMU indisponivel.");
    d.setTextColor(UI_TEXT, UI_BACKGROUND);
    d.setCursor(8, 56);
    d.print("Reinicie o Cardputer.");
    return;
  }
  const Tilt t = {lastTilt.x - zeroX, lastTilt.y - zeroY};
  const bool level = isLevel(t);
  const uint16_t ring = level ? UI_POSITIVE : UI_ACCENT;
  d.drawCircle(LEVEL_CX, LEVEL_CY, LEVEL_R, ring);
  d.drawCircle(LEVEL_CX, LEVEL_CY, 7, UI_SUBTEXT);
  d.drawLine(LEVEL_CX - LEVEL_R, LEVEL_CY, LEVEL_CX + LEVEL_R, LEVEL_CY, UI_TILE);
  d.drawLine(LEVEL_CX, LEVEL_CY - LEVEL_R, LEVEL_CX, LEVEL_CY + LEVEL_R, UI_TILE);
  // A bolha sobe para o lado mais alto, como num nivel de bolha.
  const int bx = LEVEL_CX + bubbleOffset(t.x, LEVEL_PX_PER_DEG, LEVEL_R - 6);
  const int by = LEVEL_CY - bubbleOffset(t.y, LEVEL_PX_PER_DEG, LEVEL_R - 6);
  d.fillRoundRect(bx - 5, by - 5, 11, 11, 5, level ? UI_POSITIVE : UI_TEXT);

  d.setTextColor(UI_TEXT, UI_BACKGROUND);
  d.setCursor(104, 24);
  d.printf("X  %+6.1f graus", t.x);
  d.setCursor(104, 36);
  d.printf("Y  %+6.1f graus", t.y);
  d.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  d.setCursor(104, 52);
  d.printf("Aceleracao %.2f g", lastG);
  d.setCursor(104, 64);
  d.printf("Pico       %.2f g", peakG);
  d.setCursor(104, 76);
  if (zeroX != 0 || zeroY != 0) d.print("Zero calibrado");
  else d.print("Zero de fabrica");
  d.setCursor(104, 96);
  d.setTextColor(level ? UI_POSITIVE : UI_SUBTEXT, UI_BACKGROUND);
  d.setTextSize(2);
  d.print(level ? "NIVELADO" : "inclinado");
  d.setTextSize(1);
  d.setTextColor(UI_TEXT, UI_BACKGROUND);
}

// Tarefa propria do nivel: so ela le o IMU (I2C, sempre dentro do mutex do barramento).
// Publica inclinacao, aceleracao e pico; a UI copia e desenha. Mensagem 1 = pico := aceleracao atual.
struct LevelSnapshot {
  Tilt tilt;
  float g;
  float peak;
  bool ok;
};
constexpr uint8_t LEVEL_CMD_RESET_PEAK = 1;
AppTask::Task levelTask;
AppTask::SharedValue<LevelSnapshot> levelShared;

void levelEntry(AppTask::Task& self, void*) {
  Tilt tilt = {0, 0};
  float g = 0;
  float peak = 0;
  AppTask::Message message;
  while (!self.stopRequested()) {
    while (self.toApp.pop(message, 0)) {
      if (message.kind == LEVEL_CMD_RESET_PEAK) peak = g;
    }
    float ax = 0, ay = 0, az = 0;
    bool ok = false;
    {
      AppTask::BusGuard bus;
      ok = readAccel(&ax, &ay, &az);
    }
    if (ok) {
      tilt = tiltFromAccel(ax, ay, az);
      g = magnitude(ax, ay, az);
      if (g > peak) peak = g;
    }
    levelShared.set(LevelSnapshot{tilt, g, peak, ok});
    AppTask::sleepMs(20);
  }
  self.markDone();
}

void startLevelTask() {
  levelShared.set(LevelSnapshot{{0, 0}, 0, 0, false});
  if (!levelTask.start("nivel-imu", 4096, 1, &levelEntry, nullptr)) {
    CPOS_LOGE("nivel", "tarefa do IMU nao arrancou");
  }
}

void stopLevelTask() {
  if (!levelTask.stop(300)) CPOS_LOGW("nivel", "tarefa do IMU ainda nao terminou (300 ms)");
}

void updateLevel(uint32_t now) {
  // A UI copia o ultimo estado publicado pela tarefa (nao toca no IMU).
  const LevelSnapshot snap = levelShared.get();
  lastTilt = snap.tilt;
  lastG = snap.g;
  peakG = snap.peak;
  imuOk = snap.ok;
  if (now - lastDraw >= 100) {
    lastDraw = now;
    drawLevel();
  }
}

// ------------------------------------------------------------------ Som
constexpr uint32_t MIC_RATE = 16000;
constexpr size_t MIC_BLOCK = 256;  // 16 ms
constexpr int HISTORY = 116;       // colunas de 2 px, 1 a cada 250 ms
int16_t* micBuffers = nullptr;     // 3 blocos, so enquanto a app esta aberta
int micIndex = 0;
int micQueued = 0;
bool micOk = false;
float shown = DBFS_FLOOR;
float peakDb = DBFS_FLOOR;
float slotMax = DBFS_FLOOR;
uint32_t slotStart = 0;
int8_t history[HISTORY];
int historyHead = 0;
#if !CPOS_SENSOR_HW
float testAmplitude = 600;
#endif

void startMic() {
  micBuffers = static_cast<int16_t*>(calloc(3 * MIC_BLOCK, sizeof(int16_t)));
  micIndex = 0;
  micQueued = 0;
#if CPOS_SENSOR_HW
  // Altifalante e microfone partilham o I2S: parar um antes de usar o outro.
  M5Cardputer.Speaker.end();
  micOk = micBuffers && M5Cardputer.Mic.begin();
#else
  micOk = micBuffers != nullptr;
#endif
}
void stopMic() {
#if CPOS_SENSOR_HW
  if (micOk) {
    M5Cardputer.Mic.end();
    Sound::begin();  // devolve o I2S ao altifalante
  }
#endif
  micOk = false;
  free(micBuffers);
  micBuffers = nullptr;
}

// Novo bloco pronto? Devolve-o (ou nullptr).
const int16_t* nextMicBlock() {
  if (!micOk) return nullptr;
#if CPOS_SENSOR_HW
  // Fila de 2 no M5Unified: com 3 blocos em roda, o que foi pedido ha dois
  // pedidos ja esta completo quando se pede o seguinte.
  if (M5Cardputer.Mic.isRecording() >= 2) return nullptr;
  int16_t* next = micBuffers + micIndex * MIC_BLOCK;
  if (!M5Cardputer.Mic.record(next, MIC_BLOCK, MIC_RATE)) return nullptr;
  const int done = (micIndex + 1) % 3;
  micIndex = (micIndex + 1) % 3;
  if (++micQueued < 3) return nullptr;
  return micBuffers + done * MIC_BLOCK;
#else
  // PC: tom sintetico com amplitude ajustavel.
  static uint32_t phase = 0;
  for (size_t i = 0; i < MIC_BLOCK; ++i, ++phase) {
    micBuffers[i] = static_cast<int16_t>(testAmplitude * std::sin(phase * 0.2));
  }
  return micBuffers;
#endif
}

void drawSoundStatic() {
  auto& d = M5Cardputer.Display;
  d.fillRect(0, 19, d.width(), 97, UI_BACKGROUND);
  if (!micOk) {
    d.setTextColor(UI_NEGATIVE, UI_BACKGROUND);
    d.setCursor(8, 40);
    d.print("Microfone indisponivel.");
    d.setTextColor(UI_TEXT, UI_BACKGROUND);
  }
}

int levelToX(float level, int width) {
  // Escala -80..0 dBFS.
  float fraction = (level + 80.0f) / 80.0f;
  if (fraction < 0) fraction = 0;
  if (fraction > 1) fraction = 1;
  return static_cast<int>(fraction * width);
}

void drawSound() {
  if (!micOk) return;
  auto& d = M5Cardputer.Display;
  d.fillRect(0, 19, d.width(), 97, UI_BACKGROUND);
  d.setTextColor(UI_TEXT, UI_BACKGROUND);
  d.setTextSize(2);
  d.setCursor(6, 22);
  d.printf("%4.0f dBFS", shown);
  d.setTextSize(1);
  d.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  d.setCursor(140, 22);
  d.print(soundLabel(shown));
  d.setCursor(140, 32);
  d.printf("pico %.0f", peakDb);
  // Barra: verde, amarelo acima de -20, vermelho acima de -6.
  const int barW = 228;
  const int fill = levelToX(shown, barW);
  d.fillRect(6, 44, barW, 8, UI_TILE);
  const uint16_t color = shown > -6 ? UI_NEGATIVE : (shown > -20 ? 0xFE60 : UI_POSITIVE);
  if (fill > 0) d.fillRect(6, 44, fill, 8, color);
  const int peakX = levelToX(peakDb, barW);
  if (peakX > 0) d.fillRect(6 + peakX - 1, 42, 2, 12, UI_TEXT);
  // Historico (~29 s): coluna por 250 ms, altura pela escala da barra.
  constexpr int top = 58;
  constexpr int height = 52;
  d.drawRect(5, top - 1, HISTORY * 2 + 2, height + 2, UI_TILE);
  for (int i = 0; i < HISTORY; ++i) {
    const int value = history[(historyHead + i) % HISTORY];
    const int h = levelToX(static_cast<float>(value), height);
    if (h > 0) d.fillRect(6 + i * 2, top + height - h, 2, h, UI_ACCENT);
  }
}

// Tarefa propria do microfone: so ela le o microfone (I2S) e calcula os niveis.
// Publica uma copia do estado; a UI so le essa copia e desenha. Mensagem 1 = pico := nivel atual.
struct SoundSnapshot {
  float shown;
  float peakDb;
  int8_t history[HISTORY];
  int historyHead;
};
constexpr uint8_t SOUND_CMD_RESET_PEAK = 1;
AppTask::Task soundTask;
AppTask::SharedValue<SoundSnapshot> soundShared;

void soundEntry(AppTask::Task& self, void*) {
  // Estado local da tarefa (so esta tarefa o escreve).
  float level_shown = DBFS_FLOOR;
  float level_peak = DBFS_FLOOR;
  float slot_max = DBFS_FLOOR;
  uint32_t slot_start = millis();
  int8_t hist[HISTORY];
  for (int i = 0; i < HISTORY; ++i) hist[i] = static_cast<int8_t>(DBFS_FLOOR);
  int head = 0;
  AppTask::Message message;
  while (!self.stopRequested()) {
    while (self.toApp.pop(message, 0)) {
      if (message.kind == SOUND_CMD_RESET_PEAK) level_peak = level_shown;
    }
    // No maximo 4 blocos por volta: assim a tarefa volta sempre a ver o pedido de paragem.
    for (int drained = 0; drained < 4; ++drained) {
      const int16_t* block = nextMicBlock();
      if (!block) break;
      const float level = dbfs(block, MIC_BLOCK);
      // Ataque rapido, descida lenta (como um VU).
      level_shown = level > level_shown ? level : level_shown - 0.6f;
      if (level_shown < level) level_shown = level;
      if (level > level_peak) level_peak = level;
      if (level > slot_max) slot_max = level;
#if !CPOS_SENSOR_HW
      break;
#endif
    }
    const uint32_t now = millis();
    if (now - slot_start >= 250) {
      slot_start = now;
      hist[head] = static_cast<int8_t>(slot_max < -127 ? -127 : slot_max);
      head = (head + 1) % HISTORY;
      slot_max = DBFS_FLOOR;
    }
    SoundSnapshot snap{level_shown, level_peak, {}, head};
    std::memcpy(snap.history, hist, sizeof(hist));
    soundShared.set(snap);
    AppTask::sleepMs(10);
  }
  self.markDone();
}

void startSoundTask() {
  SoundSnapshot initial{DBFS_FLOOR, DBFS_FLOOR, {}, 0};
  for (int i = 0; i < HISTORY; ++i) initial.history[i] = static_cast<int8_t>(DBFS_FLOOR);
  soundShared.set(initial);
  if (!soundTask.start("snd-mic", 4096, 1, &soundEntry, nullptr)) {
    CPOS_LOGE("som", "tarefa do microfone nao arrancou");
  }
}

void stopSoundTask() {
  if (!soundTask.stop(300)) CPOS_LOGW("som", "tarefa do microfone ainda nao terminou (300 ms)");
}

void updateSound(uint32_t now) {
  // A UI copia o estado publicado pela tarefa (nao toca no microfone).
  const SoundSnapshot snap = soundShared.get();
  shown = snap.shown;
  peakDb = snap.peakDb;
  historyHead = snap.historyHead;
  std::memcpy(history, snap.history, sizeof(history));
  if (now - lastDraw >= 120) {
    lastDraw = now;
    drawSound();
  }
}

// -------------------------------------------------------------- Bateria
constexpr int BATTERY_SAMPLES = 120;          // 30 s cada: 1 hora
constexpr uint32_t BATTERY_PERIOD_MS = 30000;
struct BatterySample {
  uint32_t ms;
  uint16_t mv;
  int8_t level;
};
BatterySample batteryHistory[BATTERY_SAMPLES];
int batteryCount = 0;
int batteryHead = 0;  // proxima posicao a escrever
int nowMv = 0;
int nowLevel = -1;

// Tarefa propria da bateria: le a tensao e o nivel (I2C, dentro do mutex do barramento),
// guarda o historico (1 amostra a cada 30 s) e publica uma copia. Arranca na primeira
// abertura da app Bateria e fica a correr (o historico continua entre visitas).
struct BatterySnapshot {
  int mv;
  int level;
  int count;
  int head;
  BatterySample history[BATTERY_SAMPLES];
};
AppTask::Task batteryTask;
AppTask::SharedValue<BatterySnapshot> batteryShared;

void batteryEntry(AppTask::Task& self, void*) {
  BatterySnapshot snap{};
  uint32_t lastSample = 0;
  bool sampledOnce = false;
  while (!self.stopRequested()) {
    int mv = 0;
    int level = -1;
    {
      AppTask::BusGuard bus;
      mv = M5.Power.getBatteryVoltage();
      level = M5.Power.getBatteryLevel();
    }
    snap.mv = mv;
    snap.level = level;
    const uint32_t now = millis();
    if (!sampledOnce || now - lastSample >= BATTERY_PERIOD_MS) {
      sampledOnce = true;
      lastSample = now;
      if (mv > 0 && level >= 0 && level <= 100) {
        snap.history[snap.head] = {now, static_cast<uint16_t>(mv), static_cast<int8_t>(level)};
        snap.head = (snap.head + 1) % BATTERY_SAMPLES;
        if (snap.count < BATTERY_SAMPLES) ++snap.count;
      }
    }
    batteryShared.set(snap);
    // Leitura ao vivo a cada segundo (a UI so mostra valores de 1 em 1 s).
    for (int waited = 0; waited < 1000 && !self.stopRequested(); waited += 50) {
      AppTask::sleepMs(50);
    }
  }
  self.markDone();
}

void startBatteryTask() {
  if (batteryTask.running()) return;
  if (!batteryTask.start("bateria", 3072, 1, &batteryEntry, nullptr)) {
    CPOS_LOGE("bateria", "tarefa da bateria nao arrancou");
  }
}

void syncBattery() {
  // Copia o estado publicado pela tarefa para as variaveis que a UI desenha.
  const BatterySnapshot snap = batteryShared.get();
  nowMv = snap.mv;
  nowLevel = snap.level;
  batteryCount = snap.count;
  batteryHead = snap.head;
  std::memcpy(batteryHistory, snap.history, sizeof(batteryHistory));
}

const BatterySample& batteryAt(int i) {  // 0 = mais antiga
  const int first = (batteryHead - batteryCount + BATTERY_SAMPLES) % BATTERY_SAMPLES;
  return batteryHistory[(first + i) % BATTERY_SAMPLES];
}

void drawBattery() {
  auto& d = M5Cardputer.Display;
  d.fillRect(0, 19, d.width(), 97, UI_BACKGROUND);
  if (nowLevel < 0 || nowMv <= 0) {
    d.setTextColor(UI_NEGATIVE, UI_BACKGROUND);
    d.setCursor(8, 40);
    d.print("Bateria indisponivel.");
    d.setTextColor(UI_TEXT, UI_BACKGROUND);
    return;
  }
  // Icone da bateria com o nivel.
  const uint16_t color = nowLevel <= 15 ? UI_NEGATIVE : (nowLevel <= 35 ? 0xFE60 : UI_POSITIVE);
  d.drawRect(6, 24, 44, 22, UI_TEXT);
  d.fillRect(50, 30, 3, 10, UI_TEXT);
  d.fillRect(8, 26, 40 * nowLevel / 100, 18, color);
  d.setTextColor(UI_TEXT, UI_BACKGROUND);
  d.setTextSize(3);
  d.setCursor(62, 23);
  d.printf("%d%%", nowLevel);
  d.setTextSize(1);
  d.setCursor(150, 24);
  d.printf("%d mV", nowMv);
  d.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  d.setCursor(150, 36);
  float perHour = 0;
  if (batteryCount >= 2 &&
      batteryRate(batteryAt(0).level, batteryAt(0).ms, batteryAt(batteryCount - 1).level,
                  batteryAt(batteryCount - 1).ms, &perHour)) {
    d.printf("%+.0f %%/h", perHour);
    d.setCursor(6, 52);
    const int left = minutesLeft(nowLevel, perHour);
    if (perHour > 0.1f) d.print("A carregar.");
    else if (left >= 0) d.printf("Restam ~%dh%02d a este ritmo.", left / 60, left % 60);
    else d.print("Estavel.");
  } else {
    d.print("ritmo: a medir");
    d.setCursor(6, 52);
    d.print("Ritmo apos 5 min de amostras.");
  }
  // Grafico da tensao (3,3 a 4,2 V) na ultima hora.
  constexpr int top = 64;
  constexpr int height = 46;
  d.drawRect(5, top - 1, BATTERY_SAMPLES + 2, height + 2, UI_TILE);
  for (int i = 0; i < batteryCount; ++i) {
    int mv = batteryAt(i).mv;
    if (mv < 3300) mv = 3300;
    if (mv > 4200) mv = 4200;
    const int h = (mv - 3300) * height / 900;
    d.fillRect(6 + i, top + height - h, 1, h > 0 ? h : 1, UI_ACCENT);
  }
  d.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  d.setCursor(132, 66);
  d.print("4,2 V");
  d.setCursor(132, 102);
  d.print("3,3 V");
  d.setCursor(160, 84);
  d.printf("%d amostras", batteryCount);
  d.setCursor(160, 94);
  d.print("1 a cada 30 s");
  d.setTextColor(UI_TEXT, UI_BACKGROUND);
}

void updateBattery(uint32_t now) {
  syncBattery();
  if (now - lastDraw >= 1000) {
    lastDraw = now;
    drawBattery();
  }
}

// ------------------------------------------------------------ Ultrassom
// Grove Ultrasonic Ranger: um so pino (SIG, fio amarelo) para disparo e
// eco. Na porta Grove do Cardputer ADV o amarelo e o G2 e o vermelho da 5 V.
constexpr int ULTRA_PIN = 2;
constexpr uint32_t ULTRA_PERIOD_MS = 100;
uint32_t lastEdges = 0;  // transicoes do sinal no ultimo disparo (diagnostico)
uint32_t lastCm = 0;
bool lastValid = false;
uint32_t minCm = 0;
uint32_t maxCm = 0;
uint32_t reads = 0;
uint32_t goodReads = 0;
bool inches = false;
bool beep = false;
uint32_t lastBeep = 0;
#if !CPOS_SENSOR_HW
uint32_t testEcho = 0;
bool testEchoSet = false;
#endif

// Auto-verificacao dos pinos do Grove (G1=GPIO1, G2=GPIO2): escreve alto e
// baixo e le de volta, e testa com pull-up e pull-down. Os resultados vao
// para o registo serie (grove), para se ver se cada pino responde.
void groveSelfTest() {
#if CPOS_SENSOR_HW
  const int pins[] = {1, 2};
  for (int pin : pins) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
    delayMicroseconds(50);
    const int high = digitalRead(pin);
    digitalWrite(pin, LOW);
    delayMicroseconds(50);
    const int low = digitalRead(pin);
    pinMode(pin, INPUT_PULLUP);
    delayMicroseconds(50);
    const int up = digitalRead(pin);
    pinMode(pin, INPUT_PULLDOWN);
    delayMicroseconds(50);
    const int down = digitalRead(pin);
    pinMode(pin, INPUT);
    CPOS_LOGI("grove", "GPIO%d: escrita alta->%d baixa->%d | pull-up=%d pull-down=%d",
              pin, high, low, up, down);
  }
#endif
}

uint32_t measureEcho() {
#if CPOS_SENSOR_HW
  pinMode(ULTRA_PIN, OUTPUT);
  digitalWrite(ULTRA_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(ULTRA_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(ULTRA_PIN, LOW);
  pinMode(ULTRA_PIN, INPUT);
  // Le o eco a mao (o mesmo resultado do pulseIn) e conta as transicoes do
  // sinal: se nao houver nenhuma, nao chega nada ao pino (alimentacao ou fio).
  const uint32_t start = micros();
  bool last = digitalRead(ULTRA_PIN);
  uint32_t edges = 0;
  uint32_t riseAt = 0;
  uint32_t width = 0;
  while (micros() - start < ULTRASONIC_TIMEOUT_US) {
    const bool level = digitalRead(ULTRA_PIN);
    if (level != last) {
      ++edges;
      const uint32_t at = micros();
      if (level) riseAt = at;
      else if (riseAt && !width) width = at - riseAt;
      last = level;
    }
  }
  lastEdges = edges;
  return width;
#else
  if (testEchoSet) return testEcho;
  // Emulador: um objeto que se aproxima e afasta (20..220 cm).
  const double cm = 120 + 100 * std::sin(millis() / 2500.0);
  return static_cast<uint32_t>(cm * 58);
#endif
}

void printDistance(uint32_t cm) {
  auto& d = M5Cardputer.Display;
  if (inches) {
    const uint32_t tenths = cm * 1000 / 254;  // decimas de polegada
    d.printf("%lu.%lu pol", static_cast<unsigned long>(tenths / 10),
             static_cast<unsigned long>(tenths % 10));
  } else {
    d.printf("%lu cm", static_cast<unsigned long>(cm));
  }
}

void drawUltrasonic() {
  auto& d = M5Cardputer.Display;
  d.fillRect(0, 19, d.width(), 97, UI_BACKGROUND);
  d.setTextSize(3);
  d.setCursor(8, 24);
  if (lastValid) {
    const uint16_t color = lastCm < 10 ? UI_NEGATIVE : (lastCm < 30 ? 0xFE60 : UI_TEXT);
    d.setTextColor(color, UI_BACKGROUND);
    printDistance(lastCm);
  } else {
    d.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
    d.print(inches ? "--- pol" : "--- cm");
  }
  d.setTextSize(1);
  // Barra 0..350 cm.
  const int barW = 228;
  d.fillRect(6, 52, barW, 8, UI_TILE);
  if (lastValid) {
    const int fill = static_cast<int>(lastCm * barW / ULTRASONIC_MAX_CM);
    d.fillRect(6, 52, fill > barW ? barW : fill, 8, UI_ACCENT);
  }
  d.setTextColor(UI_SUBTEXT, UI_BACKGROUND);
  d.setCursor(6, 66);
  if (goodReads > 0) {
    d.print("min ");
    printDistance(minCm);
    d.print("  max ");
    printDistance(maxCm);
  } else {
    d.print("min --  max --");
  }
  d.setCursor(6, 78);
  d.printf("leituras %lu/%lu   bip %s", static_cast<unsigned long>(goodReads),
           static_cast<unsigned long>(reads), beep ? "ligado" : "desligado");
  d.setCursor(6, 89);
  if (!lastValid) {
    d.setTextColor(UI_NEGATIVE, UI_BACKGROUND);
    d.print("Sem eco: ligue o Ranger na porta Grove");
    d.setCursor(6, 98);
    d.print("ou aponte para algo a 2-350 cm.");
    d.setCursor(6, 107);
    d.printf("diagnostico: %lu transicoes no G2", static_cast<unsigned long>(lastEdges));
  } else {
    d.print("Grove: amarelo=G2 (SIG), vermelho=5V");
    d.setCursor(6, 98);
    d.print("Alcance 2-350 cm, resolucao 1 cm.");
  }
  d.setTextColor(UI_TEXT, UI_BACKGROUND);
}

// Tarefa propria do ultrassom: dispara e mede o eco no G2 (so ela mexe no pino), a cada 100 ms.
// Publica o resultado e as contagens; a UI copia e trata do bip. Mensagem 1 = limpar contagens.
struct UltraSnapshot {
  bool valid;
  uint32_t cm;
  uint32_t minCm;
  uint32_t maxCm;
  uint32_t reads;
  uint32_t goodReads;
  uint32_t edges;
};
constexpr uint8_t ULTRA_CMD_CLEAR = 1;
AppTask::Task ultraTask;
AppTask::SharedValue<UltraSnapshot> ultraShared;

void ultraEntry(AppTask::Task& self, void*) {
  groveSelfTest();
  UltraSnapshot snap{false, 0, 0, 0, 0, 0, 0};
  AppTask::Message message;
  while (!self.stopRequested()) {
    while (self.toApp.pop(message, 0)) {
      if (message.kind == ULTRA_CMD_CLEAR) {
        snap.reads = snap.goodReads = 0;
      }
    }
    const uint32_t started = millis();
    const uint32_t echo = measureEcho();
    ++snap.reads;
    snap.valid = validEcho(echo);
    if (snap.valid) {
      snap.cm = echoToCm(echo);
      if (snap.goodReads == 0 || snap.cm < snap.minCm) snap.minCm = snap.cm;
      if (snap.goodReads == 0 || snap.cm > snap.maxCm) snap.maxCm = snap.cm;
      ++snap.goodReads;
    }
    snap.edges = lastEdges;
    ultraShared.set(snap);
    const uint32_t spent = millis() - started;
    if (spent < ULTRA_PERIOD_MS) AppTask::sleepMs(ULTRA_PERIOD_MS - spent);
  }
  self.markDone();
}

void startUltraTask() {
  ultraShared.set(UltraSnapshot{false, 0, 0, 0, 0, 0, 0});
  if (!ultraTask.start("ultrassom", 4096, 1, &ultraEntry, nullptr)) {
    CPOS_LOGE("ultra", "tarefa do ultrassom nao arrancou");
  }
}

void stopUltraTask() {
  if (!ultraTask.stop(300)) CPOS_LOGW("ultra", "tarefa do ultrassom ainda nao terminou (300 ms)");
}

void updateUltrasonic(uint32_t now) {
  // A UI copia o ultimo resultado publicado pela tarefa (nao toca no pino).
  const UltraSnapshot snap = ultraShared.get();
  lastValid = snap.valid;
  lastCm = snap.cm;
  minCm = snap.minCm;
  maxCm = snap.maxCm;
  reads = snap.reads;
  goodReads = snap.goodReads;
  lastEdges = snap.edges;
  if (now - lastDraw >= 200) {
    lastDraw = now;
    drawUltrasonic();
  }
  if (beep && lastValid) {
    const uint32_t interval = beepInterval(lastCm);
    if (interval == 1 || (interval > 0 && now - lastBeep >= interval)) {
      lastBeep = now;
#if CPOS_SENSOR_HW
      M5Cardputer.Speaker.tone(2200, interval == 1 ? 60 : 40);
#endif
    }
  }
}

void releaseUltrasonic() {
#if CPOS_SENSOR_HW
  pinMode(ULTRA_PIN, INPUT);
#endif
}

}  // namespace

bool owns(Screen screen) {
  return screen == Screen::Level || screen == Screen::SoundMeter ||
         screen == Screen::Battery || screen == Screen::Ultrasonic;
}

void open(Screen screen) {
  active = screen;
  lastDraw = 0;
  if (screen == Screen::Level) {
    frame("NIVEL (IMU)", "Z zero  P pico  BACKSPACE sair");
    loadZero();
    peakG = 0;
    startLevelTask();
    updateLevel(millis() + 1000);
  } else if (screen == Screen::SoundMeter) {
    frame("SOM (MICROFONE)", "P limpar pico  BACKSPACE sair");
    for (int i = 0; i < HISTORY; ++i) history[i] = static_cast<int8_t>(DBFS_FLOOR);
    historyHead = 0;
    shown = peakDb = slotMax = DBFS_FLOOR;
    slotStart = millis();
    startMic();
    startSoundTask();
    drawSoundStatic();
  } else if (screen == Screen::Battery) {
    frame("BATERIA", "BACKSPACE sair");
    startBatteryTask();
    lastDraw = millis() - 1000;
    updateBattery(millis());
  } else if (screen == Screen::Ultrasonic) {
    frame("ULTRASSOM GROVE", "B bip U unidade Z limpar BACK sair");
    reads = goodReads = 0;
    lastValid = false;
    startUltraTask();
    drawUltrasonic();
  }
}

void close() {
  if (active == Screen::SoundMeter) {
    stopSoundTask();  // primeiro a tarefa (le o microfone), depois o microfone
    stopMic();
  }
  if (active == Screen::Level) stopLevelTask();
  if (active == Screen::Ultrasonic) {
    stopUltraTask();  // primeiro a tarefa (mexe no pino), depois o pino fica livre
    releaseUltrasonic();
  }
  active = Screen::Menu;
}

void update() {
  if (!owns(currentScreen())) return;
  const uint32_t now = millis();
  if (active == Screen::Level) updateLevel(now);
  else if (active == Screen::SoundMeter) updateSound(now);
  else if (active == Screen::Battery) updateBattery(now);
  else if (active == Screen::Ultrasonic) updateUltrasonic(now);
}

void handleKey(char key) {
  if (active == Screen::Level) {
    if (key == 'z' && imuOk) {
      zeroX = lastTilt.x;
      zeroY = lastTilt.y;
      saveZero();
      Sound::select();
    } else if (key == 'f') {  // volta ao zero de fabrica
      zeroX = zeroY = 0;
      saveZero();
    } else if (key == 'p') {
      levelTask.toApp.push(AppTask::Message{LEVEL_CMD_RESET_PEAK, 0, 0});
      peakG = lastG;
    }
    lastDraw = 0;
    updateLevel(millis() + 1000);
  } else if (active == Screen::SoundMeter) {
    if (key == 'p') {
      soundTask.toApp.push(AppTask::Message{SOUND_CMD_RESET_PEAK, 0, 0});
      peakDb = shown;
    }
  } else if (active == Screen::Ultrasonic) {
    if (key == 'b') beep = !beep;
    else if (key == 'u') inches = !inches;
    else if (key == 'z') {
      ultraTask.toApp.push(AppTask::Message{ULTRA_CMD_CLEAR, 0, 0});
      goodReads = reads = 0;
    }
    drawUltrasonic();
  }
}

// Chamada no ciclo principal. A tarefa da bateria so arranca ao abrir a app Bateria
// (poupa ~3 KB de pilha ao Wi-Fi; o historico comeca nessa abertura).
void background() {}

#if !CPOS_SENSOR_HW
void setTestEcho(uint32_t echoUs) {
  testEcho = echoUs;
  testEchoSet = true;
}
void setTestSoundLevel(float amplitude) { testAmplitude = amplitude; }
#endif

}  // namespace SensorApps
}  // namespace CardputerOS
