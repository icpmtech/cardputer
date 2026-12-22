# Capitulo 25 - Micro-kernel e gestao de memoria

[Anterior](../24-apps-catalogo/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)

## O que vai aprender

Porque o Cardputer fica sem memoria, o que um micro-kernel pode e nao pode
resolver, e como ver a memoria de cada processo no aparelho. No fim sabe
ler os numeros do comando `@@PROC` e do `@@MEM`.

![Diagrama do Sabemos OS](../../imagens/25-microkernel-memoria.svg)

*Figura 25.1: o micro-kernel fica entre as apps e o heap; a fase 1 so contabiliza e limita.*

```mermaid
flowchart LR
    Apps[Apps e Meshtastic] -->|alloc| MK[MicroKernel<br/>cabecalho de 8 bytes]
    MK --> Heap[Heap de ~177 KB<br/>sem PSRAM]
    Heap -->|pedido grande| Falha{Bloco contiguo<br/>disponivel?}
    Falha -->|nao| Wifi[Wi-Fi falha]
    Falha -->|sim| OK[Pedido aceite]
```

*Figura 25.2: o mesmo heap serve tudo; o que falta e um bloco contiguo, nao so bytes livres.*

## Porque falta memoria

O ESP32-S3 do Cardputer ADV tem cerca de 177 KB de SRAM interna e nao tem
PSRAM. Tudo corre no mesmo heap: o Meshtastic, o espelho de depuracao, o
lancador, a app ativa, o Wi-Fi e o TLS.

Medido no aparelho real (build de depuracao):

| Situacao | Heap livre | Maior bloco contiguo |
|---|---|---|
| Menu, arranque limpo | 72,6 KB | 59,4 KB |
| Menu, Meshtastic ativo | ~31 KB | ~18 KB |
| Modo instalador (sem Meshtastic) | ~135 KB | ~45 KB |

O problema nao e so o total: o Wi-Fi precisa de 28 KB **contiguos** para
arrancar. Com o Meshtastic ativo, o maior bloco fica abaixo disso.

## Medidas ja aplicadas

- **Meshtastic desligado por defeito.** Quem o ativou em Definicoes mantem a escolha.
- **Reserva de 32 KB** (`MemoryManager`, constante `RESERVE_BYTES`): guarda um bloco contiguo no arranque e
  liberta-o quando o Wi-Fi precisa. Em algumas arrancadas com o Meshtastic ativo a reserva falha; o aparelho continua a funcionar, mas o Wi-Fi pode ficar sem o bloco.
- **Feed limitado a ~16 KB** no proxy (corte antes de um `<item>`), para caber no bloco disponivel.

## O micro-kernel, fase 1

O modulo `MicroKernel` pergunta a cada alocacao "de quem e este bloco?".
Cada bloco leva um cabecalho de 8 bytes com o dono e o tamanho. Com isso:

- `@@PROC` mostra, por processo, os bytes em uso, o pico, o orcamento e o numero de blocos.
- Um orcamento recusa pedidos acima do limite (a Sabemos tem 40 KB).

O que a fase 1 **nao** faz:
- nao liberta RAM sozinha;
- nao resolve a fragmentacao;
- so cobre o que passa por `MicroKernel::alloc` (hoje, o corpo do feed da Sabemos).

## Fase 1 do multithread: apps em tarefas proprias

Cada app que faz leituras lentas passa a correr numa tarefa FreeRTOS propria,
com uma pilha propria e um estado partilhado que a interface le sem esperar.
A fase 1 cobre:

- **Nivel** (IMU), **Bateria**, **Ultrassom**, **Som**;
- **GPS**, no caminho sem Meshtastic;
- **Localizador** (Maidenhead) e **Calculadora RF**.

Para que duas tarefas nao falem com o I2C ao mesmo tempo, o barramento tem um
mutex recursivo (`BusMutex`). O teclado, o sensor de movimento e o medidor de
bateria entram sempre por `BusGuard`, uma classe que bloqueia e liberta o mutex
ao sair do bloco. Assim, nenhum codigo esquece o bloqueio.

Medidas no aparelho, depois de abrir a Bateria (build de depuracao):

| Situacao | Heap livre | Maior bloco contiguo |
|---|---|---|
| Menu, Meshtastic ativo, antes | 32,8 KB | 22,5 KB |
| Menu, Meshtastic ativo, com a tarefa da Bateria | 36,5 KB | 26,6 KB |

O minimo de heap medido em sessoes longas ficou perto de 27 KB. O criterio
que o conceito fixou, **minimo acima de 40 KB**, **ainda nao foi cumprido**.
Por isso, a fase 1 melhora a situacao, mas nao a resolve.

## Fase 2 e a app Processos

A fase 2 deve libertar automaticamente os blocos de um processo quando termina.
A app **Processos** (planeada) vai mostrar a memoria por processo e permitir
libertar o Wi-Fi, limpar caches e parar a Sabemos, sem reiniciar.

## Exercicio

Com o espelho ligado, envie `@@PROC` e `@@MEM` antes e depois de abrir a
Sabemos. Compare o pico da Sabemos com o orcamento de 40 KB e explique porque
o `maior` pode continuar baixo mesmo com o heap livre a subir.

[Anterior](../24-apps-catalogo/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)
