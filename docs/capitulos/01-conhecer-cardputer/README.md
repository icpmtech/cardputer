# Capitulo 1 - Conhecer o Cardputer ADV

[Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: eletricidade e memoria](../02-eletricidade-memoria/README.md)

## O que vai aprender

Reconhecer os componentes do ADV, distinguir hardware de firmware e compreender o objetivo do nosso OS. Nao precisa de saber programar nem de abrir o aparelho.

![Ilustracao conceptual do Cardputer, com ecra, teclado, USB e microSD identificados](../../imagens/01-cardputer.svg)

*Figura 1: representacao didatica, nao um desenho mecanico ou de pinagem.*

![Ilustracao original com o aspeto real do Cardputer ADV: corpo branco, ecra no canto superior esquerdo e teclado de 56 teclas](../../imagens/cardputer-adv-dispositivo.png)

*Figura 1b: ilustracao propria (nao e uma fotografia oficial), feita a partir
da aparencia real do Cardputer ADV e conferida com o desenho mecanico
oficial (84 x 54 x 19.6 mm, proporcao 1.56:1) e com fotografias do produto
— corpo branco/cinza-claro, grelha do altifalante no canto superior
esquerdo, ecra IPS de 1.14" (240x135), painel decorativo e roda no canto
superior direito, teclado de 56 teclas em 4 filas de 14 (`` ` ``/Backspace na
1a, Tab/`\` na 2a, Fn/Aa/Enter na 3a, Ctrl/Opt/Alt na 4a, mais a barra de
espaco; as setas estao marcadas em `;` `.` `,` `/`), com os acentos coloridos certos. Neste OS usam-se sem Fn. O
[emulador interativo](../18-mercado-financeiro/README.md#emulador-interativo-o-os-inteiro-num-browser)
usa o mesmo corpo, mas desenha o teclado em CSS (nao faz parte da imagem),
para poder reagir aos cliques.*

## 1. Um computador que cabe na mao

Um computador recebe dados, processa-os e apresenta resultados. No Cardputer, premir uma tecla e uma entrada; decidir que pagina abrir e processamento; mostrar essa pagina e uma saida.

O ADV usa um microcontrolador **ESP32-S3**. Um microcontrolador integra processamento e perifericos num chip, sendo adequado a equipamentos que executam programas especificos. Nao precisa de arrancar um sistema de escritorio para controlar o teclado e o ecra.

O aparelho tambem tem audio, sensores e interfaces de expansao. O curso comeca pelos componentes integrados mais faceis de observar. Isso evita misturar aprendizagem de software com montagem de circuitos.

## 2. Mapa dos componentes

| Componente | Funcao | Onde aparece no curso |
| --- | --- | --- |
| ESP32-S3 | Executar instrucoes e comunicar com perifericos | Todos os programas |
| Ecra de 240 x 135 pixeis | Apresentar informacao | Mensagem, menu e leitor |
| Teclado de 56 teclas | Receber comandos | Navegacao e apps |
| BMI270, IMU de 6 eixos | Medir aceleracao e velocidade angular | App Sensores |
| Microfone MEMS | Captar audio quando ativado pelo firmware | Hardware integrado; nao usado pela app Sensores |
| Flash interna de 8 MB | Guardar firmware e outras regioes de dados | Arranque e gravacao |
| RAM | Manter os dados de trabalho | Variaveis e paginas |
| microSD | Armazenamento removivel | Biblioteca de TXT |
| USB-C | Alimentacao e comunicacao com o computador | Programacao |

O botao **G0** participa na entrada em modo de download. O interruptor de alimentacao e a entrada USB tambem fazem parte desse procedimento. Nao confunda premir uma tecla normal com selecionar o modo de download.

As diferencas entre modelos sao importantes. Um exemplo escrito para o Cardputer original pode assumir componentes diferentes do ADV. Neste curso usamos a biblioteca oficial M5Cardputer com suporte ao ADV.

## 3. Hardware, firmware e app

**Hardware** e o conjunto fisico: chip, ecra, teclado e ligacoes. **Firmware** e o programa gravado para esse conjunto funcionar. **App** sera uma funcionalidade organizada dentro desse firmware.

No nosso projeto, Biblioteca, Sensores e Sobre sao funcionalidades integradas. Sensores permite observar movimento e bateria sem microSD. Nao existe ainda um gestor que instale executaveis do microSD. O nome Cardputer OS representa um ambiente de aprendizagem com menu e apps; nao promete todas as capacidades de um sistema operativo de escritorio.

```mermaid
flowchart LR
    Pessoa[Pessoa] -->|premir tecla| Teclado[Teclado]
    Teclado --> Firmware[Firmware no ESP32-S3]
    Cartao[microSD com livros] --> Firmware
    Firmware --> Ecra[Ecra com resultado]
    Ecra -->|ler e decidir| Pessoa
```

**Leitura do diagrama:** o utilizador observa o resultado e escolhe a proxima acao. A interacao forma um ciclo; o programa nao termina depois de desenhar a primeira mensagem.

## 4. O que vamos construir

O percurso passa por uma mensagem, leitura de teclas, menu, app Contador e estudo da biblioteca de livros do projeto. Cada etapa acrescenta uma responsabilidade observavel.

O codigo real esta em [CardputerOS.cpp](../../../CardputerOS/CardputerOS.cpp). Nao o altere ainda. Primeiro aprenda a reconhecer o comportamento que ja existe:

1. O menu permite escolher Biblioteca, Sensores ou Sobre.
2. A biblioteca procura TXT na pasta `books` do cartao.
3. O leitor apresenta o livro por paginas.
4. Backspace permite regressar.

Se o aparelho estiver com outro firmware, estes ecras podem nao existir. Isso nao indica defeito: o comportamento depende do programa instalado.

## 5. Atividade sem gravacao

Com o aparelho desligado e sem desmontar:

1. Identifique ecra, teclado, USB-C e microSD.
2. Localize G0 e o interruptor pela documentacao oficial.
3. Confirme se o cabo disponivel e de dados, nao apenas de carga.
4. Anote o modelo exato do equipamento.

Nao introduza objetos nos conectores nem ligue fios aos pinos. Este primeiro contacto e apenas visual.

## 6. Verifique a aprendizagem

- Que componente executa as instrucoes? **O ESP32-S3.**
- O teclado e uma app? **Nao: e hardware usado por apps.**
- Mudar o texto do menu exige trocar o ecra? **Nao: normalmente exige alterar o firmware.**
- Copiar um TXT para o cartao instala uma app? **Nao: o leitor apenas abre dados.**

**Desafio:** desenhe em papel uma app de lista de tarefas. Assinale as entradas, os dados necessarios e o resultado a mostrar. Ainda nao implemente armazenamento.

## Resumo e fonte

O ADV fornece hardware integrado; o firmware decide como o utilizar. Vamos organizar comportamentos pequenos antes de construir funcionalidades mais complexas.

[Documentacao oficial do Cardputer ADV](https://docs.m5stack.com/en/core/Cardputer-Adv).

[Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: eletricidade e memoria](../02-eletricidade-memoria/README.md)
