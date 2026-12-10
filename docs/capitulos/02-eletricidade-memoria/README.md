# Capitulo 2 - Eletricidade, memoria e dados

[Anterior](../01-conhecer-cardputer/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: ferramentas](../03-ferramentas/README.md)

## O que vai aprender

Perceber os termos eletricos mais comuns e escolher entre RAM, flash e microSD. A atividade deste capitulo nao exige montar circuitos.

![Comparacao entre flash para firmware, RAM de trabalho e microSD para livros](../../imagens/02-memorias.svg)

*Figura 2: tres lugares para guardar informacao, com comportamentos diferentes.*

## 1. Quatro palavras de eletricidade

**Tensao** e uma diferenca de potencial, medida em volts. **Corrente** e fluxo de carga, medido em amperes. **GND** e a referencia eletrica do circuito. **GPIO** identifica um pino programavel, que pode ser configurado para diferentes funcoes.

Estes termos ajudam a ler especificacoes, mas nao tornam qualquer ligacao segura. Uma entrada de alimentacao de 5 V nao significa que um GPIO aceite 5 V. Uma funcao de um conector tambem nao deve ser deduzida apenas pela sua forma.

Neste curso:

- Use o cabo USB e os componentes integrados.
- Nao ligue fontes externas, motores ou fios aos GPIO.
- Nao abra a bateria nem tente alterar o circuito de carga.
- Consulte a pinagem oficial antes de qualquer expansao futura.

O objetivo e aprender software com um equipamento montado, nao experimentar tensoes nos pinos.

## 2. Alimentacao nao e comunicacao

Um cabo pode fornecer energia sem transportar os dados necessarios para programar. Por isso, um ecra ligado nao prova que o computador consegue comunicar com o ADV.

O teste inicial e observar se o sistema operativo apresenta um dispositivo USB adequado. Mesmo assim, reconhecer uma porta nao prova que o nosso firmware esta instalado. Sao verificacoes diferentes.

## 3. Memoria persistente e memoria de trabalho

| Local | Analogia | Mantem dados sem alimentacao? | Exemplo |
| --- | --- | --- | --- |
| RAM | Mesa de trabalho | Nao | Valor atual do contador |
| Flash | Armario interno | Sim, ate ser regravada ou apagada | Firmware |
| microSD | Arquivo removivel | Sim, ate alteracao ou falha | Ficheiro TXT |

Esta tabela descreve a funcao geral. A persistencia nao substitui copias de seguranca: gravacoes, formatacoes e falhas podem destruir dados.

No firmware atual, a pagina aberta e os offsets visitados vivem na RAM. Os livros vivem no microSD. O programa que sabe abrir os livros vive na flash.

```mermaid
flowchart TD
    Arranque[Arranque] --> Flash[Ler programa da flash]
    Flash --> RAM[Inicializar variaveis na RAM]
    RAM --> Abrir[Abrir livro no microSD]
    Abrir --> Pagina[Apresentar uma pagina]
    Pagina --> Estado[Atualizar estado na RAM]
    Estado -->|reiniciar| Arranque
```

Ao reiniciar, a inicializacao volta a acontecer. Sem codigo que guarde e recupere a posicao de leitura, o programa nao a recorda.

## 4. Bits, bytes e texto

Um **bit** representa um de dois valores. Um **byte** tem oito bits. Ficheiros podem ser vistos como sequencias de bytes; o programa interpreta o significado desses bytes.

O texto simples tambem tem uma codificacao. Em ASCII, letras como `A` ocupam um byte. Em UTF-8, muitos caracteres com acentos usam varios bytes. Ter um ficheiro com extensao `.txt` nao garante que todos os seus caracteres possam ser desenhados por um leitor simples.

O leitor atual foi limitado a texto ASCII. Por isso, recomendamos livros de teste sem acentos. Suporte Unicode exigiria tratar a codificacao e usar fontes adequadas; nao basta mudar uma extensao.

## 5. Um exemplo de estado

Este trecho C++ e explicativo, nao um programa completo:

```cpp
int paginaAtual = 0;
bool livroAberto = false;
```

As variaveis descrevem o que o programa esta a fazer. Se forem inicializadas desta forma em cada arranque, nao guardam o historico entre reinicios.

Imagine agora um marcador de leitura persistente. Seria necessario:

1. Escolher onde guardar o marcador.
2. Identificar a que livro pertence.
3. Validar o valor ao ler.
4. Tratar falhas de escrita.
5. Definir o que acontece se o livro mudar.

Essa funcionalidade ainda nao existe no projeto; e um bom exemplo de como uma ideia simples cria requisitos adicionais.

## 6. Exercicio de classificacao

Indique o local mais adequado para cada elemento:

| Elemento | Resposta sugerida |
| --- | --- |
| Instrucoes de arranque da app | Flash |
| Opcao atualmente selecionada | RAM |
| Livro que o utilizador copia do computador | microSD |
| Linhas da pagina que estao a ser desenhadas | Dados de trabalho em RAM |
| Posicao a recuperar depois de desligar | Armazenamento persistente, com uma funcionalidade propria |

**Experiencia futura:** depois de executar o Contador do capitulo 7, aumente o valor, saia da app e volte a entrar. Compare esse resultado com reiniciar o aparelho.

## 7. Erros a evitar

- Pensar que os 8 MB de flash estao todos disponiveis para variaveis.
- Confundir apagar a flash com formatar o microSD.
- Usar a corrente de carga como prova de comunicacao USB.
- Assumir que um caractere corresponde sempre a um byte.

**Checkpoint:** consiga explicar a outra pessoa por que um contador pode manter o valor ao mudar de ecra e perde-lo ao reiniciar.

[Especificacoes e pinagem oficiais](https://docs.m5stack.com/en/core/Cardputer-Adv).

[Anterior](../01-conhecer-cardputer/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: ferramentas](../03-ferramentas/README.md)
