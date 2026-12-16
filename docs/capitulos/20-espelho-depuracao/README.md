# Capitulo 20 - Espelho de depuracao e emulador

[Anterior](../19-wifi-csi/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../21-som-alertas-redes/README.md)

## O que vai aprender

Ver no computador, ao mesmo tempo, o ecra do Cardputer real, os seus
registos e o **emulador** (o mesmo firmware compilado para o PC). Vai usar
este setup para encontrar erros que so acontecem no aparelho: falta de
memoria, reinicios, cartao microSD que nao responde e certificados HTTPS.

![Fluxo do espelho de depuracao](../../imagens/20-espelho-depuracao.svg)

*Figura 20.1: o aparelho envia o ecra e os registos pela porta serie; o servidor junta-os ao emulador no browser.*

## 1. Duas formas de ver o mesmo firmware

| | Emulador | Espelho do aparelho |
| --- | --- | --- |
| Onde corre | no PC (`emulator_server.exe` ou `emulator_mesh.exe`) | no Cardputer, firmware `cardputer-os-debug` ou `cardputer-adv-debug` |
| Hardware | simulado: ecra, teclado, Wi-Fi, microSD, CSI, malha Meshtastic | real |
| Rede | respostas de demonstracao | Internet real |
| Bom para | desenho, navegacao, capturas para o livro | memoria, tempo, radio, cartao |

O emulador compila `CardputerOS.cpp` e os modulos **sem alteracoes**; so as
bibliotecas de hardware sao trocadas por versoes falsas em `tests/host`.
O espelho usa o firmware real com um modulo extra,
[DebugMirror.cpp](../../../CardputerOS/DebugMirror.cpp), ativado pela flag
`CARDPUTER_DEBUG_MIRROR` nos ambientes `cardputer-os-debug` (Lite
experimental) e `cardputer-adv-debug` (Mesh Kit, com Meshtastic; ver o
[capitulo 16](../16-mesh-kit/README.md)).

## 2. Montar o setup

```powershell
# 1. Gravar o firmware de depuracao (porta do aparelho, por exemplo COM7)
pio run -e cardputer-os-debug -t upload --upload-port COM7

# 2. Compilar o emulador e arrancar o servidor
tests\host\Build-Emulator.ps1
$env:EMULATOR_PORT = 4181
node tools\emulador\server.js
```

Abra `http://localhost:4181/`. A parte de cima mostra o emulador; em
**Dispositivo real** escolha a porta e prima **Ligar**. Se a pagina mostrar
erros 404 em `/device/ports`, esta aberta num servidor antigo (por exemplo
na porta 4180): use a porta do servidor novo ou reinicie-o.

Se o ficheiro do emulador estiver bloqueado por outro servidor aberto, pode
usar outro binario com `EMULATOR_EXE`:

```powershell
$env:EMULATOR_EXE = "C:\temp\emu2.exe"; node tools\emulador\server.js
```

**Duas variantes e skins.** `Build-Emulator.ps1 -Variant mesh` compila
tambem o emulador do Mesh Kit (`emulator_mesh.exe`, ou `EMULATOR_MESH_EXE`).
Na pagina, **Firmware simulado** troca entre as variantes sem reiniciar o
servidor (`POST /variant`), **Skin** muda a caixa (ADV branco ou grafite) e
**CAP encaixado** desenha o Cap LoRa-1262, o Cap CC1101 ou nenhum, e poe a
simulacao igual (so um CAP de cada vez). O capitulo 16 mostra o Mesh Kit e o
capitulo 23 o Cap CC1101.

## 3. O protocolo do espelho

O aparelho escreve linhas que comecam por `@@` na mesma porta serie dos
registos. O servidor separa-as do texto normal:

| Linha | Sentido | Significado |
| --- | --- | --- |
| `@@INFO {...}` | aparelho para PC | tamanho do ecra e versao |
| `@@BOOT {...}` | aparelho para PC | motivo do ultimo reinicio |
| `@@FB`, `@@FR`, `@@FE` | aparelho para PC | inicio, linhas e fim de uma imagem do ecra |
| `@@HB {...}` | aparelho para PC | batimento: memoria livre, maior bloco, ecra atual |
| `@@EV tipo dados` | aparelho para PC | evento (por exemplo, abrir uma app) |
| `@@KEY x`, `@@SPECIAL ENTER` | PC para aparelho | carregar numa tecla a partir do browser |
| `@@MIRROR 1/0`, `@@FRAME` | PC para aparelho | ligar o espelho, pedir imagem completa |
| `@@SDDIAG` | PC para aparelho | diagnostico do microSD |
| `@@REBOOT` | PC para aparelho | reiniciar |

Os eventos de tecla nunca mostram letras nem digitos: enviam apenas `*`,
porque podem fazer parte de um nome de rede, de uma palavra-passe ou de uma
pesquisa. Enter, Backspace e as teclas de navegacao continuam visiveis.

O espelho reserva cerca de 65 KB de RAM para a imagem. `@@MIRROR 0` e
**Desativar debug** libertam essa reserva; `@@MIRROR 1` volta a cria-la.
Uma sessao USB que desapareca sem desligar tambem a liberta ao fim de cinco
segundos.

So as linhas do ecra que mudaram sao enviadas, para caber na velocidade da
porta serie. Os registos usam niveis `[I]`, `[W]` e `[E]`; o painel do
browser filtra-os e destaca os erros.

```mermaid
sequenceDiagram
    participant A as Cardputer
    participant S as server.js
    participant B as Browser
    A->>S: @@FB / @@FR / @@FE (imagem)
    A->>S: [E] registos e @@HB
    S->>B: SSE /events
    B->>S: POST /device/send (tecla)
    S->>A: @@KEY a
```

## 4. Casos reais encontrados com o espelho

**Sabemos reiniciava ("Stack canary watchpoint").** O registo de arranque
mostrava `reinicio anormal (PANIC) no ecra Sabemos`. A tarefa de rede
guardava a lista de noticias na pilha. Passou a usar memoria dinamica
(`new (std::nothrow)`), a pilha subiu para 12 KB e o corpo do RSS e lido
com um limite de 32 KB, depois de verificar `ESP.getMaxAllocHeap()`.

**Erro de certificado no Sabemos.** O site mudou de autoridade (Google Trust
Services). A app passou a ter um pacote de raizes (GTS R1/R4, GlobalSign,
ISRG X1/X2), verificado com `openssl`. Se o servidor responder `429`, a app
explica que o site limitou os pedidos, em vez de mostrar um erro generico.

**microSD indisponivel.** `@@SDDIAG` mede a linha MISO e tenta montar o
cartao de 400 kHz a 25 MHz:

```text
[I] sd-diag: MISO livre pull-up=1 pull-down=0; com CS=0: 128/128 bits a 1
[I] sd-diag: cartao responde (0xFF com CS ativo)
[I] sd-diag: 20000000 Hz -> montado, tipo 2, 30436 MB, livre 30310 MB
```

Com `0/128` o cartao nao responde: desligue o aparelho no interruptor (a
bateria mantem o cartao alimentado num reinicio) e volte a inserir. Depois
de uma falha, o firmware espera 15 s antes de nova montagem automatica
(`SdBus`), e um pedido do utilizador (`R`) tenta de novo a 4 MHz.

## 5. Capturas para o livro

As capturas deste livro (pasta `docs/imagens/ecras`) foram tiradas no
emulador, com o firmware real e dados de demonstracao. A pagina desenha cada
letra numa grelha de 6 x 8 pixeis, como a fonte do aparelho. No painel do
aparelho real, o botao **Guardar PNG** grava a imagem do espelho. O comando `CSI still|move|line` gera os
pacotes do capitulo 19.

![Launcher no emulador](../../imagens/ecras/menu-1.png)

*Figura 20.2: launcher capturado no emulador, pagina 1.*

![Segunda pagina do launcher](../../imagens/ecras/menu-2.png)

*Figura 20.3: pagina 2 com Definicoes, Wi-Fi CSI, GPS e Mercado (variante experimental).*

## 6. Limites

- O espelho abranda um pouco o aparelho (envio pela porta serie); nao use
  `cardputer-os-debug` no dia a dia.
- Reiniciar ou gravar firmware novo apaga as credenciais que o Wi-Fi tem em
  RAM; as redes do cofre cifrado (capitulo 21) continuam no microSD.
- O emulador nao mede tempo real de radio nem memoria do ESP32-S3: um erro de
  memoria so aparece no aparelho.
- No Windows, a porta pode ficar ocupada por outra janela; feche-a antes de
  gravar.

## 7. Exercicios

**Basico:** ligue o espelho e abra tres apps. Identifique no registo a linha
`@@EV` de cada abertura.

**Intermedio:** peca `@@SDDIAG` com e sem cartao e compare os resultados.

**Projeto:** acrescente um campo ao `@@HB` (por exemplo, a temperatura do
chip) e mostre-o no painel do browser.

**Checkpoint:** explique porque um erro de pilha so aparece no aparelho e nao
no emulador, e o que mostra o registo `@@BOOT`.

## Fontes para continuar

- [Server-Sent Events (MDN)](https://developer.mozilla.org/docs/Web/API/Server-sent_events).
- [Motivos de reinicio no ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/misc_system_api.html).
- [Capitulo 12: diagnosticar e evoluir](../12-diagnostico-evolucao/README.md).

[Anterior](../19-wifi-csi/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../21-som-alertas-redes/README.md)
