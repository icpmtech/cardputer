// Testes das apps de radio amador a correr em tarefa propria (AppTask::Runner). Compilar com -pthread.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../../CardputerOS/HamLogic.h"

using namespace CardputerOS;
using namespace CardputerOS::HamLogic;

static AppTask::Message key(char c) { return {Keys::CHAR, static_cast<uint8_t>(c), 0}; }
static AppTask::Message enter() { return {Keys::ENTER, 0, 0}; }

static void testCalcLogic() {
  CalcState e{};
  for (char c : std::string("145000")) calcApply(e, key(c));
  assert(std::strcmp(e.valor, "145000") == 0 && !e.pronto);
  calcApply(e, enter());
  assert(e.pronto);
  // Limite de 7 digitos em frequencia
  for (char c : std::string("99999999")) calcApply(e, key(c));
  assert(std::strlen(e.valor) == 7);
  // 'p' troca de modo e limpa
  calcApply(e, key('p'));
  assert(e.potencia && e.valor[0] == '\0');
  // Limite de 6 digitos em potencia
  for (char c : std::string("12345678")) calcApply(e, key(c));
  assert(std::strlen(e.valor) == 6);
  std::puts("ok: logica da calculadora (modo, limites, enter)");
}

static void testLocatorLogic() {
  LocatorState e{};
  for (char c : std::string("IM98")) locatorApply(e, key(c));
  locatorApply(e, enter());
  assert(e.fase == 1 && !e.erro);
  for (char c : std::string("IM58")) locatorApply(e, key(c));
  locatorApply(e, enter());
  assert(e.fase == 2 && !e.erro);
  double la1, lo1, la2, lo2, km, rumo;
  assert(parseLocator(e.a, la1, lo1) && parseLocator(e.b, la2, lo2));
  distanciaRumo(la1, lo1, la2, lo2, km, rumo);
  assert(std::fabs(km - 696.0) < 5.0);
  assert(std::fabs(rumo - 272.0) < 3.0);
  // Depois do resultado, uma tecla recomeca
  locatorApply(e, key('x'));
  assert(e.fase == 0 && std::strcmp(e.a, "x") == 0);
  // Localizador invalido
  LocatorState bad{};
  for (char c : std::string("XX99")) locatorApply(bad, key(c));
  locatorApply(bad, enter());
  assert(bad.erro && bad.fase == 0);
  std::puts("ok: logica do localizador (A/B, resultado, invalido)");
}

static void testCalcInTask() {
  AppTask::Runner<CalcState> app;
  assert(app.start("ham-calc", 4096, CalcState{}, &calcApply));
  CalcState out{};
  assert(app.request(key('p'), out, 500) && out.potencia);
  for (char c : std::string("100")) assert(app.request(key(c), out, 500));
  assert(app.request(enter(), out, 500) && out.pronto);
  assert(std::strcmp(out.valor, "100") == 0);
  assert(app.stop(500));
  std::puts("ok: calculadora numa tarefa propria (pedidos, ack, paragem)");
}

static void testLocatorInTask() {
  AppTask::Runner<LocatorState> app;
  assert(app.start("ham-loc", 4096, LocatorState{}, &locatorApply));
  LocatorState out{};
  for (char c : std::string("IM98")) assert(app.request(key(c), out, 500));
  assert(app.request(enter(), out, 500) && out.fase == 1);
  for (char c : std::string("IM58")) assert(app.request(key(c), out, 500));
  assert(app.request(enter(), out, 500) && out.fase == 2);
  assert(std::strcmp(out.a, "IM98") == 0 && std::strcmp(out.b, "IM58") == 0);
  assert(app.stop(500));
  std::puts("ok: localizador numa tarefa propria (IM98 -> IM58)");
}

int main() {
  testCalcLogic();
  testLocatorLogic();
  testCalcInTask();
  testLocatorInTask();
  std::puts("HamLogic em tarefa propria: todos os testes passaram");
  return 0;
}
