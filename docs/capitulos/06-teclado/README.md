# Capitulo 6 - Ler o teclado e manter a interface responsiva

[Anterior](../05-ecra/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: primeiro OS](../07-primeiro-os/README.md)

## O que vai aprender

Distinguir estado de evento, reconhecer teclas especiais e evitar esperas longas. Os trechos seguintes explicam partes do programa completo do proximo capitulo.

![Percurso de uma tecla: atualizar, detetar mudanca, interpretar e desenhar](../../imagens/06-teclado.svg)

*Figura 6: uma tecla so produz uma acao depois de o programa interpretar a entrada.*

## 1. Premir uma tecla nao chama uma app sozinho

O hardware informa a biblioteca sobre o teclado. O nosso programa consulta essa informacao e decide o que fazer.

A mesma tecla pode ter significados diferentes: Enter abre uma app no menu e incrementa um numero no Contador. Esse significado pertence ao programa, nao ao desenho da tecla.

No ADV, use a versao da biblioteca oficial indicada no projeto; nao substitua a leitura por um exemplo de matriz do modelo original.

## 2. Atualizar regularmente

```cpp
M5Cardputer.update();
```

Esta chamada deve acontecer regularmente no ciclo principal. Se o programa ficar varios segundos preso noutra operacao, a leitura do teclado nao sera atualizada normalmente durante esse intervalo.

Uma interface responsiva depende do tempo entre atualizacoes. Nao basta chamar `update()` uma vez no arranque.

## 3. O padrao de leitura

Este trecho pressupoe que esta dentro de `loop()`:

```cpp
M5Cardputer.update();
if (M5Cardputer.Keyboard.isChange() &&
    M5Cardputer.Keyboard.isPressed()) {
  Keyboard_Class::KeysState keys = M5Cardputer.Keyboard.keysState();
  if (keys.del) {
    // Voltar tem prioridade neste exemplo.
  } else if (keys.enter) {
    // Confirmar a acao selecionada.
  } else {
    for (char tecla : keys.word) {
      // Interpretar caracteres no contexto da app.
    }
  }
}
```

Os comentarios representam responsabilidades a implementar, nao funcoes ja existentes.

| Chamada ou campo | Para que serve |
| --- | --- |
| `isChange()` | Saber se o estado do teclado mudou |
| `isPressed()` | Saber se existe alguma tecla premida |
| `keysState()` | Obter o estado interpretado pela biblioteca |
| `keys.del` | Tratar Backspace |
| `keys.enter` | Tratar Enter |
| `keys.word` | Percorrer caracteres |

## 4. Escolher uma politica de entrada

O exemplo verifica Backspace antes de Enter. Isso define uma prioridade se o estado recebido indicar ambas as teclas. A prioridade deve ser intencional e consistente.

```mermaid
flowchart TD
    Update[Atualizar teclado] --> Mudou{Mudou e ha tecla?}
    Mudou -->|Nao| Proximo[Continuar ciclo]
    Mudou -->|Sim| Voltar{Backspace?}
    Voltar -->|Sim| Menu[Voltar ao menu]
    Voltar -->|Nao| Enter{Enter?}
    Enter -->|Sim| Confirmar[Confirmar no estado atual]
    Enter -->|Nao| Texto[Percorrer caracteres]
    Menu --> Proximo
    Confirmar --> Proximo
    Texto --> Proximo
```

Este diagrama permite testar a logica sem hardware: escolha uma combinacao de entradas e siga o caminho.

## 5. Estado nao e repeticao automatica

O padrao de mudanca de estado nao e uma implementacao completa de repeticao de teclas. Manter S premido nao deve ser entendido como garantia de avancar uma opcao a cada intervalo.

Uma funcao futura de repeticao precisaria de definir atraso inicial, intervalo, teclas permitidas e cancelamento ao soltar. Nao vamos adicionar tudo isso ao primeiro menu.

Tambem deve decidir se uma combinacao de caracteres pode mover varias opcoes no mesmo evento. No exemplo do capitulo 7 usamos `break` depois do primeiro comando de navegacao reconhecido.

## 6. Evitar bloqueios

`delay(5000)` suspende a execucao desse trecho durante cerca de cinco segundos. Para uma espera de interface, isso e normalmente uma ma escolha.

Um padrao para tarefas periodicas usa tempo decorrido. Este trecho pressupoe uma variavel persistente e uma tarefa curta:

```cpp
static unsigned long anterior = 0;
const unsigned long agora = millis();
if (agora - anterior >= 1000UL) {
  anterior = agora;
  // Executar uma tarefa curta uma vez por intervalo.
}
```

Subtrair valores do tipo sem sinal e o padrao apropriado para medir estes intervalos, mesmo quando o contador de tempo volta ao inicio. Nao transforme a tarefa curta numa leitura de minutos.

O ciclo continua a precisar de consultar o teclado. Usar `millis()` nao cria automaticamente tarefas paralelas.

## 7. Exercicio de raciocinio

Preveja o resultado:

1. A app e Sobre e chega Enter.
2. A app e Contador e chega Enter.
3. A app e Contador e chega Backspace.
4. O programa entra numa operacao longa antes de consultar as teclas.

**Respostas sugeridas:** nada muda em Sobre; o valor aumenta no Contador; regressa ao menu; a resposta pode atrasar-se durante a operacao longa.

## 8. Testar com metodo

Depois de executar o exemplo seguinte no dispositivo:

- Prima e solte uma tecla de cada vez.
- Confirme maiusculas e minusculas previstas no codigo.
- Verifique Backspace em cada app.
- Nao considere combinacoes nao definidas como funcionalidades.

O [firmware real](../../../CardputerOS/CardputerOS.cpp) usa este padrao, mas trata cada app com regras proprias. Compare `handleKey()`, `handleEnter()` e `handleBack()`.

## 9. Teste de teclado no OS

A app **Teclado** recebe os caracteres de `keys.word`, que a biblioteca M5Cardputer ja interpreta com Shift e simbolos. Tab insere um recuo, Enter cria uma linha e Backspace apaga um caracter. Fn + Backspace regressa ao launcher. Ctrl, Alt, Fn, Option e Shift aparecem como modificadores ativos no ecra.

O texto e temporario, limitado a 512 caracteres, e nao e escrito no microSD. O ecra mostra as ultimas oito linhas; ao atingir o limite, apresenta um aviso. `M5Cardputer.update()` continua a ser chamado no ciclo principal, incluindo enquanto a app esta aberta.

[API oficial do teclado](https://docs.m5stack.com/en/arduino/m5cardputer/keyboard).

[Anterior](../05-ecra/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: primeiro OS](../07-primeiro-os/README.md)
