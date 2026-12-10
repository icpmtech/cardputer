#include <cassert>
#include <limits>

#include "../../CardputerOS/CardputerOS.cpp"

namespace {
void reset() {
  M5 = TestM5{};
  M5Cardputer = TestCardputer{};
  screen = Screen::Menu;
  menuItem = 0;
  lastImuRead = lastBatteryRead = 0;
  testMillis = 0;
}

void openSensors() {
  handleKey('s');
  handleEnter();
  assert(screen == Screen::Sensors);
}

bool rowContains(int y, const char* text) {
  return M5Cardputer.Display.lines[y].find(text) != std::string::npos;
}

void testAppNavigation() {
  reset();
  drawMenu();
  handleKey('w');
  handleEnter();
  assert(screen == Screen::About);
  handleBack();
  handleKey('s');
  handleEnter();
  assert(screen == Screen::Library);
  assert(libraryMessage.length() > 0);
  handleBack();
  openSensors();
  assert(imuStatus == ImuStatus::Ready);
  assert(rowContains(46, "0.250") && rowContains(46, "2.00"));
  assert(rowContains(88, "3900 mV"));
  assert(rowContains(114, "Microfone MEMS") && rowContains(114, "inativo"));
  assert(rowContains(126, "BACKSPACE"));
  handleBack();
  testMillis = 5000;
  updateSensors();
  assert(M5.Imu.calls == 1 && M5.Power.voltageCalls == 1);
  handleKey('S');
  handleEnter();
  assert(screen == Screen::About);
}

void testSamplingSchedule() {
  reset();
  testMillis = 100;
  openSensors();
  testMillis = 299;
  updateSensors();
  assert(M5.Imu.calls == 1 && M5.Power.voltageCalls == 1);
  testMillis = 300;
  updateSensors();
  assert(M5.Imu.calls == 2 && M5.Power.voltageCalls == 1);
  assert(rowContains(126, "BACKSPACE"));
  testMillis = 1099;
  updateSensors();
  assert(M5.Power.voltageCalls == 1);
  testMillis = 1100;
  updateSensors();
  assert(M5.Power.voltageCalls == 2 && M5.Power.levelCalls == 2);

  reset();
  testMillis = std::numeric_limits<uint32_t>::max() - 50;
  openSensors();
  testMillis = 148;
  updateSensors();
  assert(M5.Imu.calls == 1);
  testMillis = 149;
  updateSensors();
  assert(M5.Imu.calls == 2);
}

void testImuFailuresAndRecovery() {
  reset();
  M5.Imu.enabled = false;
  openSensors();
  assert(imuStatus == ImuStatus::Unavailable && M5.Imu.calls == 0);
  assert(rowContains(34, "nao detetada") && batteryValid);
  M5.Imu.enabled = true;
  testMillis = 200;
  updateSensors();
  assert(imuStatus == ImuStatus::Ready);
  M5.Imu.mask = m5::IMU_Class::sensor_mask_accel;
  testMillis = 400;
  updateSensors();
  assert(imuStatus == ImuStatus::NoData && rowContains(34, "Sem amostra"));
  assert(M5Cardputer.Display.lines.count(58) == 0);
  M5.Imu.mask = m5::IMU_Class::sensor_mask_accel | m5::IMU_Class::sensor_mask_gyro;
  M5.Imu.sample.gyro.z = std::numeric_limits<float>::quiet_NaN();
  testMillis = 600;
  updateSensors();
  assert(imuStatus == ImuStatus::NoData);
  M5.Imu.sample.gyro.z = 4;
  testMillis = 800;
  updateSensors();
  assert(imuStatus == ImuStatus::Ready && rowContains(70, "4.00"));
}

void testBatteryFailuresAndZeroLevel() {
  reset();
  M5.Power.level = 0;
  openSensors();
  assert(batteryValid && rowContains(88, "~0%"));
  M5.Power.voltage = 0;
  testMillis = 1000;
  updateSensors();
  assert(!batteryValid && rowContains(88, "indisponivel"));
  assert(!rowContains(88, "0 mV"));
  M5.Power.voltage = 3900;
  M5.Power.level = -1;
  testMillis = 2000;
  updateSensors();
  assert(!batteryValid);
  M5.Power.level = 101;
  testMillis = 3000;
  updateSensors();
  assert(!batteryValid);
  M5.Power.level = 60;
  testMillis = 4000;
  updateSensors();
  assert(batteryValid && rowContains(88, "~60%"));
}

void testReaderRegression() {
  reset();
  screen = Screen::Reader;
  book = File(std::string(PAGE_COLUMNS * PAGE_ROWS, 'x') + "y");
  pageOffsets = {0};
  pageIndex = 0;
  drawPage();
  assert(hasNextPage && nextOffset == PAGE_COLUMNS * PAGE_ROWS);
  handleKey('d');
  assert(pageIndex == 1 && rowContains(TEXT_Y, "y") && !hasNextPage);
  handleKey('a');
  assert(pageIndex == 0 && hasNextPage);
  handleKey('d');
  assert(pageOffsets.size() == 2);
  handleBack();
  assert(screen == Screen::Library && !book);
}
}  // namespace

int main() {
  testAppNavigation();
  testSamplingSchedule();
  testImuFailuresAndRecovery();
  testBatteryFailuresAndZeroLevel();
  testReaderRegression();
  std::puts("PASS: apps, sampling, IMU errors, battery errors, reader regression");
}
