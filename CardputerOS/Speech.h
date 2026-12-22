#pragma once
// Micro sintetizador de fala (formantes) para ler mensagens curtas do Meshtastic.
//
// Como funciona: o texto e convertido em fonemas simples (vogais, consoantes e
// ruido). Cada fonema e gerado amostra a amostra: um trem de pulsos (voz) ou ruido
// (sons surdos) passa por 3 ressonadores em cascata (F1, F2, F3). Os blocos de
// 256 amostras (32 ms a 8 kHz) sao gerados quando o altifalante precisa e tocados
// com playRaw, sem guardar o audio inteiro: 3 blocos = 1,5 KB de RAM.
//
// Sem PSRAM: a tabela de fonemas fica na flash (constexpr). Voz robotica por
// desenho: serve para mensagens curtas, nao para fala natural.

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#ifdef ARDUINO
#include <M5Cardputer.h>
#include <Preferences.h>
#include "DebugLog.h"
#endif
#include "Sound.h"

namespace CardputerOS {
namespace Speech {
namespace detail {

constexpr uint32_t RATE = 8000;
constexpr size_t BLOCK = 256;   // 32 ms por bloco
constexpr int BLOCKS = 3;       // buffers em rotacao (1,5 KB)
constexpr size_t MAX_TEXT = 160;
constexpr float PI_F = 3.14159265f;
constexpr float PITCH_HZ = 120.0f;  // tom fixo da voz robotica

enum Kind : uint8_t { SILENCIO, VOZ, RUIDO, EXPLOSAO };

struct Fonema {
  Kind tipo;
  uint16_t f1;   // formantes em Hz (em RUIDO/EXPLOSAO so f1 = centro)
  uint16_t f2;
  uint16_t f3;
  uint16_t ms;   // duracao (ms; pausas de frase chegam a 300)
  uint8_t amp;   // 0..100
};

// Vogais (formantes aproximados do portugues).
constexpr Fonema FA{VOZ, 800, 1300, 2600, 110, 100};
constexpr Fonema FE{VOZ, 500, 1900, 2500, 100, 100};
constexpr Fonema FI{VOZ, 300, 2300, 3000, 90, 95};
constexpr Fonema FO{VOZ, 500, 900, 2400, 110, 100};
constexpr Fonema FU{VOZ, 320, 800, 2300, 90, 95};
// Soantes (sonoras, formantes baixos).
constexpr Fonema FM{VOZ, 250, 1000, 2300, 80, 70};
constexpr Fonema FN{VOZ, 250, 1600, 2500, 70, 70};
constexpr Fonema FL{VOZ, 350, 1100, 2500, 70, 75};
constexpr Fonema FR{VOZ, 400, 1300, 1600, 60, 75};
// Fricativas (ruido filtrado).
constexpr Fonema FS{RUIDO, 5000, 0, 0, 90, 60};
constexpr Fonema FX{RUIDO, 2800, 0, 0, 110, 55};  // ch
constexpr Fonema FF{RUIDO, 3000, 0, 0, 80, 45};
constexpr Fonema FZ{RUIDO, 4000, 0, 0, 80, 45};
constexpr Fonema FV{RUIDO, 1500, 0, 0, 70, 40};
// Oclusivas (explosao curta de ruido).
constexpr Fonema FP{EXPLOSAO, 1500, 0, 0, 60, 60};  // p, t, k
constexpr Fonema FB{EXPLOSAO, 800, 0, 0, 60, 60};   // b, d, g
// Pausas.
constexpr Fonema PAUSA_PALAVRA{SILENCIO, 0, 0, 0, 120, 0};
constexpr Fonema PAUSA_FRASE{SILENCIO, 0, 0, 0, 300, 0};
constexpr Fonema PAUSA_VIRGULA{SILENCIO, 0, 0, 0, 150, 0};

// Letra (ja normalizada) -> fonema. Digitos: vogal diferente por digito.
inline const Fonema* fonemaDe(char c) {
  switch (c) {
    case 'a': return &FA;
    case 'e': return &FE;
    case 'i': return &FI;
    case 'o': return &FO;
    case 'u': return &FU;
    case 'm': return &FM;
    case 'n': return &FN;
    case 'l': return &FL;
    case 'r': return &FR;
    case 's': return &FS;
    case 'z': return &FZ;
    case 'f': return &FF;
    case 'v': return &FV;
    case 'p': case 'k': case 't': return &FP;
    case 'b': case 'd': case 'g': return &FB;
    case '#': return &FX;  // "ch" normalizado
    case 'j': return &FZ;
    case '0': return &FO;
    case '1': return &FU;
    case '2': return &FE;
    case '3': return &FI;
    case '4': return &FA;
    case '5': return &FE;
    case '6': return &FO;
    case '7': return &FU;
    case '8': return &FI;
    case '9': return &FA;
    case ' ': return &PAUSA_PALAVRA;
    case '.': case '!': case '?': return &PAUSA_FRASE;
    case ',': return &PAUSA_VIRGULA;
    default: return nullptr;
  }
}

// Letra acentuada em UTF-8 (C3 xx) -> letra base. 0 = nao reconhecida.
inline char letraBase(uint8_t d) {
  if (d >= 0x80 && d <= 0x85) return 'a';
  if (d == 0x87 || d == 0xA7) return 's';  // C/c cedilha
  if (d >= 0x88 && d <= 0x8B) return 'e';
  if (d >= 0x8C && d <= 0x8F) return 'i';
  if (d >= 0x92 && d <= 0x96) return 'o';
  if (d >= 0x99 && d <= 0x9C) return 'u';
  if (d >= 0xA0 && d <= 0xA5) return 'a';
  if (d >= 0xA8 && d <= 0xAB) return 'e';
  if (d >= 0xAC && d <= 0xAF) return 'i';
  if (d >= 0xB2 && d <= 0xB6) return 'o';
  if (d >= 0xB8 && d <= 0xBC) return 'u';
  return 0;
}

// Texto -> sequencia de letras que a tabela conhece (minusculas, sem acentos).
// 1) tira acentos e tudo o que nao e letra/digito/pontuacao basica;
// 2) regras: c->s/k, g->j/g, ch->#, h silencioso, x->s, q->k, w->u, y->i, j->z.
inline void normaliza(const char* entrada, char* saida, uint8_t& len) {
  char base[MAX_TEXT * 2 + 2];
  size_t n = 0;
  for (size_t i = 0; entrada[i] != '\0' && n < sizeof(base) - 1; ++i) {
    const uint8_t c = static_cast<uint8_t>(entrada[i]);
    char b = 0;
    if (c == 0xC3 && entrada[i + 1] != '\0') {
      b = letraBase(static_cast<uint8_t>(entrada[++i]));
    } else if (c >= 0x80) {
      b = ' ';  // outros caracteres UTF-8 (e os seus bytes de continuacao)
      while (entrada[i + 1] != '\0' && (static_cast<uint8_t>(entrada[i + 1]) & 0xC0) == 0x80) ++i;
    } else if (std::isalpha(c)) {
      b = static_cast<char>(std::tolower(c));
    } else if (std::isdigit(c) || c == '.' || c == ',' || c == '!' || c == '?') {
      b = static_cast<char>(c);
    } else {
      b = ' ';
    }
    if (b == 0) continue;
    base[n++] = b;
  }
  base[n] = '\0';

  len = 0;
  for (size_t i = 0; i < n && len < MAX_TEXT; ++i) {
    const char ch = base[i];
    const char nxt = (i + 1 < n) ? base[i + 1] : '\0';
    char o = 0;
    if (ch == 'c') {
      if (nxt == 'h') { o = '#'; ++i; }
      else o = (nxt == 'e' || nxt == 'i') ? 's' : 'k';
    } else if (ch == 'g') {
      o = (nxt == 'e' || nxt == 'i') ? 'j' : 'g';
    } else if (ch == 'h') {
      o = 0;  // silencioso (nh/lh ficam com a soante)
    } else if (ch == 'x') o = 's';
    else if (ch == 'q') o = 'k';
    else if (ch == 'w') o = 'u';
    else if (ch == 'y') o = 'i';
    else if (ch == 'j') o = 'z';
    else if (ch == ' ' && (len == 0 || saida[len - 1] == ' ')) o = 0;  // espacos repetidos
    else if (fonemaDe(ch) != nullptr) o = ch;
    if (o != 0) saida[len++] = o;
  }
  saida[len] = '\0';
}

struct Estado {
  bool ativo = false;
  bool fim = false;        // ja nao ha letras por tocar
  uint8_t cauda = 0;       // blocos de silencio depois do fim
  uint8_t prox = 0;        // proximo buffer a encher
  uint8_t len = 0;
  uint8_t pos = 0;
  char texto[MAX_TEXT + 1] = {};
  const Fonema* atual = nullptr;
  uint32_t restam = 0;     // amostras que faltam no fonema atual
  uint32_t pulsoContador = 0;
  uint32_t periodo = RATE / 120;
  uint32_t semente = 0x2545F491u;
  float y1[3] = {};
  float y2[3] = {};
  float a[3] = {1, 1, 1};
  float b[3] = {};
  float c[3] = {};
  int16_t bufs[BLOCKS][BLOCK] = {};
};

inline Estado& estado() {
  static Estado e;
  return e;
}

inline float ruido(Estado& e) {
  e.semente ^= e.semente << 13;
  e.semente ^= e.semente >> 17;
  e.semente ^= e.semente << 5;
  return static_cast<float>(e.semente & 0xFFFF) / 32768.0f - 1.0f;
}

// Ressonador de 2 polos: pico em freq com largura bw (Hz).
inline void define(Estado& e, int k, float freq, float bw) {
  const float r = std::exp(-PI_F * bw / RATE);
  e.b[k] = 2.0f * r * std::cos(2.0f * PI_F * freq / RATE);
  e.c[k] = -r * r;
  e.a[k] = 1.0f - e.b[k] - e.c[k];
}

inline void passa(Estado& e, int k) {
  e.a[k] = 1.0f;  // passa-tudo
  e.b[k] = 0.0f;
  e.c[k] = 0.0f;
}

// Proximo fonema do texto. false = acabou o texto.
inline bool proximoFonema(Estado& e) {
  while (e.pos < e.len) {
    const Fonema* f = fonemaDe(e.texto[e.pos++]);
    if (f == nullptr) continue;
    e.atual = f;
    e.restam = static_cast<uint32_t>(f->ms) * RATE / 1000;
    if (f->tipo == VOZ) {
      define(e, 0, f->f1, 90);
      define(e, 1, f->f2, 110);
      define(e, 2, f->f3, 170);
    } else {
      define(e, 0, f->f1, 1200);  // ruido: so o primeiro ressonador
      passa(e, 1);
      passa(e, 2);
    }
    return true;
  }
  return false;
}

// Gera um bloco de amostras. Devolve false quando o texto ja acabou (o resto e silencio).
inline bool geraBloco(Estado& e, int16_t* out) {
  for (size_t i = 0; i < BLOCK; ++i) {
    if (e.restam == 0 && !proximoFonema(e)) {
      e.fim = true;
      for (; i < BLOCK; ++i) out[i] = 0;
      return false;
    }
    float x = 0.0f;
    float ganho = 0.0f;
    if (e.atual->tipo == VOZ) {
      if (++e.pulsoContador >= e.periodo) {
        e.pulsoContador = 0;
        x = 1.0f;
      }
      ganho = 0.05f;
    } else if (e.atual->tipo == RUIDO) {
      x = ruido(e);
      ganho = 0.12f;
    } else if (e.atual->tipo == EXPLOSAO) {
      const float frac = static_cast<float>(e.restam) / (static_cast<float>(e.atual->ms) * RATE / 1000.0f);
      x = ruido(e) * frac;  // explosao com queda linear
      ganho = 0.12f;
    }
    float y = x;
    for (int k = 0; k < 3; ++k) {
      const float s = e.a[k] * y + e.b[k] * e.y1[k] + e.c[k] * e.y2[k];
      e.y2[k] = e.y1[k];
      e.y1[k] = s;
      y = s;
    }
    if (e.atual->tipo == SILENCIO) y = 0.0f;
    float v = y * ganho * (e.atual->amp / 100.0f) * 32767.0f;
    if (v > 32767.0f) v = 32767.0f;
    if (v < -32767.0f) v = -32767.0f;
    out[i] = static_cast<int16_t>(v);
    --e.restam;
  }
  return true;
}

}  // namespace detail

// Preferencia: ler mensagens recebidas em voz alta (NVS "cpos", chave "snd_fala").
inline bool enabled() {
#ifdef ARDUINO
  bool ligado = false;
  Preferences preferences;
  if (preferences.begin("cpos", false)) {
    // Chave nova ("snd_voz") com VOZ por omissao: a antiga "snd_fala" ja tinha NAO guardado.
    ligado = preferences.getBool("snd_voz", true);
    preferences.end();
  }
  return ligado;
#else
  return false;
#endif
}

inline void setEnabled(bool on) {
#ifdef ARDUINO
  Preferences preferences;
  if (preferences.begin("cpos", false)) {
    preferences.putBool("snd_voz", on);
    preferences.end();
  }
#endif
  (void)on;
}

// Comeca a ler o texto (interrompe a leitura anterior). Texto longo e cortado.
inline void say(const char* texto) {
  using namespace detail;
  Estado& e = estado();
#ifdef ARDUINO
  M5Cardputer.Speaker.stop();
#endif
  normaliza(texto ? texto : "", e.texto, e.len);
  e.pos = 0;
  e.fim = false;
  e.cauda = BLOCKS;
  e.prox = 0;
  e.atual = nullptr;
  e.restam = 0;
  e.pulsoContador = 0;
  for (int k = 0; k < 3; ++k) e.y1[k] = e.y2[k] = 0.0f;
  e.ativo = e.len > 0;
#ifdef ARDUINO
  if (e.ativo) {
    // Volume maximo so durante a fala (o volume da interface e baixo para os bipes).
    M5Cardputer.Speaker.setVolume(255);
    CPOS_LOGI("fala", "a ler %u letras", static_cast<unsigned>(e.len));
  }
#endif
}

// Chamar no loop principal: enche e toca os blocos quando o altifalante precisa.
inline void update() {
  using namespace detail;
  Estado& e = estado();
  if (!e.ativo) return;
#ifdef ARDUINO
  while (M5Cardputer.Speaker.isPlaying(0) < 2) {
    int16_t* buf = e.bufs[e.prox];
    if (!e.fim) {
      geraBloco(e, buf);
    } else {
      if (e.cauda == 0) {
        e.ativo = false;  // o ultimo bloco ja esta na fila do altifalante
        M5Cardputer.Speaker.setVolume(Sound::volumeLevel());
        CPOS_LOGI("fala", "fim");
        return;
      }
      --e.cauda;
      std::memset(buf, 0, sizeof(e.bufs[0]));
    }
    M5Cardputer.Speaker.playRaw(buf, BLOCK, RATE, false, 1, 0);
    e.prox = static_cast<uint8_t>((e.prox + 1) % BLOCKS);
  }
#endif
}

inline bool speaking() { return detail::estado().ativo; }

inline void stop() {
  detail::estado().ativo = false;
#ifdef ARDUINO
  M5Cardputer.Speaker.stop();
  M5Cardputer.Speaker.setVolume(Sound::volumeLevel());
#endif
}

}  // namespace Speech
}  // namespace CardputerOS
