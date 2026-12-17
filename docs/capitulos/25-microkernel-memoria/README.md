# Capitulo 25 - Micro-kernel e gestao de memoria

[Anterior](../24-apps-catalogo/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)

## O que vai aprender

Porque o Cardputer fica sem memoria, o que um micro-kernel pode e nao pode
resolver, e como ver a memoria de cada processo no aparelho. No fim sabe
ler os numeros do comando `@@PROC` e do `@@MEM`.

![Diagrama do Sabemos OS](../../imagens/25-microkernel-memoria.svg)

*Figura 25.1: o micro-kernel fica entre as apps e o heap; a fase 1 so contabiliza e limita.*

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
- **Reserva de 36 KB** (`MemoryManager`): guarda um bloco contiguo no arranque e
  liberta-o quando o Wi-Fi precisa. So funciona sem Meshtastic.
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

## Fase 2 e a app Processos

A fase 2 deve libertar automaticamente os blocos de um processo quando termina.
A app **Processos** (planeada) vai mostrar a memoria por processo e permitir
libertar o Wi-Fi, limpar caches e parar a Sabemos, sem reiniciar.

## Exercicio

Com o espelho ligado, envie `@@PROC` e `@@MEM` antes e depois de abrir a
Sabemos. Compare o pico da Sabemos com o orcamento de 40 KB e explique porque
o `maior` pode continuar baixo mesmo com o heap livre a subir.

[Anterior](../24-apps-catalogo/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)
