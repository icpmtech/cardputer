#include <cassert>
#include <cstdio>

#include "../../CardputerOS/Ui.cpp"
#include "../../CardputerOS/Launcher.cpp"

int main() {
  using namespace CardputerOS::Launcher;
  for (int i = 0; i < APP_COUNT; ++i) {
    for (int j = i + 1; j < APP_COUNT; ++j) {
      assert(APPS[i].color != APPS[j].color);
    }
  }
  drawMenu();
  bool selected = false;
  bool otherIcon = false;
  for (const auto& op : M5Cardputer.Display.ops) {
    if (op.kind == TestDisplay::DrawOp::RoundRect && op.x == 4 && op.y == 33 &&
        op.width == 76 && op.height == 32 && op.color == APPS[0].color) {
      selected = true;
    }
    if (op.color == APPS[1].color) otherIcon = true;
  }
  assert(selected && otherIcon);
  std::puts("PASS: cada app tem uma cor propria no launcher");
}
