# Cardputer OS: firmware de depuracao, 18 dez 2026 (09:43)

Imagem: `firmware-debug-2026-12-18-0943.bin` (2455616 bytes), grava-se em 0x10000 (app).
Ambiente: `cardputer-adv-debug` (com espelho de depuracao e comandos @@).
SHA-256: `dcfde3ba25517cfcc8a5776e48e48cd5e6cbe51f84f223cd7150bb053b810f9e`

## Novidades
- **Microsd: montagem corrigida.** A reserva de 36 KB para Wi-Fi ocupava o maior bloco contiguo, e a montagem falhava com `0x101` (sem memoria). Agora a reserva so e libertada durante a montagem e volta a criar-se depois. Validado: `sd-diag` monta a 400 kHz-25 MHz (tipo 3).
- **Escrita no microSD validada** (4 KB, SHA-256 confirmado pelo aparelho): `@@SDRESET`, `@@SDPUT`, `@@SDDATA`, `@@SDEND`.
- **App Processos** (tecla `k`): memoria livre, maior bloco, estado do Wi-Fi e uma linha por processo do micro-kernel. `W` liberta o Wi-Fi, `R` atualiza, Backspace volta ao menu.
- **Micro-kernel, fase 1:** contabilidade de heap por processo (`@@PROC`), orcamento da Sabemos (40 KB), linha de memoria no registo (`mem: ...`).
- **Feeds pelo proxy publico:** Sabemos, Tempo, Mercado e Pesquisa usam `http://calatolo.sabemos.app` (HTTP, porta 80). A Sabemos recebeu 200 com 15,7 KB.

## Correcoes
- Backspace na app Processos volta ao menu (o despacho de teclas engolia a tecla).
- Chave do cofre Wi-Fi guardada como texto hexadecimal (persiste apos reinicio).
- Meshtastic desligado por defeito (`mesh_on` sem valor = desligado).

## Known issues
- **Interceção do heap (micro-kernel fase 2) desligada.** Causava `multi_heap_free: head != NULL` ao abrir a Sabemos. Codigo mantido atras da flag `CARDPUTER_MK_INTERCEPT`, fora desta build.
- **Palavra-passe Wi-Fi guardada invalida** (`4WAY_HANDSHAKE_TIMEOUT`). E preciso escrever a rede outra vez no aparelho (tecla `W`).
- Mercado e Pesquisa com o proxy publico: ainda nao validados no aparelho.
- Ambiente `cardputer-st` falha em `AppCatalog.cpp` (`CreateProcess`). Usar `cardputer-adv-debug`.
- Build de producao (sem espelho) ainda nao medida.

## Como reproduzir
- Codigo: commit `22f47b5ea2` (inclui a correcao do SD em `CardputerOS/SdBus.h`).
- Compilar: `pio run -e cardputer-adv-debug`.
