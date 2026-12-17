#pragma once
#include "Navigation.h"

namespace CardputerOS {
namespace ModuleKeys {
inline bool direction(char key, Direction& result) {
  switch (key) {
    case ';': case ':': result = Direction::Up; return true;
    case '.': case '>': result = Direction::Down; return true;
    case ',': case '<': result = Direction::Left; return true;
    case '/': case '?': result = Direction::Right; return true;
    default: return false;
  }
}
}
}
