# Testes de regressao no aparelho

Bateria que valida no aparelho real os cenarios ja validados, para detetar regressoes
depois de cada alteracao. Cada cenario procura no registo do aparelho
(`.pio/device-logs`) as linhas geradas pelas suas acoes.

## Pre-requisitos
1. Servidor do emulador a correr: `node tools/emulador/server.js` (porta 4181).
2. Aparelho ligado a ponte: `POST /device/connect` com `{"port":"COM7","boot":false}`.
3. Wi-Fi guardado no aparelho (o cenario Tempo e Mercado precisam de rede).
4. Aparelho no Menu antes de correr.

## Como correr
```
python tests/regressao/regressao_device.py            # todos os cenarios
python tests/regressao/regressao_device.py tempo sd   # so alguns
```
Saida: PASS/FAIL por cenario, e relatorio em `tests/regressao/resultados/<data-hora>.md` (e `.json`).
Codigo de saida 1 se houver alguma falha.

## Cenarios
| Cenario | O que valida | PASS quando |
|---|---|---|
| `arranque` | o aparelho esta vivo | batimentos `@@HB` e nenhum pânico |
| `sd` | o microSD monta | pelo menos 3 frequencias `montado, tipo` e nenhuma `falhou` |
| `sd_escrita` | escrita de 4 KB com SHA-256 | `@@SDOK <bytes>` e nenhum `@@SDERR` |
| `tempo` | previsao IPMA pelo proxy publico | `Lisboa:` e pedidos com 200 |
| `sabemos` | feed RSS pelo proxy publico | pedido com 200 e nenhum `Sem memoria` |
| `mercado` | pesquisa `intc` pelo proxy publico | pedido com 200 e nenhum `Sem memoria para o pedido` |

## Notas
- `sd_escrita` escreve `/regressao.bin` no microSD (ficheiro de teste, sobrescrito a cada corrida).
- Os cenarios usam teclas remotas; se o aparelho estiver noutro ecra, o cenario pode falhar. Volta ao Menu e repete.
- Dados de teste deterministas em `dados/teste-4k.bin` (gerado com seed fixa).
- Acrescentar um cenario: funcao `cenario_<nome>(_)` que devolve `(ok, detalhe)` e uma entrada em `CENARIOS`.
