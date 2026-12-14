#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

// Contas das apps de sensores (Nivel, Som, Bateria, Ultrassom), sem
// hardware: testadas no PC por tests/host/sensor_apps_test.cpp.
namespace CardputerOS {
namespace SensorMath {

constexpr float RAD_TO_DEG_F = 57.29577951308232f;

// Inclinacao a partir da aceleracao (g). Com o Cardputer pousado de teclado
// para cima o eixo Z aponta para cima: X e Y sao as duas inclinacoes.
struct Tilt {
  float x;  // graus, rodar a volta do eixo Y (esquerda/direita)
  float y;  // graus, rodar a volta do eixo X (frente/tras)
};
inline Tilt tiltFromAccel(float ax, float ay, float az) {
  Tilt tilt;
  tilt.x = std::atan2(ax, std::sqrt(ay * ay + az * az)) * RAD_TO_DEG_F;
  tilt.y = std::atan2(ay, std::sqrt(ax * ax + az * az)) * RAD_TO_DEG_F;
  return tilt;
}
inline float magnitude(float x, float y, float z) {
  return std::sqrt(x * x + y * y + z * z);
}
// Bolha: desvio (graus) para pixeis, limitado ao raio do circulo.
inline int bubbleOffset(float degrees, float pixelsPerDegree, int limit) {
  float pixels = degrees * pixelsPerDegree;
  if (pixels > limit) pixels = static_cast<float>(limit);
  if (pixels < -limit) pixels = static_cast<float>(-limit);
  return static_cast<int>(std::lround(pixels));
}
inline bool isLevel(Tilt tilt, float tolerance = 1.0f) {
  return std::fabs(tilt.x) < tolerance && std::fabs(tilt.y) < tolerance;
}

// Nivel sonoro de um bloco de amostras de 16 bits, em dBFS (0 = maximo do
// conversor). Tira a componente continua antes de calcular o RMS. Silencio
// digital devolve o piso (-96 dBFS, o limite de 16 bits).
constexpr float DBFS_FLOOR = -96.0f;
inline float dbfs(const int16_t* samples, size_t count, int* peakOut = nullptr) {
  if (count == 0) return DBFS_FLOOR;
  double mean = 0;
  for (size_t i = 0; i < count; ++i) mean += samples[i];
  mean /= static_cast<double>(count);
  double sum = 0;
  int peak = 0;
  for (size_t i = 0; i < count; ++i) {
    const double value = samples[i] - mean;
    sum += value * value;
    const int magnitude = static_cast<int>(std::fabs(value));
    if (magnitude > peak) peak = magnitude;
  }
  if (peakOut) *peakOut = peak;
  const double rms = std::sqrt(sum / static_cast<double>(count));
  if (rms < 1.0) return DBFS_FLOOR;
  float level = static_cast<float>(20.0 * std::log10(rms / 32768.0));
  return level < DBFS_FLOOR ? DBFS_FLOOR : level;
}
// Descricao grosseira (o microfone nao esta calibrado: e relativa).
inline const char* soundLabel(float level) {
  if (level < -60) return "silencio";
  if (level < -45) return "baixo";
  if (level < -30) return "conversa";
  if (level < -15) return "alto";
  return "muito alto";
}

// Grove Ultrasonic Ranger (Seeed): o eco dura o tempo de ida e volta; o
// som anda ~29 us por cm, como na biblioteca da Seeed (duracao / 29 / 2).
constexpr uint32_t ULTRASONIC_MAX_CM = 350;            // limite do modulo
constexpr uint32_t ULTRASONIC_TIMEOUT_US = 25000;      // > 350 cm * 58 us
inline uint32_t echoToCm(uint32_t echoUs) { return echoUs / 29 / 2; }
// 0 = sem eco (fora de alcance ou sem modulo).
inline bool validEcho(uint32_t echoUs) {
  if (echoUs == 0) return false;
  const uint32_t cm = echoToCm(echoUs);
  return cm >= 2 && cm <= ULTRASONIC_MAX_CM;
}
// Sensor de estacionamento: intervalo entre bips (ms); 0 = silencio, e
// tom continuo (1) abaixo de 10 cm.
inline uint32_t beepInterval(uint32_t cm) {
  if (cm == 0 || cm > 150) return 0;
  if (cm < 10) return 1;
  return 80 + (cm - 10) * 6;
}

// Bateria: ritmo (pontos percentuais por hora) entre duas amostras.
// Positivo = a carregar. Devolve false se o intervalo for curto demais.
inline bool batteryRate(int firstLevel, uint32_t firstMs, int lastLevel,
                        uint32_t lastMs, float* perHour) {
  const uint32_t elapsed = lastMs - firstMs;
  if (elapsed < 5u * 60u * 1000u) return false;
  *perHour = static_cast<float>(lastLevel - firstLevel) * 3600000.0f /
             static_cast<float>(elapsed);
  return true;
}
// Minutos ate 0% ao ritmo dado (so para descarga); -1 = desconhecido.
inline int minutesLeft(int level, float perHour) {
  if (perHour >= -0.1f || level <= 0) return -1;
  return static_cast<int>(static_cast<float>(level) / -perHour * 60.0f);
}

}  // namespace SensorMath
}  // namespace CardputerOS
