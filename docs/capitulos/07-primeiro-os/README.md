# Capitulo 7 - Construir o primeiro OS com uma app

[Anterior](../06-teclado/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: novas apps](../08-criar-apps/README.md)

## O que vai aprender

Juntar desenho, teclado e estado num programa completo. Vamos construir um menu com duas entradas: Contador e Sobre.

![Tres ecras conceptuais: menu, contador e sobre](../../imagens/07-menu-apps.svg)

*Figura 7: mockups do exercicio, nao capturas de uma versao instalada.*

## 1. Que tipo de OS estamos a criar?

Um sistema operativo completo gere tarefas, memoria, dispositivos e recursos. Aqui usamos OS como nome de um firmware com um ambiente de menu e apps integradas.

O ambiente Arduino para ESP32 assenta em componentes do ESP-IDF e FreeRTOS. Nao vamos escrever um kernel, um gestor de processos ou isolamento entre aplicacoes.

Neste exercicio, todas as apps sao compiladas em conjunto. O menu escolhe que comportamento esta ativo. Uma falha numa app pode afetar todo o firmware; nao existe aqui protecao de memoria entre apps.

## 2. Definir o comportamento antes do codigo

| Estado | Entrada | Resultado |
| --- | --- | --- |
| Menu | W ou S | Trocar a opcao selecionada |
| Menu | Enter | Abrir a opcao |
| Contador | Enter | Somar um, voltando de 99 a zero |
| Contador ou Sobre | Backspace | Voltar ao menu |
| Sobre | Outra tecla | Manter o estado |

O contador mantem o valor ao sair e reabrir porque a variavel continua na RAM. Reiniciar inicializa o valor a zero.

```mermaid
stateDiagram-v2
    [*] --> Menu
    Menu --> Menu: W ou S
    Menu --> Contador: Enter na opcao 0
    Menu --> Sobre: Enter na opcao 1
    Contador --> Contador: Enter incrementa
    Contador --> Menu: Backspace
    Sobre --> Menu: Backspace
```

## 3. Onde colocar o exemplo

Crie um sketch independente no Arduino IDE, como explicado no [capitulo 3](../03-ferramentas/README.md). Use apenas este codigo nesse sketch. Nao o acrescente ao firmware original.

O exemplo e material de aprendizagem. Compile antes de gravar e lembre-se de que o upload substitui o firmware atual.

## 4. Codigo completo

```cpp
#include <M5Cardputer.h>

enum class App { Menu, Contador, Sobre };
App appAtual = App::Menu;
int selecionado = 0;
int contador = 0;

void desenhar() {
  auto& ecra = M5Cardputer.Display;
  ecra.fillScreen(BLACK);
  ecra.setCursor(4, 8);

  if (appAtual == App::Menu) {
    ecra.println("O MEU PRIMEIRO OS");
    ecra.setCursor(4, 36);
    ecra.print(selecionado == 0 ? "> Contador" : "  Contador");
    ecra.setCursor(4, 52);
    ecra.print(selecionado == 1 ? "> Sobre" : "  Sobre");
    ecra.setCursor(4, 112);
    ecra.print("W/S: escolher  Enter: abrir");
  } else if (appAtual == App::Contador) {
    ecra.println("CONTADOR");
    ecra.setCursor(4, 40);
    ecra.printf("Valor: %d", contador);
    ecra.setCursor(4, 92);
    ecra.print("Enter: +1 (0 a 99)");
    ecra.setCursor(4, 112);
    ecra.print("Backspace: menu");
  } else {
    ecra.println("SOBRE");
    ecra.setCursor(4, 40);
    ecra.print("A minha primeira app no ADV");
    ecra.setCursor(4, 112);
    ecra.print("Backspace: menu");
  }
}

void tratarEntrada(const Keyboard_Class::KeysState& keys) {
  if (keys.del) {
    appAtual = App::Menu;
  } else if (keys.enter) {
    if (appAtual == App::Menu) {
      appAtual = selecionado == 0 ? App::Contador : App::Sobre;
    } else if (appAtual == App::Contador) {
      contador = (contador + 1) % 100;
    }
  } else if (appAtual == App::Menu) {
    for (char tecla : keys.word) {
      if (tecla == 'w' || tecla == 'W' ||
          tecla == 's' || tecla == 'S') {
        selecionado = 1 - selecionado;
        break;
      }
    }
  }
}

void setup() {
  auto config = M5.config();
  M5Cardputer.begin(config, true);
  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setTextFont(1);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setTextColor(WHITE, BLACK);
  desenhar();
}

void loop() {
  M5Cardputer.update();
  if (M5Cardputer.Keyboard.isChange() &&
      M5Cardputer.Keyboard.isPressed()) {
    tratarEntrada(M5Cardputer.Keyboard.keysState());
    desenhar();
  }
  delay(10);
}
```

## 5. Seguir uma execucao

No arranque, `appAtual` vale Menu, `selecionado` vale zero e `contador` vale zero. O primeiro desenho mostra Contador destacado.

Se premir S, `1 - selecionado` troca zero por um. O desenho seguinte destaca Sobre. Enter escolhe Sobre porque `selecionado` ja nao e zero.

Dentro de Sobre, Enter nao satisfaz nenhuma acao adicional. Backspace, pelo contrario, e tratado antes das regras de cada app, pelo que permite voltar.

Quando volta ao menu, a selecao anterior fica mantida. A app ativa e a opcao selecionada sao duas informacoes diferentes.

## 6. O que cada parte resolve

| Elemento | Responsabilidade |
| --- | --- |
| `App` | Estados que o programa reconhece |
| `appAtual` | Estado ativo |
| `selecionado` | Posicao no menu |
| `contador` | Dados da app Contador |
| `desenhar()` | Mostrar o estado atual |
| `tratarEntrada()` | Interpretar a entrada segundo o contexto |
| `setup()` | Preparar o hardware |
| `loop()` | Manter a interacao |

A funcao de desenho nao incrementa o contador. Isto e importante: redesenhar um ecra nao deve alterar os dados por acidente.

## 7. Testes no aparelho

| Passo | Resultado esperado |
| --- | --- |
| Arrancar | Menu, Contador selecionado |
| S e Enter | Abre Sobre |
| Backspace | Volta ao menu |
| W e Enter | Abre Contador |
| Enter | O valor aumenta |
| Repetir ate passar de 99 | Volta a zero |
| Sair e reabrir Contador | Mantem o valor em RAM |
| Reiniciar | Volta ao estado inicial |

Marque apenas resultados observados. Este livro nao afirma que o sketch foi testado no seu dispositivo.

Se o teclado responder de modo inesperado, volte ao padrao de leitura do capitulo anterior. Nao altere o controlo do ecra e o teclado ao mesmo tempo.

## 8. Exercicios e limites

**Exercicio 1:** mude a contagem para 0 a 9. Altere tanto `% 100` como a mensagem que anuncia o intervalo.

**Exercicio 2:** explique porque mudar apenas o texto do menu nao cria uma terceira app.

**Resposta sugerida:** faltariam estado, selecao, abertura, desenho e entrada. O proximo capitulo trata precisamente dessas ligacoes.

Este programa nao guarda dados persistentes, nao le o cartao, nao instala apps e nao tem tarefas paralelas de interface. Essas limitacoes sao intencionais para manter o exemplo pequeno.

[Anterior](../06-teclado/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: novas apps](../08-criar-apps/README.md)
