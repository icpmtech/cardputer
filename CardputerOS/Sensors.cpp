#include "Sensors.h"
#include "AppTask.h"
#include "Navigation.h"
#include "Ui.h"
#include <M5Cardputer.h>
#include <cmath>

namespace CardputerOS {
namespace Sensors {
using namespace Ui;
namespace {

constexpr uint32_t IMU_INTERVAL_MS = 200;
constexpr uint32_t BATTERY_INTERVAL_MS = 1000;
enum class ImuStatus { Unavailable, NoData, Ready };
ImuStatus imuStatus = ImuStatus::Unavailable;
m5::imu_data_t imuData = {};
bool batteryValid = false;
int batteryLevel = 0;
int batteryMillivolts = 0;
uint32_t lastImuRead = 0;
uint32_t lastBatteryRead = 0;
}
void drawSensors() {
  auto& display = M5Cardputer.Display;
  display.fillRect(0, 18, display.width(), 100, UI_BACKGROUND);
  display.setTextColor(UI_TEXT, UI_BACKGROUND);
  display.setCursor(3, 20);
  display.print("IMU BMI270 (6 eixos)");
  if (imuStatus == ImuStatus::Ready) {
    display.setCursor(3, 34);
    display.print("Eixo    Acc(g)    Giro(dps)");
    const char* axes[] = {"X", "Y", "Z"};
    for (int i = 0; i < 3; ++i) {
      display.setCursor(3, 46 + i * 12);
      display.printf("%s   %8.3f    %8.2f", axes[i],
                     imuData.accel.value[i], imuData.gyro.value[i]);
    }
  } else {
    display.setCursor(3, 34);
    display.print(imuStatus == ImuStatus::Unavailable
                    ? "IMU nao detetada"
                    : "Sem amostra valida");
    display.setCursor(3, 48);
    display.print("Verifique o modelo e reinicie.");
  }
  display.setCursor(3, 84);
  if (batteryValid) {
    display.printf("Bateria ~%d%%  %d mV", batteryLevel, batteryMillivolts);
    display.setCursor(3, 95);
    display.print("Nivel estimado pela tensao");
  } else {
    display.print("Bateria indisponivel");
  }
  display.setCursor(3, 107);
  display.print("Microfone MEMS: integrado, inativo");
}

void updateSensors(bool force) {
  if (currentScreen() != Screen::Sensors) return;
  const uint32_t now = millis();
  bool redraw = false;
  if (force || static_cast<uint32_t>(now - lastImuRead) >= IMU_INTERVAL_MS) {
    lastImuRead = now;
    imuStatus = ImuStatus::Unavailable;
    AppTask::BusGuard bus;  // o IMU esta no barramento I2C partilhado
    if (M5.Imu.isEnabled()) {
      constexpr int required = m5::IMU_Class::sensor_mask_accel |
                               m5::IMU_Class::sensor_mask_gyro;
      const int updated = M5.Imu.update();
      imuStatus = ImuStatus::NoData;
      if ((updated & required) == required) {
        imuData = M5.Imu.getImuData();
        bool valid = true;
        for (int i = 0; i < 3; ++i) {
          valid = valid && std::isfinite(imuData.accel.value[i]) &&
                  std::isfinite(imuData.gyro.value[i]);
        }
        if (valid) imuStatus = ImuStatus::Ready;
      }
    }
    redraw = true;
  }
  if (force || static_cast<uint32_t>(now - lastBatteryRead) >= BATTERY_INTERVAL_MS) {
    lastBatteryRead = now;
    {
      AppTask::BusGuard bus;  // a gestao de energia tambem esta no barramento I2C
      batteryMillivolts = M5.Power.getBatteryVoltage();
      batteryLevel = M5.Power.getBatteryLevel();
    }
    batteryValid = batteryMillivolts > 0 && batteryLevel >= 0 && batteryLevel <= 100;
    redraw = true;
  }
  if (redraw) drawSensors();
}
}
}
