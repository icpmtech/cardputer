#pragma once

#include <cstdint>
#if defined(ARDUINO) || defined(CARDPUTER_LANGUAGE_TEST)
#include <Preferences.h>
#endif

namespace CardputerOS {
namespace Language {

enum class Id : uint8_t { PT, EN, ES, FR, Count };

struct State {
  Id current = Id::PT;
  bool loaded = false;
  bool error = false;
};

inline State& state() {
  static State value;
  return value;
}

inline void load() {
  State& value = state();
  value.current = Id::PT;
  value.error = false;
#if defined(ARDUINO) || defined(CARDPUTER_LANGUAGE_TEST)
  Preferences preferences;
  if (!preferences.begin("cpos", false)) {
    value.error = true;
  } else {
    const uint32_t saved = preferences.getUInt("language", 0);
    if (saved < static_cast<uint32_t>(Id::Count)) value.current = static_cast<Id>(saved);
    else value.error = true;
    preferences.end();
  }
#endif
  value.loaded = true;
}

inline Id current() {
  if (!state().loaded) load();
  return state().current;
}

inline bool hasError() {
  (void)current();
  return state().error;
}

inline bool set(Id language) {
  (void)current();
  if (static_cast<uint8_t>(language) >= static_cast<uint8_t>(Id::Count)) return false;
#if defined(ARDUINO) || defined(CARDPUTER_LANGUAGE_TEST)
  Preferences preferences;
  if (!preferences.begin("cpos", false)) {
    state().error = true;
    return false;
  }
  const bool saved = preferences.putUInt("language", static_cast<uint32_t>(language)) == sizeof(uint32_t);
  preferences.end();
  if (!saved) {
    state().error = true;
    return false;
  }
#endif
  state().current = language;
  state().error = false;
  return true;
}

inline const char* text(const char* pt, const char* en, const char* es, const char* fr) {
  switch (current()) {
    case Id::EN: return en;
    case Id::ES: return es;
    case Id::FR: return fr;
    default: return pt;
  }
}

inline const char* code() {
  return text("PT", "EN", "ES", "FR");
}

}
}
