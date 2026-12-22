#pragma once
// Radio amador: calculadora de antena e potencia (inspirada na app Calculator
// do HamOS, github.com/TA3BLD/cardputer-hamos; codigo escrito de raiz).
//
// Teclas: "f" (ou sem nada) = frequencia: digitos em kHz, ENTER calcula as
// antenas. "p" = potencia: digitos em mW, ENTER mostra dBm e W.
// "-" apaga o ultimo digito. Qualquer letra muda o modo e limpa.
//
// Corre numa tarefa propria (AppTask::Runner). A logica esta em HamLogic.h;
// este ficheiro so desenha, na UI, com a copia do estado devolvida pela tarefa.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "AppTask.h"
#include "DebugLog.h"
#include "HamLogic.h"
#include "Ui.h"
#include <M5Cardputer.h>

namespace CardputerOS {
namespace HamCalc {
namespace detail {

inline HamLogic::CalcState& cache() {
  static HamLogic::CalcState estado;
  return estado;
}

inline AppTask::Runner<HamLogic::CalcState>& runner() {
  static AppTask::Runner<HamLogic::CalcState> app;
  return app;
}

}  // namespace detail

inline void draw() {
  const HamLogic::CalcState& e = detail::cache();
  Ui::frame("RADIO | CALCULADORA", "f freq  p potencia  ENTER calcula  -: apagar");
  auto& d = M5Cardputer.Display;
  d.fillRect(0, 20, 240, 100, 0x0000);
  d.setTextColor(0xFFFF, 0x0000);
  d.setCursor(3, 25);
  d.printf("%s: %s%s", e.potencia ? "Potencia (mW)" : "Frequencia (kHz)", e.valor, e.pronto ? "" : "_");
  const double v = std::atof(e.valor);
  d.setCursor(3, 45);
  if (v <= 0) {
    d.print("Escreva um valor e ENTER.");
  } else if (!e.potencia) {
    const double mhz = v / 1000.0;
    d.printf("Meia-onda: %.2f m", 142.5 / mhz);
    d.setCursor(3, 61);
    d.printf("Quarto de onda: %.2f m", 71.25 / mhz);
    d.setCursor(3, 77);
    d.printf("Dipolo (total, x0,95): %.2f m", 142.5 / mhz * 0.95);
  } else {
    const double watts = v / 1000.0;
    d.printf("dBm: %.1f", 10.0 * std::log10(v));
    d.setCursor(3, 61);
    d.printf("Watts: %.3f W", watts);
    d.setCursor(3, 77);
    d.printf("Campo de 5 W: %.1f dBm", 10.0 * std::log10(5000.0));
  }
}

inline void open() {
  detail::cache() = HamLogic::CalcState{};
  if (!detail::runner().start("ham-calc", 4096, HamLogic::CalcState{}, &HamLogic::calcApply)) {
    CPOS_LOGE("ham", "calc: nao arrancou a tarefa");
  } else {
    CPOS_LOGI("ham", "calc: tarefa propria arrancada");
  }
  draw();
}

inline void close() {
  if (!detail::runner().stop(300)) {
    CPOS_LOGW("ham", "calc: a tarefa ainda nao terminou (300 ms)");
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

}  // namespace HamCalc
}  // namespace CardputerOS
