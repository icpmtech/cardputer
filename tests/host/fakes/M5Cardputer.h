#pragma once

#include <Arduino.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <map>
#include <string>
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
  // Registo estruturado de todas as operacoes de desenho, na ordem em que
  // aconteceram, para uma ferramenta de captura poder reconstruir o ecra
  // real (ver tests/host/ui_snapshot_tool.cpp). Nao substitui os campos
  // acima: e so um registo adicional, nao destrutivo, dos mesmos eventos.
  struct DrawOp {
    enum Kind { FillScreen, Rect, RoundRect, Circle, Line, Text, Outline } kind;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int radius = 0;
    int x2 = 0;
    int y2 = 0;
    uint32_t color = 0;
    uint32_t bg = 0;
    int font = 1;
    int size = 1;
    std::string text;
  };
  std::map<int, std::string> lines;
  std::vector<RoundedRect> roundedRects;
  std::vector<RoundedRect> rects;
  std::vector<DrawOp> ops;
  int circles = 0;
  int linesDrawn = 0;
  int y = 0;
  int textX = 0;
  uint32_t textColor = WHITE;
  uint32_t textBgColor = BLACK;
  int textFont = 1;
  int textSize = 1;
  int rotation = 0;
  int brightness = 255;
  int width() const { return (rotation & 1) ? 135 : 240; }
  int height() const { return (rotation & 1) ? 240 : 135; }
  void fillScreen(int color) {
    lines.clear(); roundedRects.clear(); rects.clear(); circles = linesDrawn = 0;
    ops.clear();
    DrawOp op;
    op.kind = DrawOp::FillScreen;
    op.width = width();
    op.height = height();
    op.color = static_cast<uint32_t>(color);
    ops.push_back(op);
  }
  void drawCircle(int cx, int cy, int radius, int color) {
    ++circles;
    DrawOp op;
    op.kind = DrawOp::Circle;
    op.x = cx; op.y = cy; op.radius = radius; op.color = static_cast<uint32_t>(color);
    ops.push_back(op);
  }
  void setClipRect(int, int, int, int) {}
  void clearClipRect() {}
  void fillCircle(int, int, int, int) {}
  void drawLine(int x0, int y0, int x1, int y1, int color) {
    ++linesDrawn;
    DrawOp op;
    op.kind = DrawOp::Line;
    op.x = x0; op.y = y0; op.x2 = x1; op.y2 = y1; op.color = static_cast<uint32_t>(color);
    ops.push_back(op);
  }
  void fillRect(int x, int top, int width, int height, int color) {
    rects.push_back({x, top, width, height, 0, color});
    auto it = lines.lower_bound(top);
    while (it != lines.end() && it->first < top + height) it = lines.erase(it);
    DrawOp op;
    op.kind = DrawOp::Rect;
    op.x = x; op.y = top; op.width = width; op.height = height;
    op.color = static_cast<uint32_t>(color);
    ops.push_back(op);
  }
  // Contorno: so regista a operacao (nao apaga texto, ao contrario de fillRect).
  void drawRect(int x, int top, int width, int height, int color) {
    DrawOp op;
    op.kind = DrawOp::Outline;
    op.x = x; op.y = top; op.width = width; op.height = height;
    op.color = static_cast<uint32_t>(color);
    ops.push_back(op);
  }
  void fillRoundRect(int x, int top, int width, int height, int radius, int color) {
    roundedRects.push_back({x, top, width, height, radius, color});
    DrawOp op;
    op.kind = DrawOp::RoundRect;
    op.x = x; op.y = top; op.width = width; op.height = height; op.radius = radius;
    op.color = static_cast<uint32_t>(color);
    ops.push_back(op);
  }
  void setCursor(int col, int row) { y = row; textX = col; }
  void setTextColor(int fg, int bg) { textColor = static_cast<uint32_t>(fg); textBgColor = static_cast<uint32_t>(bg); }
  void setTextFont(int font) { textFont = font; }
  void setTextSize(int size) { textSize = size; }
  void setRotation(int value) { rotation = value; }
  void setBrightness(int value) { brightness = value; }
  // Sem descodificador de imagens no host: o icone cai na inicial da app.
  bool drawPng(const uint8_t*, uint32_t, int, int, int, int, int, int, float, float) { return false; }
  bool drawJpg(const uint8_t*, uint32_t, int, int, int, int, int, int, float, float) { return false; }
  void print(const char* text) {
    lines[y] += text;
    if (text && *text) {
      DrawOp op;
      op.kind = DrawOp::Text;
      op.x = textX; op.y = y; op.color = textColor; op.bg = textBgColor;
      op.font = textFont; op.size = textSize; op.text = text;
      ops.push_back(op);
    }
    // Como no ecra real, o cursor avanca (fonte 1: 6 px por caracter).
    if (text) textX += static_cast<int>(std::strlen(text)) * 6 * textSize;
  }
  void print(char text) { const char buf[2] = {text, '\0'}; print(buf); }
  void print(const String& text) { print(text.c_str()); }
  void write(unsigned char c) { const char buf[2] = {static_cast<char>(c), '\0'}; print(buf); }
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
  bool changed = false;
  bool pressed = false;
  KeysState state{};
  bool isChange() const { return changed; }
  bool isPressed() const { return pressed; }
  KeysState keysState() const { return state; }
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
struct TestSpeaker {
  bool enabled = true;
  bool beginResult = true;
  bool toneResult = true;
  uint8_t volume = 0;
  bool begin() { return beginResult; }
  bool isEnabled() const { return enabled; }
  void end() { pending = 0; }
  void stop(uint8_t = 0) {}
  struct SpeakerConfig { int dma_buf_len = 0; int dma_buf_count = 0; };
  SpeakerConfig config() const { return {}; }
  void config(const SpeakerConfig&) {}
  void setVolume(uint8_t value) { volume = value; }
  size_t isPlaying(uint8_t) const { return pending; }
  bool playRaw(const int16_t*, size_t, uint32_t, bool, uint32_t, int) {
    if (pending >= 2) return false;
    ++pending;
    return true;
  }
  void testComplete() { if (pending) --pending; }
  bool tone(float frequency, uint32_t, int = -1, bool = true) {
    if (!toneResult) return false;
    lastFrequency = frequency;
    ++tones;
    return true;
  }
  float lastFrequency = 0;
  int tones = 0;
  size_t pending = 0;
};
// Microfone do core M5Unified: no host nao ha audio, por isso record() devolve
// blocos de silencio e a app Som fica sem sinal (so o caminho de codigo corre).
struct TestMic {
  bool begin() { return beginResult; }
  void end() { pending = 0; }
  size_t isRecording() const {
#ifdef AUDIO_LAB_TEST
    return pending;
#else
    return 0;
#endif
  }
  bool record(int16_t* buffer, size_t length, uint32_t) {
#ifdef AUDIO_LAB_TEST
    if (pending >= 2) return false;
#endif
    for (size_t i = 0; i < length; ++i) buffer[i] = 0;
#ifdef AUDIO_LAB_TEST
    ++pending;
#endif
    return true;
  }
  void testComplete() { if (pending) --pending; }
  bool beginResult = true;
  size_t pending = 0;
};
struct TestCardputer {
  TestDisplay Display;
  TestSpeaker Speaker;
  TestMic Mic;
  Keyboard_Class Keyboard;
  int updates = 0;
  void begin(TestConfig, bool) {}
  void update() { ++updates; }
};
inline TestCardputer M5Cardputer;
