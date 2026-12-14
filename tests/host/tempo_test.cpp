// Testes da app Tempo: leitura da previsao e dos avisos do IPMA com
// respostas reais (tempo_fixtures.h). Sem rede nem ecra.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "../../CardputerOS/MarketJson.cpp"
#include "../../CardputerOS/TempoIpma.cpp"
#include "tempo_fixtures.h"

using namespace CardputerOS::TempoIpma;

namespace {
void testPrevisao() {
  Dia dias[MAX_DIAS];
  char atualizado[24] = {};
  const size_t count =
      parsePrevisao(IPMA_PREVISAO_LISBOA, dias, MAX_DIAS, atualizado, sizeof(atualizado));
  assert(count == 5);
  assert(std::strcmp(atualizado, "2026-12-14T18:31:02") == 0);
  assert(std::strcmp(dias[0].data, "2026-12-14") == 0);
  assert(dias[0].tMin > 7.4f && dias[0].tMin < 7.6f);
  assert(dias[0].tMax > 15.2f && dias[0].tMax < 15.4f);
  assert(dias[0].chuva == 0 && dias[0].tipo == 1);
  assert(std::strcmp(dias[0].vento, "NE") == 0 && dias[0].ventoClasse == 1);
  assert(dias[2].chuva == 100 && dias[2].tipo == 6);
  assert(dias[4].chuva == 92);
  // 14/12/2026 e uma segunda-feira.
  assert(std::strcmp(diaSemana(dias[0].data), "Seg") == 0);
  assert(std::strcmp(diaSemana(dias[4].data), "Sex") == 0);
  assert(std::strcmp(diaSemana("lixo"), "?") == 0);
  assert(icone(1) == Icone::Sol);
  assert(icone(6) == Icone::Chuva);
  // Capacidade menor do que os dias da resposta: so preenche o que cabe.
  assert(parsePrevisao(IPMA_PREVISAO_LISBOA, dias, 2, nullptr, 0) == 2);
  assert(parsePrevisao("{\"data\": []}", dias, MAX_DIAS, nullptr, 0) == 0);
  assert(parsePrevisao("nao e json", dias, MAX_DIAS, nullptr, 0) == 0);
}

// Os avisos chegam aos bocados (como do socket): o resultado nao pode
// depender do tamanho dos bocados.
size_t lerAvisos(const char* area, size_t step, LeitorAvisos& leitor) {
  const size_t length = std::strlen(IPMA_AVISOS);
  for (size_t at = 0; at < length; at += step) {
    leitor.feed(IPMA_AVISOS + at, at + step <= length ? step : length - at);
  }
  (void)area;
  return leitor.count();
}

void testAvisos() {
  for (size_t step : {1u, 7u, 512u, 100000u}) {
    LeitorAvisos acores("AOR");
    assert(lerAvisos("AOR", step, acores) == 3);
    assert(std::strcmp(acores.aviso(0).nivel, "orange") == 0);
    assert(std::strcmp(acores.aviso(0).tipo, "Precipitacao") == 0);  // sem acentos
    assert(std::strcmp(acores.aviso(0).inicio, "2026-12-14T21:00") == 0);
    assert(std::strcmp(acores.aviso(0).texto, "Precipitacao FORTE.") == 0);
    LeitorAvisos braganca("BGC");
    assert(lerAvisos("BGC", step, braganca) == 1);
    assert(std::strcmp(braganca.aviso(0).tipo, "Nevoeiro") == 0);
    LeitorAvisos lisboa("LSB");
    assert(lerAvisos("LSB", step, lisboa) == 0);  // so verdes
  }
}

void testLocais() {
  assert(LOCAL_COUNT >= 30);
  assert(std::strcmp(LOCAIS[LISBOA].nome, "Lisboa") == 0);
  assert(indexOf(1131200) < LOCAL_COUNT && std::strcmp(LOCAIS[indexOf(1131200)].nome, "Porto") == 0);
  assert(indexOf(999) == LISBOA);
  for (size_t i = 0; i < LOCAL_COUNT; ++i) {
    // Cabe no titulo "TEMPO | <nome>" e na lista de locais.
    assert(std::strlen(LOCAIS[i].nome) <= 24);
    assert(std::strlen(LOCAIS[i].area) == 3);
  }
  char text[] = "Agita\xc3\xa7\xc3\xa3o Mar\xc3\xadtima";
  semAcentos(text);
  assert(std::strcmp(text, "Agitacao Maritima") == 0);
}
}  // namespace

int main() {
  testPrevisao();
  testAvisos();
  testLocais();
  std::puts("PASS tempo: previsao, avisos aos bocados, locais e acentos (IPMA)");
  return 0;
}
