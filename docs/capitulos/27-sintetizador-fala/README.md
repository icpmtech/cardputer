# Capitulo 27 - Sintetizador de fala e sons do Meshtastic

[Anterior](../26-voz/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../../../README.md#livro-aprender-cardputer)

## O que vai aprender

Gerar som sem guardar o som inteiro na memoria. Neste capitulo constroi um
**sintetizador de fala** minusculo, que transforma texto em audio bloco a bloco,
e liga-o as mensagens recebidas pelo Meshtastic. Vai ver como um bloco de 256
amostras e gerado, entregue ao altifalante e substituido pelo seguinte, e porque
isso cabe em cerca de 1,5 KB de RAM.

Vai tambem ver os **sons de interface** do Meshtastic (ficheiros WAV no
microSD) e o **ajuste de volume** com as teclas Fn.

> Estado: o codigo esta compilado, mas a leitura de voz ainda nao foi confirmada
> no aparelho. Os resultados descritos aqui sao o que o projeto faz, nao um teste
> feito pelo autor.

```mermaid
flowchart LR
    Msg[Mensagem Meshtastic] -->|texto| Sint[Sintetizador<br/>blocos de 256 amostras]
    Sint -->|um bloco de cada vez| Som[Altifalante]
    Fn[Teclas Fn] -->|= e -| Vol[Volume guardado]
    Vol --> Som
```

*Figura 27.0: o texto vira som bloco a bloco; o volume aplica-se a todos os sons.*

## 1. Gravar ou gerar?

Ha duas formas de o aparelho dizer alguma coisa:

| Abordagem | Como funciona | RAM | Limite |
| --- | --- | --- | --- |
| Ficheiro WAV | Le um ficheiro pre-gravado do microSD | Pequena (blocos de leitura) | So soa o que foi gravado antes |
| Sintetizador | Calcula cada amostra no momento | Pequena (dois ou tres blocos) | Voz robotica, pouco natural |

Os sons de interface (recebida, enviada) usam WAV, porque sao curtos e fixos.
A leitura de mensagens usa o sintetizador, porque o texto muda sempre.

## 2. Um som so existe enquanto e tocado

Um WAV de 3 segundos a 8 kHz e 16 bits ocupa 48 KB. O ESP32-S3 do Cardputer
nao tem PSRAM, por isso nao cabe guardar varios sons inteiros na RAM. A solucao
e **produzir o som em blocos**:

```
bloco A: a gerar amostras  -->  altifalante a tocar bloco B
bloco B: ja tocado, a reutilizar
bloco C: fila de espera
```

Cada bloco tem 256 amostras de `int16_t` a 8000 amostras por segundo, ou seja
32 ms de som e 512 bytes. Com tres blocos o total e 1,5 KB.

O altifalante toca cada bloco com `playRaw`. Esta funcao **nao copia** o buffer:
o bloco so pode ser reescrito depois de tocado. Por isso o codigo so entrega um
novo bloco quando a fila do altifalante tem menos de dois elementos
(`isPlaying(0) < 2`), e roda os tres buffers em ciclo.

> Experimente: aumente o numero de blocos para 16 e veja quanta RAM sobe. Depois
> reduza-o para 2 e oiça se o som falha. Com 2 blocos nao ha folga para a
> proxima escrita quando o processador demora a voltar ao ciclo.

## 3. Como se produz uma vogal

Uma vogal e um som com **tom** (as pregas vocais) filtrado pela boca. O
sintetizador faz as duas partes:

1. **Fonte**: um trem de pulsos a 120 Hz, um pulso por periodo. Para sons surdos
   (s, f) usa-se ruido.
2. **Filtro**: tres ressonadores em cadeia, cada um com uma frequencia central
   (formante F1, F2, F3). Cada ressonador e uma equacao de duas amostras
   anteriores:

```
y[n] = A * x[n] + B * y[n-1] + C * y[n-2]
```

Os coeficientes B e C definem o pico (a frequencia) e a largura. Para uma vogal
`a`, os formantes aproximados sao 800, 1300 e 2600 Hz; para `i`, 300, 2300 e
3000 Hz. Cada letra da tabela tem a sua duracao e amplitude.

```text
fonema  F1    F2    F3    duracao
a       800   1300  2600  110 ms
i       300   2300  3000   90 ms
s       ruido centrado em 5000 Hz, 90 ms
p, t, k explosao de ruido curta, 60 ms
```

A tabela fica na **flash** (`constexpr`), nao na RAM.

## 4. De texto a fonemas

Antes de sintetizar, o texto passa por uma normalizacao:

- Acentos sao trocados pela letra base (`a` com til vira `a`, `c` com cedilha vira `s`).
- `ch` vira um som de chiado; `h` e silencioso.
- `c` antes de `e` ou `i` soa como `s`; `g` antes de `e` ou `i` soa como `j`.
- Digitos soam como vogais diferentes (cada digito tem a sua vogal).
- Pontos e pontos de interrogacao criam uma pausa maior; espacos, pausa curta.

O limite e **160 caracteres**. Mensagens do Meshtastic sao curtas, por isso
isto chega. Texto mais longo e cortado.

> Experimente: escreva `chave` e `caixa` numa mensagem de teste. A primeira
> deve soar com chiado no inicio (`x`), a segunda com um `k` antes do `s`.

## 5. Ligar ao Meshtastic

O ecra Meshtastic tem duas teclas novas:

| Tecla | Acao |
| --- | --- |
| **O** | Ler a ultima mensagem recebida |
| Definicoes: **Audio Meshtastic** | Setas mudam entre NAO, SONS e VOZ. Em VOZ, cada mensagem recebida e lida em voz alta |

Quando a leitura automatica esta **ligada**, cada mensagem recebida e lida em
vez do som de aviso. A preferencia fica na NVS, por isso sobrevive a um
reinicio.

O codigo que decide isto esta em `CardputerOS/MeshUi.cpp`:

```cpp
if (Speech::enabled()) Speech::say(message.text);   // ler a mensagem
else MeshSounds::play(MeshSounds::Evento::Recebida); // som de aviso
```

Em `CardputerOS/CardputerOS.cpp`, a funcao `Speech::update()` corre no ciclo
principal, em qualquer ecra. Assim a leitura continua se o utilizador mudar de
app.

## 6. Sons de interface do Meshtastic

Alem da leitura, o Meshtastic tem dois sons curtos: **mensagem recebida** e
**mensagem enviada**. Estao em WAV, no microSD, numa pasta por lingua:

```
/sons/pt/recebida.wav
/sons/pt/enviada.wav
/sons/en/recebida.wav
/sons/en/enviada.wav
```

Os ficheiros sao PCM mono de 8 kHz e 16 bits. Se o ficheiro da lingua nao
existir, o aparelho usa o tom de reserva. As vozes foram geradas no PC com o
sintetizador do Windows (pt e en); nao ha vozes instaladas para espanhol e
frances, por isso essas linguas usam o tom de reserva.

A opcao **Sons Meshtastic** nas Definicoes liga ou desliga estes sons.

## 7. Volume com as teclas Fn

Os sons da interface seguem agora um volume unico:

| Combinacao | Acao |
| --- | --- |
| **Fn + =** (ou Fn + +) | Aumentar o volume |
| **Fn + -** (ou Fn + _) | Diminuir o volume |

Cada passo sobe ou desce 24 unidades (de 8 a 255). Ouve-se um bip curto com o
novo nivel. O valor fica guardado na NVS.

Estas teclas sao interceptadas antes das apps, por isso funcionam em qualquer
ecra. As apps que usam `-` e `=` sem Fn continuam a funcionar.

## 8. Memoria

| Item | RAM aproximada |
| --- | --- |
| Tres blocos de 256 amostras | 1,5 KB |
| Texto normalizado (160 caracteres) | 170 B |
| Estado do ressonador e fonema | menos de 100 B |
| Tabela de fonemas | 0 B (flash) |

Tudo isto e memoria estatica. Nao aloca na heap, por isso nao aumenta a
fragmentacao que ja e o problema principal do aparelho quando o Wi-Fi esta ligado.

## 9. Limites

- A voz e **robotica**. Sem dados de fala reais, um sintetizador de formantes
  nao soa natural; serve para reconhecer palavras curtas.
- A leitura nao e garantida para caracteres fora de a-z, 0-9 e pontuacao basica.
  Emojis sao ignorados.
- Nao ha prioridade entre leituras: uma nova mensagem interrompe a anterior.
- O som do sintetizador e o dos sons de interface partilham o altifalante.

## Resumo

- Um som pode ser produzido em blocos, sem guardar o ficheiro inteiro.
- Tres blocos de 256 amostras cabem em 1,5 KB.
- Uma vogal e um trem de pulsos filtrado por tres ressonadores.
- As teclas O e V leem mensagens do Meshtastic; Fn com = e - ajusta o volume.

[Anterior](../26-voz/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)
