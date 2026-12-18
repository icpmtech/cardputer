Written for: quem retoma o trabalho do micro-kernel, a fase 3 e a fase 4 (e a app Voz).

# Passagem de trabalho: micro-kernel e fases 3 e 4

Estado a 18 dez 2026 (ultima sessao). Ler com `PLANO.md` (estado por fase) e `ANALISE-MEMORIA-E-MICROKERNEL.md` (medicoes).

## Regras de trabalho (obrigatorias)
- **Build incremental por omissao**: `pio run -e cardputer-adv-debug`. Ver `.claude/skills/cardputer-build/SKILL.md`.
- **Build completo so com pedido explicito** do utilizador. Limpar a pasta de build obriga a recompilar ~1 100 ficheiros.
- **Um build de cada vez.** Nunca dois `pio run` em paralelo na mesma pasta: corrompe os `.d` (aconteceu varias vezes).
- **Nao mexer no `platformio.ini`** do ambiente de depuracao sem necessidade: qualquer alteracao de flags ou filtros forca build completo. Ficheiros novos entram nos dois `build_src_filter` (ja acontece com `Processes.cpp`, `NetService.cpp`, `Voice.cpp`).
- **Gravar so a app** em 0x10000. Nunca 0x0 (bootloader), 0x8000 (tabela), 0x9000 (NVS), 0x670000 (LittleFS) sem autorizacao explicita.
- **Porta COM7**: desligar a ponte pela API (`POST /device/disconnect`); terminar so processos da ponte e do servidor do projeto.
- **Validacao so no aparelho** marca `[x]` no plano. Compilar nao e validar.

## Estado do codigo
| Peca | Estado |
|---|---|
| Micro-kernel fase 1 (`MicroKernel`, `@@PROC`, orcamento Sabemos 40 KB) | validado |
| App Processos (tecla `k`) | validada |
| Fase 2 (interceção do heap com `_malloc_r` etc.) | validada pelo utilizador (18 dez 2026) |
| Fase 3, rodada 1: `NetService` (tarefa HTTP + filas + processo `net` 48 KB) | escrita; build falhou por dependencias em falta; **por compilar e validar** |
| Fase 3, rodadas 2-3 (Sabemos, Tempo, Mercado, Pesquisa passam pelo servico) | por fazer |
| Fase 4 (libertacao automatica ao fechar app, teste 20 aberturas) | por fazer |
| App Voz rodada A (UI: contactos, chamada, icones verde/vermelho, guardar/apagar contactos em NVS) | escrita; **por compilar e validar no aparelho** |
| App Voz rodada B (LoRa de voz com RadioLib + codec2) | por fazer; precisa de 2 aparelhos para validar de ponta a ponta |
| Janela modal de Wi-Fi no Mercado | escrita; por validar |

## Decisoes tomadas
- **Wi-Fi nao arranca por falta de bloco contiguo** (maior bloco 18 KB < 28 KB). Causa encontrada: a copia do ecra do espelho (~65 KB) fragmenta o heap. Correcao escrita: pausar o espelho sempre antes de ligar o Wi-Fi (`Sabemos.cpp`, `Tempo.cpp`). Por validar no aparelho.
- **Reserva de 36 KB para Wi-Fi**: libertada durante a montagem do SD (`SdBus.h`) e durante os pedidos do Mercado; volta a criar-se depois. Quando falha, o Wi-Fi nao tem bloco.
- **Servico HTTP (fase 3)**: so `http://` (o proxy publico `calatolo.sabemos.app` trata do HTTPS). A tarefa so e criada no primeiro pedido, para nao gastar stack no arranque.
- **Proxy publico**: `http://calatolo.sabemos.app` (porta 80, sem TLS no aparelho). Allowlist em `tools/emulador/proxy-hosts.txt`.
- **App Voz**: o Cap LoRa-1262 e o mesmo rádio do Meshtastic; a app so corre com o Meshtastic desligado (modo instalador). O MISO do SD e partilhado com o conector dos CAPs: validar o SD depois de qualquer uso do rádio.
- **Meshtastic desligado por defeito** (`mesh_on` sem valor = desligado).

## Problemas conhecidos
- Build completo e incremental: a pasta de build do ambiente de depuracao ja foi limpa pela IDE varias vezes. Se voltar a recompilar centenas de ficheiros sem pedido, parar e reportar.
- Palavra-passe Wi-Fi guardada: o router rejeita-a (`4WAY_HANDSHAKE_TIMEOUT`); e preciso escrever a rede de novo no aparelho.
- Chave do cofre Wi-Fi: ja foi recriada varias vezes apos reinicio. Verificar que e lida (nao aparece `nova chave do cofre criada`) depois de um reinicio.
- Ambiente `cardputer-st` falha em `AppCatalog.cpp` (`CreateProcess`). Usar `cardputer-adv-debug`.
- Testes de regressao: `tests/regressao/regressao_device.py`. Os cenarios `tempo`, `sabemos` e `mercado` falharam por falta de Wi-Fi (ver acima).

## Proximos passos, pela ordem
1. **Build completo em curso (limpo, sem cadeias)**: quando terminar, verificar `SUCCESS` e o numero de ficheiros.
2. **Gravar a app** em 0x10000 (com a ponte libertada).
3. **Validar o Wi-Fi**: `@@MEM` / `mem:` no registo; `Wi-Fi` deve arrancar (`ligado automaticamente`). Correr `tests/regressao/regressao_device.py`.
4. **Validar a app Voz (rodada A)**: menu `z`, contactos, `N` criar, `X` apagar, `T` transporte, `Enter` ligar (verde) e desligar (vermelho); reiniciar e confirmar que os contactos ficam.
5. **Fase 3, rodada 2**: Sabemos e Tempo pedem dados ao `NetService` em vez de `httpsGet` direto. Teste: regressao `sabemos` e `tempo`.
6. **Fase 3, rodada 3**: Mercado e Pesquisa pelo `NetService`. Teste: regressao `mercado`.
7. **Fase 4**: ao fechar uma app, o kernel liberta os blocos do processo. Validar abrir e fechar a Sabemos 20 vezes sem subida de memoria (`@@PROC` antes e depois).
8. **Voz rodada B**: LoRa de voz com RadioLib e codec2, com Meshtastic desligado. Validar o SD antes e depois.

## Onde esta cada coisa
- Kernel: `CardputerOS/MicroKernel.h/.cpp`
- Servico HTTP: `CardputerOS/NetService.h/.cpp`
- App Processos: `CardputerOS/Processes.h/.cpp`
- App Voz: `CardputerOS/Voice.h/.cpp`
- SD: `CardputerOS/SdBus.h`
- Wi-Fi e memoria: `CardputerOS/MemoryManager.h/.cpp`, `CardputerOS/Sabemos.cpp`
- Proxy: `tools/emulador/server.js`, `tools/emulador/proxy-hosts.txt`
- Regressao: `tests/regressao/`
- Plano: `docs/microkernel/PLANO.md`
