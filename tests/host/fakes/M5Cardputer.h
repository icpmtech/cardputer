#pragma once

#include <Arduino.h>
#include <cstdio>
#include <map>
#include <vector>

constexpr int BLACK = 0;
constexpr int WHITE = 1;
constexpr int NAVY = 2;

struct TestDisplay {
  struct RoundedRect {
    int x;
    int y;
    int width;
    int height;
    int radius;
    int color;
  };
  std::map<int, std::string> lines;
  std::vector<RoundedRect> roundedRects;
  std::vector<RoundedRect> rects;
  int circles = 0;
  int linesDrawn = 0;
  int y = 0;
  int rotation = 0;
  int brightness = 255;
  int width() const { return (rotation & 1) ? 135 : 240; }
  int height() const { return (rotation & 1) ? 240 : 135; }
  void fillScreen(int) {
    lines.clear(); roundedRects.clear(); rects.clear(); circles = linesDrawn = 0;
  }
  void drawCircle(int, int, int, int) { ++circles; }
  void drawLine(int, int, int, int, int) { ++linesDrawn; }
  void fillRect(int x, int top, int width, int height, int color) {
    rects.push_back({x, top, width, height, 0, color});
    auto it = lines.lower_bound(top);
    while (it != lines.end() && it->first < top + height) it = lines.erase(it);
  }
  void fillRoundRect(int x, int top, int width, int height, int radius, int color) {
    roundedRects.push_back({x, top, width, height, radius, color});
  }
  void setCursor(int, int row) { y = row; }
  void setTextColor(int, int) {}
  void setTextFont(int) {}
  void setTextSize(int) {}
  void setRotation(int value) { rotation = value; }
  void setBrightness(int value) { brightness = value; }
  void print(const char* text) { lines[y] += text; }
  void print(char text) { lines[y] += text; }
  void print(const String& text) { print(text.c_str()); }
  void write(unsigned char c) { lines[y] += static_cast<char>(c); }
  template <class... Args>
  void printf(const char* format, Args... args) {
    char text[256];
    std::snprintf(text, sizeof(text), format, args...);
    print(text);
  }
};

struct Keyboard_Class {
  struct KeysState {
    bool tab = false;
    bool fn = false;
    bool shift = false;
    bool ctrl = false;
    bool opt = false;
    bool alt = false;
    bool del = false;
    bool enter = false;
    bool space = false;
    std::vector<char> word;
  };
  bool isChange() const { return false; }
  bool isPressed() const { return false; }
  KeysState keysState() const { return {}; }
};

namespace m5 {
struct imu_3d_t {
  union {
    float value[3];
    struct {
      float x, y, z;
    };
  };
};
struct imu_data_t {
  imu_3d_t accel;
  imu_3d_t gyro;
};
struct IMU_Class {
  enum sensor_mask_t { sensor_mask_none = 0, sensor_mask_accel = 1, sensor_mask_gyro = 2 };
  bool enabled = true;
  int mask = sensor_mask_accel | sensor_mask_gyro;
  int calls = 0;
  imu_data_t sample = {{{0.25f, -0.5f, 1.0f}}, {{2.0f, 3.0f, -4.0f}}};
  bool isEnabled() const { return enabled; }
  sensor_mask_t update() {
    ++calls;
    return static_cast<sensor_mask_t>(mask);
  }
  const imu_data_t& getImuData() const { return sample; }
};
}  // namespace m5

struct TestPower {
  int voltage = 3900;
  int level = 60;
  int voltageCalls = 0;
  int levelCalls = 0;
  int getBatteryVoltage() { ++voltageCalls; return voltage; }
  int getBatteryLevel() { ++levelCalls; return level; }
};

struct TestConfig {
  bool internal_imu = false;
  bool external_imu = true;
};
struct TestM5 {
  m5::IMU_Class Imu;
  TestPower Power;
  TestConfig config() const { return {}; }
};
inline TestM5 M5;
struct TestCardputer {
  TestDisplay Display;
  Keyboard_Class Keyboard;
  void begin(TestConfig, bool) {}
  void update() {}
};
inline TestCardputer M5Cardputer;
