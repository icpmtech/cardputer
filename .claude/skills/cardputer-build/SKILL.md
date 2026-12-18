---
name: cardputer-build
description: Compilar o firmware do Cardputer OS de forma incremental (PlatformIO). Usar sempre que for preciso compilar; so fazer build completo se o utilizador pedir explicitamente.
---

# Build do Cardputer (incremental por omissao)

## Regras
1. **Compilar sempre de forma incremental**, com o ambiente de depuracao:
   `pio run -e cardputer-adv-debug`
   (pio em `%USERPROFILE%\.platformio\penv\Scripts\pio.exe`).
2. **Build completo so se o utilizador pedir** (palavras como "full", "completo", "do zero", "limpa").
3. **Nunca limpar** a pasta `.pio/build/cardputer-adv-debug` (nem `pio run -t clean`, nem "Clean" da IDE). Limpar obriga a recompilar ~1100 ficheiros (~20 min).
4. **Nao alterar `platformio.ini`** no ambiente `cardputer-adv-debug` (flags, build_src_filter). Qualquer alteracao de flags tambem forca build completo. Experiencias vao para `cardputer-adv-intercept`.
5. **Um build de cada vez.** Nunca lancar dois `pio run` em paralelo na mesma pasta (corrompe os ficheiros `.d`).
6. **Correr em background** (`run_in_background`) e esperar a notificacao; nao fazer polling.

## Verificar que foi incremental
Depois do build, contar os ficheiros recompilados:
```
grep -ac "^Compiling" <log>
```
- Alteracao de um `.cpp`: esperado **1 a 20** ficheiros, 2 a 3 min.
- Alteracao de um cabecalho muito incluido (ex.: `SdBus.h`): esperado ate ~50 ficheiros.
- Centenas de ficheiros sem o utilizador ter pedido full: **parar e reportar** antes de continuar.

## Gravar so a app
Gravar apenas a app em 0x10000 (nunca bootloader 0x0, nunca tabela 0x8000, nunca NVS 0x9000, nunca LittleFS 0x670000):
```
esptool.py --chip esp32s3 --port COM7 --baud 921600 --before default_reset --after hard_reset write_flash 0x10000 <bin>
```
Confirmar `Hash of data verified`. Usar o `.bin` com data/hora mais recente em `.pio/build/cardputer-adv-debug/` (nome `firmware-cardputer-adv-debug-*.bin`, exceto `factory`).

## Porta COM7
Antes de gravar, a porta tem de estar livre: desligar a ponte pela API (`POST /device/disconnect`) e so terminar processos que sejam claramente da ponte ou do servidor do projeto (`tools/emulador/server.js`, `serial_bridge.py`). Nao usar pesquisas largas por `server.js` ou `python`.
