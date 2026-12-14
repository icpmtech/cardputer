#pragma once

#include <cstddef>
#include <cstdint>

namespace CardputerOS {
namespace CsiSignal {

// Detetor de alteracoes no canal Wi-Fi a partir do CSI (amplitude por
// subportadora). Compara cada amostra com a media do periodo de calibracao;
// nao identifica objetos nem posicoes, so que "algo mudou" no ambiente.
class Detector {
 public:
  static constexpr size_t HISTORY = 60;
  static constexpr size_t BINS = 51;
  static constexpr size_t PROFILE_ROWS = 16;

  void reset();
  bool sample(const int8_t* data, size_t length);
  bool calibrate();
  bool calibrated() const { return calibrated_; }
  unsigned samples() const { return samples_; }
  // Variacao da ultima amostra (bruta) e suavizada (media exponencial).
  float score() const { return score_; }
  float smoothed() const { return smoothed_; }
  float threshold() const { return threshold_; }
  // Movimento com histerese: liga com 2 amostras seguidas acima do limite e
  // desliga abaixo de 70% do limite, para o estado nao piscar.
  bool motion() const { return motion_; }
  // Historico da variacao suavizada (0 = mais antiga).
  size_t historyCount() const { return historyCount_; }
  float history(size_t index) const;
  // Perfis de amplitude por subportadora (0..255, 64 = media) das ultimas
  // PROFILE_ROWS amostras, para a vista 3D (0 = mais antigo).
  size_t profileCount() const { return profileCount_; }
  uint8_t profile(size_t row, size_t bin) const;
  // Perfil normalizado da ultima amostra (soma 1) e da sala na calibracao,
  // usados para reconhecer lugares aprendidos.
  const float* current() const { return current_; }
  const float* baseline() const { return baseline_; }

 private:
  static constexpr float SMOOTHING = 0.3f;
  float baseline_[BINS] = {};
  float current_[BINS] = {};
  // Estatistica da variacao suavizada durante a calibracao (Welford).
  unsigned calibrationCount_ = 0;
  float calibrationMean_ = 0;
  float calibrationM2_ = 0;
  float score_ = 0;
  float smoothed_ = 0;
  float threshold_ = 0;
  unsigned samples_ = 0;
  unsigned above_ = 0;
  bool calibrated_ = false;
  bool motion_ = false;
  float history_[HISTORY] = {};
  size_t historyStart_ = 0;
  size_t historyCount_ = 0;
  uint8_t profiles_[PROFILE_ROWS][BINS] = {};
  size_t profileStart_ = 0;
  size_t profileCount_ = 0;
};

// Zona estimada da pessoa em relacao ao router. Uma so ligacao nao da
// angulo nem distancia; usa-se o RSSI (sinal direto) e a forca da
// alteracao do CSI para escolher entre tres zonas aproximadas.
enum class Zone { None, BetweenRouter, NearCardputer, Room };

// Queda de RSSI (dB) a partir da qual o corpo esta a tapar o caminho
// direto e intensidade (multiplos do limite) que indica perto do aparelho.
constexpr float LINE_DROP_DB = 3.0f;
constexpr float NEAR_INTENSITY = 3.0f;

inline Zone classifyZone(bool active, float rssiDropDb, float intensity) {
  if (!active) return Zone::None;
  if (rssiDropDb >= LINE_DROP_DB) return Zone::BetweenRouter;
  if (intensity >= NEAR_INTENSITY) return Zone::NearCardputer;
  return Zone::Room;
}

inline const char* zoneName(Zone zone) {
  switch (zone) {
    case Zone::BetweenRouter: return "entre aparelho e router";
    case Zone::NearCardputer: return "perto do Cardputer";
    case Zone::Room: return "na sala, fora da linha";
    default: return "-";
  }
}

// Zona das ultimas amostras com movimento: a mais frequente na janela
// (cerca de 2 s a 20 amostras/s). Segue a pessoa sem piscar a cada amostra.
class ZoneWindow {
 public:
  static constexpr size_t SIZE = 40;
  void reset() { *this = ZoneWindow{}; }
  void add(Zone zone) {
    zones_[next_] = zone;
    next_ = (next_ + 1) % SIZE;
    if (count_ < SIZE) ++count_;
  }
  size_t count() const { return count_; }
  Zone current() const {
    unsigned votes[4] = {};
    for (size_t i = 0; i < count_; ++i) ++votes[static_cast<int>(zones_[i])];
    Zone best = Zone::None;
    unsigned bestVotes = 0;
    // Em empate ganha a primeira do enum (a linha do router e o indicio
    // mais especifico).
    for (int z = 1; z <= 3; ++z) {
      if (votes[z] > bestVotes) {
        bestVotes = votes[z];
        best = static_cast<Zone>(z);
      }
    }
    return best;
  }

 private:
  Zone zones_[SIZE] = {};
  size_t next_ = 0;
  size_t count_ = 0;
};

// Posicao desenhada no radar (estimativa continua, nao uma medicao),
// coerente com a zona escrita no ecra:
// - angulo (0 = na direcao do router, positivo = para o lado): a partir de
//   LINE_DROP_DB a pessoa esta na linha (0 a 10 graus); abaixo, fora dela
//   (35 graus com a queda quase no limite, 75 graus sem queda);
// - distancia (0 = no Cardputer, 1 = na borda): menor quanto mais forte for
//   a alteracao do CSI; na linha fica a meio do caminho para o router.
inline void estimatePosition(float rssiDropDb, float intensity, float& angleDeg,
                             float& distance) {
  float strength = intensity <= 1.0f ? 0.0f : (intensity - 1.0f) / (NEAR_INTENSITY * 1.5f);
  if (strength > 1) strength = 1;
  if (rssiDropDb >= LINE_DROP_DB) {
    float beyond = (rssiDropDb - LINE_DROP_DB) / LINE_DROP_DB;
    if (beyond > 1) beyond = 1;
    angleDeg = 10.0f - beyond * 10.0f;
    distance = 0.6f - strength * 0.2f;
    return;
  }
  float line = rssiDropDb / LINE_DROP_DB;
  if (line < 0) line = 0;
  angleDeg = 75.0f - line * 40.0f;
  distance = 0.9f - strength * 0.7f;
}

// RSSI: media durante a calibracao (base) e media exponencial depois.
class RssiTracker {
 public:
  void reset() { *this = RssiTracker{}; }
  void add(int rssi, bool calibrating) {
    if (calibrating) {
      sum_ += rssi;
      ++count_;
      current_ = static_cast<float>(sum_) / static_cast<float>(count_);
      return;
    }
    if (!based_ && count_) {
      base_ = static_cast<float>(sum_) / static_cast<float>(count_);
      based_ = true;
    }
    current_ = based_ ? current_ * 0.7f + static_cast<float>(rssi) * 0.3f
                      : static_cast<float>(rssi);
  }
  bool ready() const { return based_; }
  float base() const { return base_; }
  float current() const { return current_; }
  float drop() const { return based_ ? base_ - current_ : 0.0f; }

 private:
  long sum_ = 0;
  unsigned count_ = 0;
  float base_ = 0;
  float current_ = 0;
  bool based_ = false;
};

}
}
