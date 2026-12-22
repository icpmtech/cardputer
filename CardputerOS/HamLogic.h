#pragma once
// Logica das apps de radio amador (Calculadora RF e Localizador), sem hardware.
// Corre na tarefa propria de cada app (ver AppTask.h, Runner). Nao desenha.
//
// Mensagens de tecla (AppTask::Message):
//   KEY_CHAR  -> arg = caracter (ja em minusculas ou tal como escrito);
//   KEY_ENTER -> confirma.

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "AppTask.h"

namespace CardputerOS {
namespace HamLogic {

namespace Keys {
constexpr uint8_t CHAR = 1;
constexpr uint8_t ENTER = 2;
}  // namespace Keys

// ---------- Calculadora RF ----------

struct CalcState {
  char valor[10] = {};
  bool potencia = false;  // false = frequencia (kHz), true = potencia (mW)
  bool pronto = false;    // ENTER ja foi premido
};

// "f" / "p" trocam de modo e limpam; "-" apaga; digitos escrevem.
// Frequencia ate 7 digitos (9999999 kHz = 10 GHz); potencia ate 6 (999999 mW = 1 kW).
inline void calcApply(CalcState& e, const AppTask::Message& m) {
  if (m.kind == Keys::ENTER) {
    e.pronto = true;
    return;
  }
  if (m.kind != Keys::CHAR) return;
  const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(m.arg)));
  if (c == 'f' || c == 'p') {
    e = CalcState{};
    e.potencia = (c == 'p');
  } else if (c == '-') {
    const size_t n = std::strlen(e.valor);
    if (n > 0) e.valor[n - 1] = '\0';
    e.pronto = false;
  } else if (std::isdigit(static_cast<unsigned char>(c))) {
    const size_t n = std::strlen(e.valor);
    const size_t limite = e.potencia ? 6 : 7;
    if (n < limite) {
      e.valor[n] = c;
      e.valor[n + 1] = '\0';
    }
    e.pronto = false;
  }
}

// ---------- Localizador Maidenhead ----------

constexpr double PI_D = 3.14159265358979323846;
constexpr double RAIO_TERRA_KM = 6371.0;

// Localizador (4 ou 6 caracteres) -> latitude/longitude do centro do quadrado.
inline bool parseLocator(const char* s, double& lat, double& lon) {
  const size_t n = std::strlen(s);
  if (n != 4 && n != 6) return false;
  const char a = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
  const char b = static_cast<char>(std::toupper(static_cast<unsigned char>(s[1])));
  if (a < 'A' || a > 'R' || b < 'A' || b > 'R') return false;
  if (!std::isdigit(static_cast<unsigned char>(s[2])) || !std::isdigit(static_cast<unsigned char>(s[3]))) return false;
  double lo = -180.0 + (a - 'A') * 20.0 + (s[2] - '0') * 2.0;
  double la = -90.0 + (b - 'A') * 10.0 + (s[3] - '0') * 1.0;
  if (n == 4) {
    lon = lo + 1.0;
    lat = la + 0.5;
    return true;
  }
  const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(s[4])));
  const char d = static_cast<char>(std::tolower(static_cast<unsigned char>(s[5])));
  if (c < 'a' || c > 'x' || d < 'a' || d > 'x') return false;
  lo += (c - 'a') * (5.0 / 60.0);
  la += (d - 'a') * (2.5 / 60.0);
  lon = lo + (2.5 / 60.0);
  lat = la + (1.25 / 60.0);
  return true;
}

// Distancia (km) e rumo inicial (graus, 0 = norte) entre dois pontos.
inline void distanciaRumo(double lat1, double lon1, double lat2, double lon2, double& km, double& rumo) {
  const double p1 = lat1 * PI_D / 180.0;
  const double p2 = lat2 * PI_D / 180.0;
  const double dp = (lat2 - lat1) * PI_D / 180.0;
  const double dl = (lon2 - lon1) * PI_D / 180.0;
  const double h = std::sin(dp / 2) * std::sin(dp / 2) +
                   std::cos(p1) * std::cos(p2) * std::sin(dl / 2) * std::sin(dl / 2);
  km = 2.0 * RAIO_TERRA_KM * std::atan2(std::sqrt(h), std::sqrt(1.0 - h));
  const double y = std::sin(dl) * std::cos(p2);
  const double x = std::cos(p1) * std::sin(p2) - std::sin(p1) * std::cos(p2) * std::cos(dl);
  rumo = std::fmod(std::atan2(y, x) * 180.0 / PI_D + 360.0, 360.0);
}

inline const char* rosaDosVentos(double rumo) {
  static const char* const NOMES[] = {"N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                                      "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
  const int i = static_cast<int>(std::floor((rumo + 11.25) / 22.5)) % 16;
  return NOMES[i];
}

struct LocatorState {
  char a[7] = {};
  char b[7] = {};
  uint8_t fase = 0;  // 0 = escreve A, 1 = escreve B, 2 = resultado
  bool erro = false;
};

inline char* campoAtual(LocatorState& e) { return e.fase == 0 ? e.a : e.b; }

// Depois do resultado, qualquer tecla recomeca. "-" apaga; letras e digitos escrevem.
// ENTER confirma A (passa a B) e B (passa a resultado), se o localizador for valido.
inline void locatorApply(LocatorState& e, const AppTask::Message& m) {
  if (m.kind == Keys::ENTER) {
    double lat = 0, lon = 0;
    if (e.fase == 0) {
      e.erro = !parseLocator(e.a, lat, lon);
      if (!e.erro) e.fase = 1;
    } else if (e.fase == 1) {
      e.erro = !parseLocator(e.b, lat, lon);
      if (!e.erro) e.fase = 2;
    }
    return;
  }
  if (m.kind != Keys::CHAR) return;
  const char tecla = static_cast<char>(m.arg);
  if (e.fase == 2) e = LocatorState{};
  if (tecla == '-') {
    char* campo = campoAtual(e);
    const size_t n = std::strlen(campo);
    if (n > 0) campo[n - 1] = '\0';
    e.erro = false;
  } else if (std::isalnum(static_cast<unsigned char>(tecla))) {
    char* campo = campoAtual(e);
    const size_t n = std::strlen(campo);
    if (n < 6) {
      campo[n] = tecla;
      campo[n + 1] = '\0';
    }
    e.erro = false;
  }
}

}  // namespace HamLogic
}  // namespace CardputerOS
