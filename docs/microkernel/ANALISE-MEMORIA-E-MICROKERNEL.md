Written for: engenheiros do projeto Cardputer OS que vao implementar o micro-kernel.

# Analise de memoria e proposta de micro-kernel

## 1. Medicoes (firmware de depuracao, aparelho real, 17 dez 2026)

| Situacao | Heap livre | Maior bloco contiguo | Notas |
|---|---|---|---|
| Menu, mirror ativo, arranque limpo (22:04) | 72,6 KB | 59,4 KB | estado saudavel |
| Menu, depois de ligar o Wi-Fi / SD (22:10) | 30,8 KB | 18,4 KB | Sabemos aberto |
| Menu, depois de transferencias SD falhadas (22:15-22:21) | 11,6 - 78 KB (oscila) | 7,7 KB | interface bloqueada ate 1 s |

Limites observados no firmware:
- Wi-Fi precisa de cerca de 28 KB de bloco contiguo para arrancar (`WIFI_START_MIN_BLOCK`).
- TLS (mbedTLS) aloca buffers de 16 KB de entrada e saida; com 8 KB (build de teste) ainda falhou por heap total baixo (`esp-sha: Failed to allocate buf memory`).
- A transferencia de SD precisa de bloco contiguo para o FAT e para o buffer de escrita; com 7,7 KB a montagem e a escrita falham ou ficam sem resposta.

## 2. Causa raiz

1. **Tudo corre no mesmo espaco de memoria.** O Meshtastic, o espelho de depuracao (~65 KB de copia do ecra), o lancador, a app ativa e o Wi-Fi/TLS disputam o mesmo heap. Nao ha fronteira nem orcamento por processo.
2. **Fragmentacao.** Alocacoes pequenas e longas (strings, buffers de frames, filas do Meshtastic) partem o heap. O maior bloco cai para 7-18 KB mesmo quando o total livre parece aceitavel.
3. **Sem escalonador.** Cada app e um bloco de codigo com `loop()` proprio; uma app bloqueada (ex.: esperar Wi-Fi) bloqueia o ciclo inteiro (`ciclo: interface bloqueada 1015 ms`).
4. **Particoes fixas.** So existe uma app externa (OTA_1, 3,2 MB) e o OS (OTA_0). Qualquer "app independente" partilha o mesmo heap quando corre.

## 3. Proposta: micro-kernel leve (fase 1, sem tocar em bootloader nem particoes)

Objetivo: um nucleo pequeno que arbitra CPU, memoria e mensagens entre processos. Nao substitui o FreeRTOS: usa-o como base.

### 3.1 Componentes

- **Gestor de memoria por regioes (`mk_mem`)**: pools de tamanho fixo (32, 256, 1024, 4096 B) alocados no arranque, mais uma regiao de "bloco grande" reservada para Wi-Fi/TLS/SD. Cada processo recebe um orcamento (`max_heap_kb`) e nao pode ultrapassa-lo. Sem fragmentacao nos pools.
- **Processos (`mk_proc`)**: cada app vira um processo com `init()`, `step()` (nao bloqueante) e um orcamento de memoria. Um processo nao chama `delay()`; o estado passa por uma maquina de estados.
- **Escalonador (`mk_sched`)**: round-robin com prioridades (teclado > ecra > rede > fundo). Tarefas longas (HTTP, SD) correm numa tarefa FreeRTOS separada com o seu bloco reservado, e devolvem resultado por mensagem.
- **IPC (`mk_msg`)**: fila de mensagens por processo (tamanho fixo, 32 B). Teclado, ecra, SD e rede comunicam so por mensagens.
- **Monitorizacao**: `@@PROC` (lista de processos, heap usado, orcamento, maior bloco) e `@@MEM` (pools e fragmentacao) no protocolo do espelho.

### 3.2 Fases

1. **Medir e limitar (sem mudar apps).** Instrumentar `MemoryManager` com contagem por etiqueta e maior bloco; adicionar `@@MEM`. Sem risco para o aparelho.
2. **Reservar bloco grande no arranque.** Alocar um bloco de 40 KB para Wi-Fi/TLS antes do Meshtastic e reservar a copia do espelho no mesmo bloco. Verificar no aparelho que o Wi-Fi arranca com o Meshtastic ativo.
3. **Processos de teste.** Implementar `mk_proc` e `mk_sched` e correr duas apps simples (Sensores e Sobre) como processos. Validar no aparelho: heap, maior bloco, teclado sem bloqueios.
4. **Transferencia SD como processo.** O envio de ficheiros (`@@SDPUT`) passa a processo de fundo com bloco reservado; resolve o bloqueio atual.
5. **Apps como modulos (fase 2).** So depois das fases 1-4: cada app externa corre no OTA_1 com o mesmo contrato de processo. Exige decisao sobre particoes (ver `docs/...` e a opcao B do plano de modulos).

### 3.3 Criterios de aceitacao por fase

- Fase 1: `@@MEM` mostra os pools; nenhuma regressao no Menu.
- Fase 2: Wi-Fi arranca com Meshtastic ativo; maior bloco livre >= 28 KB em repouso.
- Fase 3: duas apps correm; nenhuma `interface bloqueada` > 100 ms em uso normal.
- Fase 4: `sd_put.py` envia 4 KB e 2 MB com SHA-256 valido, com o Meshtastic ativo.

### 3.4 Riscos e limites

- Reescrever o OS inteiro de uma vez e inviavel e arriscado; por isso as fases sao incrementais e cada uma deixa o firmware a arrancar.
- Meshtastic e pesado (filas, criptografia, LoRa). Pode ser necessario tira-lo do heap principal ou correr so quando o utilizador o ativa.
- A memoria total e fixa (~177 KB internos, sem PSRAM). O micro-kernel organiza o que existe; nao cria memoria nova.
- Qualquer alteracao de particoes ou bootloader continua sujeita a recuperacao validada (backup em `scratch\backup-full`).

## 4. Estado atual e proximo passo

- A transferencia SD (`tools/sdput/sd_put.py`) funciona na fase de protocolo, mas parou sem `@@SDACK` porque o heap caiu para 11,6 KB com maior bloco de 7,7 KB.
- Proximo passo recomendado: **fase 1** (instrumentar memoria e expor `@@MEM`), que nao altera comportamento e da os numeros para as fases seguintes.
