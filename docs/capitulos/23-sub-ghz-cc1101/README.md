# Capitulo 23 - Sub-GHz com o Cap CC1101

[Anterior](../22-galeria-ecras/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../24-apps-catalogo/README.md)

## O que vai aprender

Transformar o Cardputer ADV num pequeno **analisador de espectro** abaixo de
1 GHz com o [Cap CC1101](https://docs.m5stack.com/en/cap/Cap_CC1101): ver os
sinais de comandos de garagem, sensores e campainhas, escolher a antena
certa para cada faixa e perceber as contas que o radio faz por dentro.

![Cardputer, CC1101 e as tres antenas](../../imagens/23-sub-ghz.svg)

*Figura 23.0: o Cardputer pede o RSSI ao CC1101 por SPI; o comutador escolhe o filtro da antena.*

A app **Sub-GHz** existe nas duas variantes do OS (Lite e Meshtastic) e no
emulador, com uma skin propria. **So recebe: nunca transmite.** Medir a
potencia de um sinal e legal; emitir nestas faixas tem regras por pais.

## 1. O que ha abaixo de 1 GHz

| Faixa | Para que serve (na Europa) |
| --- | --- |
| 315 MHz | Comandos e sensores feitos para os EUA e a Asia |
| 433,05 a 434,79 MHz | Comandos de portao e de carro, estacoes meteorologicas, campainhas |
| 863 a 870 MHz | Sensores, alarmes, LoRa e Meshtastic na Europa |
| 902 a 928 MHz | O mesmo que 868, mas nas Americas |

Estes aparelhos emitem quase sempre em **OOK** (liga e desliga a portadora)
durante uma fracao de segundo. Para os ver nao e preciso descodificar nada:
basta medir a **potencia recebida** (RSSI, em dBm) em cada frequencia,
muitas vezes por segundo.

O dBm e logaritmico: -100 dBm e ruido de fundo, -60 dBm e um sinal claro e
-40 dBm e um emissor muito perto. Cada 10 dB e dez vezes mais potencia.

## 2. O equipamento

O Cap CC1101 encaixa no topo do Cardputer ADV, no mesmo sitio do Cap
LoRa-1262 do capitulo 16. Tem um radio CC1101 (300 a 928 MHz), um leitor
NFC (que esta app nao usa) e um conector RP-SMA. O kit traz tres antenas:

| Antena | Comprimento de 1/4 de onda | Faixas na app |
| --- | --- | --- |
| 868 MHz (serve 915) | cerca de 8,6 cm | 868 (863-870), 915 (902-928), 779-928 |
| 433 MHz | cerca de 17,3 cm | 433 (430-440), 387-464 |
| 315 MHz | cerca de 23,8 cm | 315 (310-320), 300-348 |

O quarto de onda calcula-se com `75 / f` (f em MHz, resultado em metros):
quanto mais baixa a frequencia, maior a antena. Uma antena errada nao
estraga nada ao receber, mas perde 10 a 20 dB, e os sinais fracos
desaparecem.

**Troque de CAP e de antena sempre com o Cardputer desligado.**

### Ligacoes

Da pagina oficial do CAP:

| Sinal | Pino | Nota |
| --- | --- | --- |
| SCK / MOSI / MISO | G40 / G14 / G39 | O mesmo SPI do microSD |
| CS do CC1101 | G5 | O mesmo CS do Cap LoRa-1262 |
| GDO0 | G15 | Saida de dados do radio |
| RF_SW0 | G13 | Comutador de antena, por GPIO |
| RF_SW1 | GDO2 do CC1101 | Comutador de antena, por registo |
| CS do NFC | G6 | Fica em alto para o NFC nao responder |

O comutador escolhe o filtro de cada faixa:

| Antena | RF_SW0 | RF_SW1 |
| --- | --- | --- |
| 315 MHz | 0 | 1 |
| 433 MHz | 1 | 0 |
| 868/915 MHz | 1 | 1 |

O RF_SW1 nao e um pino do ESP32: e o pino GDO2 do proprio CC1101. Para o
por a 1 ou a 0, o codigo escreve no registo `IOCFG2` o valor `0x6F` (saida
fixa, invertida, ou seja alto) ou `0x2F` (baixo).

## 3. As contas do radio

O controlador [Cc1101.cpp](../../../CardputerOS/Cc1101.cpp) usa o
[RadioLib](https://github.com/jgromes/RadioLib), como o exemplo oficial, mas
as contas ficam em funcoes pequenas que os testes no PC verificam.

**Frequencia.** O CC1101 guarda a frequencia em 24 bits, em passos do
cristal de 26 MHz:

```text
palavra = f x 2^16 / 26 MHz
433,92 MHz -> 0x10B071      868,35 MHz -> 0x2165E8
315,00 MHz -> 0x0C1D8A      915,00 MHz -> 0x23313B
```

**RSSI.** O registo devolve um byte com sinal, em meios dB, com um desvio
de 74 dB:

```cpp
double rssiDbm(uint8_t raw) {
  const int value = raw >= 128 ? static_cast<int>(raw) - 256 : raw;
  return value / 2.0 - 74.0;
}
```

**Largura de banda.** A tecla `b` escolhe entre 58, 102, 203, 325 e
812 kHz. O registo `MDMCFG4` guarda um expoente E e uma mantissa M:

```text
BW = 26 MHz / (8 x (4 + M) x 2^E)
E=0 M=0 -> 812 kHz     E=1 M=1 -> 325 kHz     E=3 M=3 -> 58 kHz
```

Mais largura apanha um sinal mesmo que o ponto do varrimento nao caia em
cima dele; menos largura separa sinais proximos e baixa o ruido.

Um varrimento do Espectro, ponto a ponto:

```mermaid
flowchart LR
    Faixa[Faixa e antena escolhidas] --> Ponto[Proximo dos 120 pontos]
    Ponto --> Freq[Escrever FREQ e comutador]
    Freq --> Espera[Esperar cerca de 1 ms]
    Espera --> RSSI[Ler RSSI e converter em dBm]
    RSSI --> Pico{Maior que o pico?}
    Pico -->|sim| Guardar[Guardar pico]
    Pico -->|nao| Desenhar[Desenhar coluna]
    Guardar --> Desenhar
    Desenhar --> Fim{Ultimo ponto?}
    Fim -->|nao| Ponto
    Fim -->|sim| Cascata[Nova linha da cascata]
```

**Modo direto assincrono.** Para medir o RSSI, o radio fica a receber em
modo direto, sem pacotes. O `receiveDirect()` do RadioLib reescrevia o
`IOCFG2` e mudava a antena; o `receiveDirectAsync()` so mexe no GDO0, por
isso e o usado.

## 4. A app

Abra com a tecla `R` no menu. A primeira linha mostra a faixa, a largura, a
antena e o pico (`433 BW325k Ant433 P433.9...`); se a faixa pedir outra
antena, a linha fica amarela.

| Tecla | Acao |
| --- | --- |
| `a` | Diz a app qual antena esta enroscada (868, 433, 315); salta para uma faixa dela |
| cima / baixo | Faixa seguinte da mesma antena (na Sintonia: passo) |
| esquerda / direita | Cursor (na Sintonia: frequencia) |
| `v` | Espectro, Cascata, Sintonia |
| `f` | No Espectro ou na Cascata: introduz MHz e centra o zoom |
| `z` | Liga ou desliga o zoom em torno do cursor |
| `x` | Passo do cursor: 1, 5, 10 ou 20 pontos do varrimento |
| `p` | Cursor no pico |
| `b` | Largura de banda |
| `h` | Limpa picos e cascata |
| `k` | Abre a captura OOK na frequencia do cursor ou da Sintonia |
| `t` | Na Sintonia, ou no erro do CAP: teste de coluna a 1 kHz |
| `j` | Na Sintonia: seletor de modos de escuta |
| `-` / `=` | Volume da escuta e do teste da coluna |
| ENTER | Abre a Sintonia no cursor, ou tenta de novo se o CAP nao respondeu |
| Backspace | Volta ao menu, incluindo quando o CAP nao responde |

Ao introduzir uma frequencia, use ponto ou virgula, por exemplo `439.100`, e
prima Enter. Backspace apaga; com o campo vazio cancela. A janela tem 2 MHz
de largura e usa o filtro de 58 kHz; ao sair do zoom, repoe a largura anterior.
O cursor fica no ponto escolhido, salvo junto aos limites da faixa do chip,
onde a janela e ajustada e o ponto mais proximo e usado. O passo indicado em
`x` conta pontos do varrimento, nao kHz fixos: cada ponto depende da largura
da janela. Mudar de faixa ou antena sai do zoom. Escolher uma frequencia nao
troca a antena fisica; se for necessaria outra, a app apresenta um aviso.

Na linha superior, `P` indica a frequencia e o maior RSSI registado desde
`h`. Na linha do cursor, `P` e o pico desse ponto e `N` e a mediana dos
120 niveis do ultimo varrimento completo; antes disso `N --` indica que ainda
nao existe medicao. A mediana estima o fundo da faixa, nao e uma medida
calibrada de ruido. Um pico pode ser interferencia ou sinal anterior: limpe
com `h` e compare com e sem emissao autorizada antes de lhe atribuir uma
origem. `p` move o cursor para o pico guardado. A precisao depende da largura
da janela e do filtro; a cascata nao identifica modulacao nem descodifica
comandos.

### Gravar impulsos OOK (experimental)

Na cascata escolha a frequencia com o cursor, `p` ou `f`, e prima `k`.
Para esta primeira versao selecione a antena de 433 MHz e 430-440 MHz;
desligue o aparelho antes de trocar a antena fisica. Na pagina de gravacao:

1. Prima `r` e emita com o comando autorizado depois de iniciar a captura.
   Sao aguardados ate 10 segundos; `r` ou Backspace cancela.
2. O visor mostra a frequencia selecionada e o numero de impulsos. O limiar
   de disparo e 10 dB acima do RSSI medido ao iniciar; o registo de impulsos
   comeca apenas apos o disparo. Durante a espera sao mostrados RSSI e limiar;
   "RSSI subiu; sem pulsos OOK" nao confirma uma captura. Um sinal breve ou o
   inicio da primeira emissao pode perder-se; interferencia pode ser confundida
   com o comando.
3. Use `c` para percorrer as posicoes de 0 a 9 e prima `s` para guardar no
   microSD, ou `l` para ler uma posicao. `v` regressa ao espectro.

Os ficheiros `/radio/ook0.bin` a `/radio/ook9.bin` guardam a frequencia e
ate 382 duracoes e niveis de impulsos com verificacao de integridade.
Posicoes ocupadas nao sao substituidas. Erros de montagem, leitura, escrita,
integridade ou captura aparecem no ecra. A leitura nao identifica protocolo
nem prova que a captura esteja completa ou corresponda ao comando desejado;
uma nova captura substitui os dados apenas em memoria. Os dados sao sensiveis
e ficam sem encriptacao no cartao: proteja o microSD. O firmware nao
reproduz nem transmite os sinais captados; codigos variaveis nao sao
descodificados. A captura de impulsos nao esta simulada no emulador.

### Espectro

120 pontos na faixa (2 pixeis cada), com barras por nivel e o pico guardado
a amarelo. No aparelho cada coluna e desenhada assim que e medida, por isso
o ecra nao pisca.

![Espectro de 868 MHz](../../imagens/ecras/subghz-espectro.png)

*Figura 23.1: espectro de 863 a 870 MHz no emulador, com a antena de 868. O
cursor esta no sinal simulado de 868,35 MHz.*

### Cascata

Cada varrimento e uma linha, a mais recente em cima, de azul (fraco) a
vermelho (forte). Mostra sinais intermitentes que o espectro so apanha por
instantes. Ocupa 120 x 66 bytes, pedidos com `calloc` so quando a vista
abre.

![Cascata de 433 MHz](../../imagens/ecras/subghz-cascata.png)

*Figura 23.2: cascata de 430 a 440 MHz com a antena de 433: o comando
simulado de 433,92 MHz e a coluna quente.*

### Sintonia

Uma so frequencia: RSSI em barra e em historico, ruido de fundo e quantas
**rajadas** passaram 15 dB acima do ruido. O passo vai de 10 kHz a 10 MHz.
`o` alterna a escuta experimental NFM, WFM, OOK e desligada. O CC1101 fornece
dados digitais, nao amostras I/Q nem saida de audio FM: nao se garante voz
inteligivel. `t` testa a coluna separadamente, sem testar a rececao.

![Sintonia em 433,92 MHz](../../imagens/ecras/subghz-sintonia.png)

*Figura 23.3: Sintonia em 433,920 MHz: RSSI, antena indicada, ruido e
rajadas.*

**Experiencia.** Com a antena de 433, abra a Sintonia em 433,92 MHz e
carregue no comando do portao perto do Cardputer: o RSSI deve subir muito
acima do ruido (cerca de -100 dBm) e o contador de rajadas aumenta.

### App RF (apenas rececao)

No menu, `d` abre a app RF separada, que reutiliza o mesmo recetor e as vistas
de espectro, cascata e sintonia. Escolha a faixa com cima/baixo ou centre uma
frequencia com `f`. No espectro e na cascata, `-` e `=` ajustam o limiar
absoluto de -120 a -30 dBm em passos de 5 dB; o valor inicial e -80 dBm.
O pico so e indicado depois de uma leitura atingir esse limiar. Alterar o
limiar limpa os picos para que os resultados correspondam ao novo valor.
Valores mais baixos detetam sinais mais fracos, mas tambem mais ruido; o
RSSI nao identifica nem confirma a origem de um sinal.

Com `k`, a pagina OOK usa a frequencia selecionada e o mesmo limiar para
disparar a gravacao RMT. Escolha a antena correspondente a frequencia;
desligue o aparelho antes de a trocar fisicamente. A pagina aceita as faixas
de rececao 300-348, 387-464 e 779-928 MHz. A antena e o filtro do CAP
condicionam a sensibilidade real ao longo dessas faixas. `r` inicia ou
cancela a captura, `c` muda a posicao, `s` guarda, `l` le e `v` regressa.
`w` percorre o grafico de ate 32 impulsos por pagina, depois de capturar ou
ler; nao e uma visualizacao em tempo real. Na pagina OOK, `-` e `=` ajustam
o limiar antes de iniciar. Durante a captura nao podem ser alterados.

A captura continua experimental: o RMT so arranca depois do disparo por
RSSI e pode perder o inicio de um sinal curto. A onda e os ficheiros
`/radio/ookN.bin` nao provam que o sinal esteja completo; nao sao ficheiros
`.sub` e nao ha descodificacao KeeLoq, reproducao, transmissao ou jammer.
Ainda nao foi validada com captura real nem escrita real num cartao.

Na Sintonia, `j` abre o seletor: cima/baixo escolhe, ENTER confirma e
Backspace cancela. NFM, WFM e OOK usam os dados digitais do CAP e nao
garantem audio de voz. A opcao AM executa um teste de RSSI, sem audio;
primeiro desliga a escuta ativa. O atalho anterior `o` continua disponivel.

O projeto inclui um modelo matematico experimental de detecao de envelope
AM por RSSI, testado no PC com tons sinteticos amostrados a 8 kHz e RSSI
quantizado em passos de 0,5 dB. No aparelho, o teste faz ate 128 leituras
em 8 kHz, mostrando a duracao, o maior atraso, o numero de amostras iniciadas
mais de 25 us tarde e as que ultrapassaram o prazo de 125 us, alem da faixa
RSSI e do RMS do modelo. Se a leitura se atrasar muito, termina antes das 128.
ENTER repete; Backspace volta. E apenas um teste curto da temporizacao e da
variacao medida, nao uma captura ou reproducao de audio. O modelo pressupoe
amostras regulares que preservem a envolvente; ainda nao foi validado com
audio real. O CC1101 nao fornece saida de audio analogico e o comportamento
real do RSSI tem de ser medido antes de prometer escuta AM.
O [tutorial do Module CC1101 da M5Stack](https://docs.m5stack.com/en/arduino/projects/module/module_cc1101)
mostra comunicacao digital por pacotes com CoreS3; usa outro modulo e outros
pinos, e nao demonstra rececao de voz AM.

## 5. No firmware Meshtastic

A app tambem esta no ambiente `cardputer-adv`. Ha tres cuidados:

O mesmo firmware completo inclui Meshtastic para o LoRa-1262: instale-o uma
vez e troque de CAP com o aparelho e o cabo USB desligados, sem recompilar
nem voltar a gravar. Instale a antena adequada antes de ligar. A regiao e TX
do Meshtastic permanecem configuradas; com o CAP LoRa podem ocorrer emissoes
automaticas se TX estiver ativa. Para um teste sem emissao, desative TX com
o CAP removido e confirme o estado antes de o montar.

1. **O mesmo CS.** O Cap CC1101 e o Cap LoRa-1262 usam G5. Se o radio LoRa
   do Meshtastic estiver a responder, a app recusa ("Cap LoRa ligado: troque
   pelo CC1101.") e nunca fala com o SX1262.
2. **O GPS.** A UART do GPS do core usa G15 e G13, que no Cap CC1101 sao o
   GDO0 e o RF_SW0. Enquanto a app esta aberta o GPS fica parado; volta ao
   fechar.
3. **O barramento.** Cada acesso ao CC1101 usa o trinco `spiLock` do core,
   o mesmo do microSD.

O core do Meshtastic compila o RadioLib sem o CC1101
(`-DRADIOLIB_EXCLUDE_CC1101=1`); o `platformio.ini` tira essa opcao no
ambiente `cardputer-adv`.

Ao fechar a app, o CC1101 entra em suspensao. Ao voltar a abrir, o firmware
espera que o radio esteja pronto antes de enviar comandos SPI. Se nao
responder dentro do prazo, mostra `CC1101: SPI sem resposta.`; pode voltar a
tentar sem reiniciar.

No Lite, depois de usar o CC1101, o proximo acesso ao microSD volta a montar
o cartao: uma montagem anterior pode deixar de ler a pasta corretamente.
Antes de acordar o radio, o firmware fornece relogios com o CS do cartao
inativo para este libertar o MISO. Isto nao altera os ficheiros do cartao.

## 6. No aparelho real

Teste com o Cap CC1101 encaixado no Cardputer ADV, firmware `cardputer-adv`
(Meshtastic) e as tres antenas do kit.

**Arranque.** Antes de procurar o radio LoRa, o core le dois registos de
estado no CS G5 (`PARTNUM` e `VERSION`, so leitura). Com o Cap CC1101 o
registo diz `PARTNUM=0x00 VERSION=0x14`, o core regista "Cap CC1101 no lugar
do Cap LoRa: LoRa desligado" e segue sem radio LoRa. Sem esta verificacao,
cada tentativa SX1262 esperava 10 s pelo pino BUSY (G6, que neste CAP e o CS
do NFC) e o arranque demorava minutos. Com o Cap LoRa, o SX1262 nao responde
a estes registos e o arranque continua como antes.

**Um erro encontrado so no aparelho.** O `begin()` do controlador guardava o
trinco `spiLock` ate ao fim e chamava `tune()`, que o pede outra vez. O
trinco nao e recursivo e o aparelho parava. No emulador e no firmware Lite o
trinco esta vazio, por isso os testes no PC nao o apanharam. Agora o
`begin()` solta-o antes do `tune()`.

![Espectro de 868 MHz no aparelho](../../imagens/ecras/subghz-aparelho-868.png)

*Figura 23.8: espectro de 863 a 870 MHz no aparelho, antena de 868: ruido
real a cerca de -99 dBm.*

![Espectro de 433 MHz no aparelho](../../imagens/ecras/subghz-aparelho-433.png)

*Figura 23.9: depois de `a`, a faixa de 433 MHz: atividade em toda a faixa e
o pico a -79 dBm em 431,849 MHz.*

![Cascata de 433 MHz no aparelho](../../imagens/ecras/subghz-aparelho-cascata.png)

*Figura 23.10: a cascata da mesma faixa, varrimento a varrimento.*

![Sintonia em 433,92 MHz no aparelho](../../imagens/ecras/subghz-aparelho-sintonia.png)

*Figura 23.11: Sintonia em 433,920 MHz: -82 dBm com o ruido a -100 dBm, e
uma rajada contada.*

![Espectro de 315 MHz no aparelho](../../imagens/ecras/subghz-aparelho-315.png)

*Figura 23.12: antena de 315 MHz: dois grupos de sinais perto de 314 e
317 MHz, ate -83 dBm.*

Os valores dependem do local e da hora: repita o teste em casa e compare.

## 7. Testar sem aparelho: emulador e skin

As duas variantes do emulador (capitulo 20) simulam o CAP: ruido a cerca de
-100 dBm, um comando a 433,92 MHz, um sensor a 868,35 MHz e um portao a
315 MHz que emite metade do tempo.

Na pagina do emulador ha uma secao **Sub-GHz**:

| Botao | O que faz |
| --- | --- |
| R Sub-GHz | Abre a app (tambem no atalho das apps) |
| CAP presente | Encaixa o Cap CC1101 (desenho e simulacao) |
| CAP ausente | Desliga o CAP: a app explica e ENTER tenta de novo |
| a / v / p / b / h | As teclas da app |

Na variante Meshtastic, carregue antes em **Sem CAP** ou **Core parado**:
com o Cap LoRa "pronto", a app recusa, como no aparelho.

**Os dois CAPs na skin.** Na pagina, ao lado de **Skin** (caixa branca ou
grafite), o seletor **CAP encaixado** tem tres opcoes: Nenhum, Cap LoRa-1262
e Cap CC1101. Os dois CAPs usam o mesmo conector e o mesmo CS (G5), por isso
so um aparece de cada vez, e a escolha muda tambem a simulacao:

| CAP encaixado | Simulacao | App Sub-GHz |
| --- | --- | --- |
| Nenhum | CC1101 ausente (e, no Meshtastic, sem radio LoRa) | "CAP CC1101 nao responde." |
| Cap LoRa-1262 | Radio LoRa pronto (so no Meshtastic) | Lite: CC1101 ausente; Meshtastic: "Cap LoRa ligado: troque pelo CC1101." |
| Cap CC1101 | CC1101 presente, sem radio LoRa | Espectro, Cascata e Sintonia |

Os botoes **CAP presente**, **Regiao + radio** e **Sem CAP** tambem mudam o
CAP desenhado. Com o Cap CC1101, a antena desenhada segue a tecla `a` da app
(o emulador envia `subghzAntenna` no estado), e o CAP mostra `ANT 868`,
`ANT 433` ou `ANT 315`.

![Skin Sub-GHz com a antena de 868](../../imagens/ecras/skin-cc1101-868.png)

*Figura 23.4: Cap CC1101 com a antena de 868 MHz, a mais curta.*

![Skin Sub-GHz com a antena de 433](../../imagens/ecras/skin-cc1101-433.png)

*Figura 23.5: depois de `a`, a antena de 433 MHz e o pico de 433,92 MHz.*

![Skin Sub-GHz com a antena de 315](../../imagens/ecras/skin-cc1101-315.png)

*Figura 23.6: antena de 315 MHz, a mais comprida. Desenho esquematico, nao e
uma fotografia.*

![Caixa grafite com o Cap CC1101](../../imagens/ecras/skin-grafite-cc1101.png)

*Figura 23.7: a caixa e o CAP sao escolhas separadas: grafite com o Cap
CC1101 e a antena de 868 MHz.*

Pelo terminal, o comando `CC1101 present|missing` faz o mesmo que os botoes.

## 8. Como o codigo se liga

| Ficheiro | Papel |
| --- | --- |
| [Cc1101.h](../../../CardputerOS/Cc1101.h) / [Cc1101.cpp](../../../CardputerOS/Cc1101.cpp) | Pinos, contas puras, RadioLib no aparelho, sinais simulados no PC |
| [SubGhz.h](../../../CardputerOS/SubGhz.h) / [SubGhz.cpp](../../../CardputerOS/SubGhz.cpp) | Faixas, antenas, as tres vistas e as teclas |
| [MeshtasticApp.cpp](../../../CardputerOS/MeshtasticApp.cpp) | `beginExternalRadio`, `endExternalRadio`, `lockBus` |
| [RadioInterface.cpp](../../../src/mesh/RadioInterface.cpp) | `cc1101CapPresent()`: no arranque, salta o LoRa se o CC1101 responder |
| [subghz_test.cpp](../../../tests/host/subghz_test.cpp) | Testes no PC |

O codigo do aparelho so compila quando `ARDUINO` **e** `ESP_PLATFORM` estao
definidos (`CPOS_CC1101_HARDWARE`), porque o emulador tambem define
`ARDUINO`.

## 9. Validacao

`tests/host/run.ps1` compila e corre o
[subghz_test.cpp](../../../tests/host/subghz_test.cpp), que confere as
palavras de frequencia, a conversao do RSSI, o comutador de antena, o `GDO2`,
a largura de banda, as faixas por antena, o fluxo da app (pico em 868, `a`
para 433, as tres vistas) e o CAP ausente. O teste do emulador Mesh Kit
confirma que a app abre com o CAP e recusa com o Cap LoRa pronto.

## 10. Exercicios

**Basico:** com a antena de 433, encontre o pico do comando simulado no
emulador e leia a frequencia exata com `p`.

**Intermedio:** mude a largura de banda de 325 para 58 kHz no espectro de
433 MHz. O pico fica mais estreito ou mais largo? Porque?

**Projeto:** acrescente uma faixa nova (por exemplo 446 MHz, PMR) a
`PRESETS` com a antena de 433, e um teste em `subghz_test.cpp`.

**Checkpoint:** explique porque a app nao pode ligar o CC1101 com o Cap LoRa
encaixado, e porque o GPS tem de parar enquanto ela esta aberta.

## Fontes para continuar

- [Cap CC1101 (M5Stack)](https://docs.m5stack.com/en/cap/Cap_CC1101).
- [RadioLib](https://github.com/jgromes/RadioLib).
- [Datasheet do CC1101 (Texas Instruments)](https://www.ti.com/product/CC1101).
- [Capitulo 16: Mesh Kit](../16-mesh-kit/README.md) e
  [capitulo 20: emulador e espelho](../20-espelho-depuracao/README.md).

[Anterior](../22-galeria-ecras/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../24-apps-catalogo/README.md)
