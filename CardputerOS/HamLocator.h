#pragma once
// Radio amador: localizador Maidenhead (QTH). Escreve-se o localizador de dois
// pontos (4 ou 6 caracteres, ex.: IN51 ou IN51ab) e o ecra mostra a distancia
// (grande circulo) e o rumo inicial de A para B. Inspirado nas apps Locator do
// HamOS (github.com/TA3BLD/cardputer-hamos); codigo escrito de raiz.
//
// Teclas: letras e digitos escrevem; "-" apaga o ultimo caracter; ENTER
// confirma (A, depois B); qualquer tecla depois do resultado recomeca.
//
// Corre numa tarefa propria (AppTask::Runner). A logica esta em HamLogic.h;
// este ficheiro so desenha, na UI, com a copia do estado devolvida pela tarefa.

#include <cstdio>
#include "AppTask.h"
#include "DebugLog.h"
#include "HamLogic.h"
#include "Ui.h"
#include <M5Cardputer.h>

namespace CardputerOS {
namespace HamLocator {
namespace detail {

inline HamLogic::LocatorState& cache() {
  static HamLogic::LocatorState estado;
  return estado;
}

inline AppTask::Runner<HamLogic::LocatorState>& runner() {
  static AppTask::Runner<HamLogic::LocatorState> app;
  return app;
}

}  // namespace detail

inline void draw() {
  using namespace HamLogic;
  const LocatorState& e = detail::cache();
  Ui::frame("RADIO | LOCALIZADOR", "ENTER: confirmar  -: apagar  BACKSPACE: menu");
  auto& d = M5Cardputer.Display;
  d.fillRect(0, 20, 240, 100, 0x0000);
  d.setTextColor(0xFFFF, 0x0000);
  d.setCursor(3, 25);
  d.printf("A: %s%s", e.a, e.fase == 0 ? "_" : "");
  d.setCursor(3, 41);
  d.printf("B: %s%s", e.b, e.fase == 1 ? "_" : "");
  if (e.erro) {
    d.setTextColor(0xF800, 0x0000);
    d.setCursor(3, 62);
    d.print("Localizador invalido (ex.: IN51 ou IN51ab)");
    d.setTextColor(0xFFFF, 0x0000);
  } else if (e.fase == 2) {
    double la1 = 0, lo1 = 0, la2 = 0, lo2 = 0;
    parseLocator(e.a, la1, lo1);
    parseLocator(e.b, la2, lo2);
    double km = 0, rumo = 0;
    distanciaRumo(la1, lo1, la2, lo2, km, rumo);
    d.setCursor(3, 62);
    d.printf("Distancia: %.0f km", km);
    d.setCursor(3, 78);
    d.printf("Rumo: %.0f graus (%s)", rumo, rosaDosVentos(rumo));
    d.setCursor(3, 94);
    d.printf("%s -> %s", e.a, e.b);
  } else {
    d.setCursor(3, 62);
    d.print(e.fase == 0 ? "Escreva o localizador de A e ENTER" : "Escreva o localizador de B e ENTER");
  }
}

inline void open() {
  detail::cache() = HamLogic::LocatorState{};
  if (!detail::runner().start("ham-loc", 4096, HamLogic::LocatorState{}, &HamLogic::locatorApply)) {
    CPOS_LOGE("ham", "loc: nao arrancou a tarefa");
  } else {
    CPOS_LOGI("ham", "loc: tarefa propria arrancada");
  }
  draw();
}

inline void close() {
  if (!detail::runner().stop(300)) {
    CPOS_LOGW("ham", "loc: a tarefa ainda nao terminou (300 ms)");
  }
}

inline void processKeys(const Keyboard_Class::KeysState& keys) {
  bool mudou = false;
  for (char tecla : keys.word) {
    const AppTask::Message m{HamLogic::Keys::CHAR, static_cast<uint8_t>(tecla), 0};
    mudou |= detail::runner().request(m, detail::cache(), 200);
  }
  if (keys.enter) {
    const AppTask::Message m{HamLogic::Keys::ENTER, 0, 0};
    mudou |= detail::runner().request(m, detail::cache(), 200);
  }
  if (mudou) draw();
}

}  // namespace HamLocator
}  // namespace CardputerOS
