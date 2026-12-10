# Capitulo 5 - O primeiro programa no ecra

[Anterior](../04-cpp/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: teclado](../06-teclado/README.md)

## O que vai aprender

Inicializar a biblioteca, escolher coordenadas e desenhar texto. Este e o primeiro sketch completo do curso.

![Plano do ecra com origem no canto superior esquerdo e eixos X e Y](../../imagens/05-coordenadas.svg)

*Figura 5: coordenadas na orientacao usada pelos exemplos, nao uma captura do dispositivo.*

## 1. Preparar o exercicio

Use uma pasta Arduino independente, como explicado no [capitulo 3](../03-ferramentas/README.md). Nao acrescente este programa ao `.cpp` do OS: ambos definem `setup()` e `loop()`.

Compilar e seguro para o firmware existente; **gravar substitui o programa instalado**. Confirme se pretende mesmo fazer essa substituicao e se tem como recuperar o firmware anterior.

## 2. Sketch completo

```cpp
#include <M5Cardputer.h>

void setup() {
  auto config = M5.config();
  M5Cardputer.begin(config, true);
  M5Cardputer.Display.setRotation(0);
  M5Cardputer.Display.setTextFont(1);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.fillScreen(BLACK);
  M5Cardputer.Display.setTextColor(WHITE, BLACK);
  M5Cardputer.Display.setCursor(8, 20);
  M5Cardputer.Display.print("Ola, Cardputer!");
}

void loop() {
  M5Cardputer.update();
  delay(10);
}
```

O resultado esperado e uma mensagem branca num fundo preto. O sketch e didatico: uma compilacao nao substitui a confirmacao visual no seu ADV.

## 3. Porque existe setup?

`setup()` executa uma vez depois do arranque. E o lugar para preparar os componentes e estabelecer o estado inicial.

`M5.config()` fornece a configuracao inicial. `M5Cardputer.begin(config, true)` inicializa o equipamento; o segundo argumento ativa tambem o teclado.

Mesmo sem usar teclas neste primeiro exemplo, mantemos esse padrao para o passo seguinte. Inicializar uma biblioteca nao significa que todos os seus perifericos sejam usados pela nossa app.

## 4. Porque existe loop?

Depois de `setup()`, o ambiente Arduino chama `loop()` repetidamente. Aqui atualizamos a biblioteca e fazemos uma pausa curta.

```mermaid
flowchart TD
    Inicio[Arranque] --> Setup[setup: inicializar e desenhar]
    Setup --> Update[loop: M5Cardputer.update]
    Update --> Pausa[Pausa curta de 10 ms]
    Pausa --> Update
```

O texto permanece porque nao o apagamos em cada passagem. Nao e necessario voltar a escrever uma mensagem estatica milhares de vezes por segundo.

## 5. Coordenadas e area util

Com a rotacao deste exemplo, trabalhamos numa area de 240 por 135 pixeis. A origem fica no canto superior esquerdo:

- X aumenta para a direita.
- Y aumenta para baixo.
- `setCursor(8, 20)` escolhe a posicao de inicio do texto.

Uma letra ocupa varios pixeis. Colocar o cursor dentro do ecra nao garante que uma frase inteira caiba. Reserve margens e teste textos maiores.

No firmware real, o cabecalho ocupa o topo e os controlos ficam perto do fundo. A leitura ocupa a zona intermedia. Essa divisao evita que uma pagina esconda as instrucoes.

## 6. Fonte, tamanho e cores

`setTextFont(1)` seleciona a fonte usada neste curso. `setTextSize(1)` evita ampliar o texto. `setTextColor(WHITE, BLACK)` escolhe a cor das letras e do fundo do texto.

`fillScreen(BLACK)` limpa todo o ecra. E adequado para mudar de pagina ou de app. Pode produzir cintilacao se for chamado desnecessariamente em cada ciclo.

Para interfaces pequenas, comece com o desenho completo quando existir uma mudanca. Mais tarde pode atualizar apenas uma zona, mas isso exige garantir que os pixeis antigos sao apagados.

## 7. Alteracoes orientadas

Faca apenas uma alteracao de cada vez:

1. Troque a mensagem por `"O meu primeiro OS"`.
2. Compile e, se autorizado, grave.
3. Mude o cursor para `(8, 40)`.
4. Compare a posicao anterior com a nova.
5. Experimente uma frase maior e observe se cabe.

Nao altere a rotacao, a fonte e o tamanho ao mesmo tempo: seria dificil descobrir qual alteracao causou um resultado inesperado.

## 8. Resultado esperado e falhas comuns

| Observacao | Interpretacao possivel |
| --- | --- |
| Mensagem correta | Inicializacao e desenho basico funcionam |
| Mensagem antiga | Pode estar a executar a compilacao anterior |
| Texto cortado | Coordenada, comprimento ou tamanho inadequado |
| Orientacao diferente | Confirmar `setRotation(0)` e o codigo realmente gravado |
| Ecra vazio | Verificar alimentacao, gravacao, arranque e programa |

Um ecra vazio nao prova, por si so, uma avaria fisica. Comece por confirmar os passos de software e o resultado do upload.

## 9. Exercicios

**Basico:** desenhe duas linhas usando `setCursor()` antes de cada uma.

**Intermedio:** planeie em papel um cabecalho, uma zona central e um rodape. Indique a coordenada onde comeca cada zona.

**Resposta de controlo:** mover Y de 20 para 40 desloca o texto para baixo, nao para cima.

**Checkpoint:** consiga explicar porque o programa continua a executar mesmo depois de a mensagem estar visivel.

[Anterior](../04-cpp/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: teclado](../06-teclado/README.md)
