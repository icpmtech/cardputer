// Testes das apps de sensores (Nivel, Som, Bateria, Ultrassom): contas em
// SensorMath.h e o que cada ecra mostra com os sensores simulados.
#include <cassert>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>

#include "../../CardputerOS/Navigation.h"

namespace CardputerOS {
namespace {
Screen testScreen = Screen::Menu;
}
Screen currentScreen() { return testScreen; }
void setScreen(Screen screen) { testScreen = screen; }
void showMenu() { testScreen = Screen::Menu; }
}  // namespace CardputerOS

#include "../../CardputerOS/SensorApps.cpp"
#include "../../CardputerOS/Sound.cpp"
#include "../../CardputerOS/Ui.cpp"

using namespace CardputerOS;
using namespace CardputerOS::SensorMath;

namespace {
bool screenHas(const char* text) {
  for (const auto& line : M5Cardputer.Display.lines) {
    if (line.second.find(text) != std::string::npos) return true;
  }
  return false;
}
void dumpScreen() {
  for (const auto& line : M5Cardputer.Display.lines) {
    std::fprintf(stderr, "  %3d: %s\n", line.first, line.second.c_str());
  }
}
void expect(const char* text) {
  if (!screenHas(text)) {
    std::fflush(stdout);
    std::fprintf(stderr, "falta \"%s\" no ecra:\n", text);
    dumpScreen();
    assert(false);
  }
}

void testMath() {
  // Pousado na mesa: nivelado.
  Tilt flat = tiltFromAccel(0, 0, 1);
  assert(std::fabs(flat.x) < 0.01f && std::fabs(flat.y) < 0.01f);
  assert(isLevel(flat));
  // 45 graus para um lado.
  Tilt side = tiltFromAccel(0.7071f, 0, 0.7071f);
  assert(side.x > 44.9f && side.x < 45.1f && std::fabs(side.y) < 0.01f);
  assert(!isLevel(side));
  assert(bubbleOffset(5, 3, 38) == 15);
  assert(bubbleOffset(90, 3, 38) == 38);
  assert(bubbleOffset(-90, 3, 38) == -38);
  assert(magnitude(0, 0.6f, 0.8f) > 0.999f && magnitude(0, 0.6f, 0.8f) < 1.001f);

  // Som: silencio, onda quadrada de amplitude maxima (~0 dBFS) e -20 dB.
  int16_t samples[64] = {};
  assert(dbfs(samples, 64) == DBFS_FLOOR);
  for (int i = 0; i < 64; ++i) samples[i] = (i % 2) ? 32767 : -32767;
  int peak = 0;
  const float full = dbfs(samples, 64, &peak);
  assert(full > -0.1f && full <= 0.0f && peak == 32767);
  for (int i = 0; i < 64; ++i) samples[i] = static_cast<int16_t>(((i % 2) ? 3277 : -3277) + 1000);
  const float minus20 = dbfs(samples, 64);  // tira a componente continua (+1000)
  assert(minus20 > -20.1f && minus20 < -19.9f);
  assert(std::strcmp(soundLabel(-70), "silencio") == 0);
  assert(std::strcmp(soundLabel(-35), "conversa") == 0);
  assert(std::strcmp(soundLabel(-5), "muito alto") == 0);

  // Ultrassom: 1 m = 5800 us de ida e volta (29 us/cm, como a Seeed).
  assert(echoToCm(5800) == 100);
  assert(echoToCm(116) == 2);
  assert(!validEcho(0));
  assert(!validEcho(58));  // 1 cm: abaixo do minimo
  assert(validEcho(116));
  assert(validEcho(350 * 58));
  assert(!validEcho(400 * 58));
  assert(ULTRASONIC_TIMEOUT_US > 350u * 58u);
  assert(beepInterval(200) == 0);
  assert(beepInterval(5) == 1);
  assert(beepInterval(10) == 80);
  assert(beepInterval(100) > beepInterval(50));

  // Bateria: 80% -> 70% em 30 min = -20 %/h; 70% duram 3h30.
  float perHour = 0;
  assert(!batteryRate(80, 0, 79, 60000, &perHour));  // 1 min: curto demais
  assert(batteryRate(80, 0, 70, 30 * 60000, &perHour));
  assert(perHour > -20.01f && perHour < -19.99f);
  assert(minutesLeft(70, perHour) == 210);
  assert(batteryRate(50, 0, 60, 60 * 60000, &perHour) && perHour > 9.9f);
  assert(minutesLeft(60, perHour) == -1);  // a carregar
}

void openApp(Screen screen) {
  setScreen(screen);
  SensorApps::open(screen);
}
// As leituras dos sensores correm em tarefas proprias (threads no host): depois de
// avancar o relogio simulado, espera-se um pouco de tempo real para as tarefas publicarem.
void settleTasks(uint32_t realMs) { std::this_thread::sleep_for(std::chrono::milliseconds(realMs)); }
void tick(uint32_t ms) {
  for (uint32_t t = 0; t < ms; t += 10) {
    testMillis += 10;
    SensorApps::background();
    SensorApps::update();
    settleTasks(1);  // deixa as tarefas correr em tempo real
  }
  settleTasks(120);
  testMillis += 200;  // avanca o relogio simulado para o ecra ser redesenhado com o estado novo
  SensorApps::update();
}

void testLevelScreen() {
  M5.Imu.sample.accel = {{{0, 0, 1}}};
  openApp(Screen::Level);
  tick(200);
  expect("NIVEL (IMU)");
  expect("NIVELADO");
  expect("+0.0 graus");
  // Inclinado ~10 graus: deixa de estar nivelado; Z fixa o novo zero.
  M5.Imu.sample.accel = {{{0.1736f, 0, 0.9848f}}};
  tick(200);
  expect("inclinado");
  expect("+10.0 graus");
  SensorApps::handleKey('z');
  tick(200);
  expect("NIVELADO");
  expect("Zero calibrado");
  SensorApps::handleKey('f');
  tick(200);
  expect("Zero de fabrica");
  // Sem IMU.
  M5.Imu.enabled = false;
  tick(200);
  expect("IMU indisponivel");
  M5.Imu.enabled = true;
  SensorApps::close();
}

void testSoundScreen() {
  openApp(Screen::SoundMeter);
  SensorApps::setTestSoundLevel(0);
  tick(500);
  expect("SOM (MICROFONE)");
  expect("-96 dBFS");
  expect("silencio");
  // Seno de amplitude 3277 (-20 dBFS de pico) = ~-23 dBFS RMS.
  SensorApps::setTestSoundLevel(3277);
  tick(500);
  expect("-23 dBFS");
  expect("alto");
  expect("pico -23");
  SensorApps::close();
}

void testBatteryScreen() {
  M5.Power.voltage = 3900;
  M5.Power.level = 80;
  openApp(Screen::Battery);
  tick(1100);
  expect("BATERIA");
  expect("80%");
  expect("3900 mV");
  expect("ritmo: a medir");
  bool sampleIntervalFits = false;
  for (const auto& op : M5Cardputer.Display.ops) {
    if (op.kind == TestDisplay::DrawOp::Text && op.text == "1 a cada 30 s") {
      sampleIntervalFits = op.x + static_cast<int>(op.text.size()) * 6 <= M5Cardputer.Display.width();
    }
  }
  assert(sampleIntervalFits);
  // O historico de 1 hora (1 amostra a cada 30 s) e o ritmo por horas ficam na tarefa e
  // sao cobertos pelos testes de batteryRate/minutesLeft acima; aqui so o ecra ao vivo.
  setScreen(Screen::Menu);
  SensorApps::close();
  M5.Power.level = -1;
  openApp(Screen::Battery);
  settleTasks(1200);
  tick(1100);
  expect("Bateria indisponivel");
  M5.Power.level = 70;
  settleTasks(1200);
  tick(1100);
  expect("70%");
  SensorApps::close();
}

void testUltrasonicScreen() {
  SensorApps::setTestEcho(5800);
  openApp(Screen::Ultrasonic);
  tick(300);
  expect("ULTRASSOM GROVE");
  expect("100 cm");
  expect("Grove: amarelo=G2");
  SensorApps::setTestEcho(25 * 58);
  tick(300);
  expect("25 cm");
  expect("min 25 cm  max 100 cm");
  SensorApps::handleKey('u');
  expect("9.8 pol");
  SensorApps::handleKey('u');
  SensorApps::handleKey('b');
  expect("bip ligado");
  SensorApps::setTestEcho(0);
  tick(300);
  expect("--- cm");
  expect("Sem eco");
  expect("BACK sair");
  bool diagnosticFits = false;
  for (const auto& op : M5Cardputer.Display.ops) {
    if (op.kind == TestDisplay::DrawOp::Text && op.text.find("diagnostico:") == 0) {
      diagnosticFits = op.y + 8 <= M5Cardputer.Display.height() - 18;
    }
  }
  assert(diagnosticFits);
  SensorApps::handleKey('z');
  expect("leituras 0/0");
  SensorApps::close();
}
}  // namespace

int main() {
  M5.Power.level = 80;  // a bateria e amostrada desde o primeiro ecra
  testMath();
  testLevelScreen();
  testSoundScreen();
  testBatteryScreen();
  testUltrasonicScreen();
  std::puts("PASS: apps de sensores (nivel, som, bateria, ultrassom)");
  return 0;
}
