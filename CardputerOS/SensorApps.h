#pragma once
#include "Navigation.h"

// Uma app por sensor: Nivel (IMU BMI270), Som (microfone), Bateria e
// Ultrassom (Grove Ultrasonic Ranger da Seeed na porta Grove, SIG = G2).
// A app Sensores continua a ser a vista geral.
#include <cstdint>

// Hardware real so no aparelho (o emulador Mesh Kit tambem define ARDUINO).
#if defined(ARDUINO) && !defined(EMULATOR_MESH)
#define CPOS_SENSOR_HW 1
#else
#define CPOS_SENSOR_HW 0
#endif

namespace CardputerOS {
namespace SensorApps {

bool owns(Screen screen);
void open(Screen screen);
void close();
void update();
void handleKey(char key);
// Corre sempre (qualquer ecra): amostra a bateria a cada 30 s para o grafico.
void background();

#if !CPOS_SENSOR_HW
// Apenas no PC: valores simulados.
void setTestEcho(uint32_t echoUs);
void setTestSoundLevel(float amplitude);
#endif

}  // namespace SensorApps
}  // namespace CardputerOS
