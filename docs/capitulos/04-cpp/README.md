# Capitulo 4 - C++ para construir o nosso OS

[Anterior](../03-ferramentas/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: ecra](../05-ecra/README.md)

## O que vai aprender

Ler variaveis, condicoes, funcoes e estados sem tentar aprender toda a linguagem de uma vez. Os trechos deste capitulo sao explicativos; nao constituem um sketch completo.

![Transformacao de um comando em alteracao de estado e novo desenho](../../imagens/04-estados.svg)

*Figura 4: os dados do programa sao a origem do que aparece no ecra.*

## 1. Variaveis: nomes para valores

```cpp
int contador = 0;
bool livroAberto = false;
char tecla = 'a';
const char* titulo = "O meu OS";
constexpr int limite = 99;
```

| Elemento | Significado |
| --- | --- |
| `int` | Numero inteiro |
| `bool` | `true` ou `false` |
| `char` | Um caractere, neste exemplo ASCII |
| `const char*` | Aponta para texto que nao vamos modificar por esse apontador |
| `constexpr` | Define aqui uma constante conhecida na compilacao |

As aspas simples de `'a'` representam um caractere. As aspas duplas de `"O meu OS"` representam texto. Trocar uma pela outra pode alterar o tipo ou produzir um erro.

O ponto e virgula termina muitas instrucoes. As chavetas agrupam instrucoes num bloco.

## 2. Atribuir nao e comparar

```cpp
contador = 3;
if (contador == 3) {
  contador = 4;
}
```

`=` guarda um valor. `==` compara. Tambem usamos `<`, `>`, `<=`, `>=` e `!=`.

As expressoes logicas combinam condicoes: `&&` exige ambas verdadeiras, `||` aceita pelo menos uma, e `!` nega uma condicao.

Exemplo: so abrir um livro se existir uma selecao valida **e** nao houver uma mensagem de erro. Pensar na condicao em portugues antes de a escrever ajuda a detetar casos esquecidos.

## 3. Controlar um limite

```cpp
if (contador < limite) {
  ++contador;
} else {
  contador = 0;
}
```

Com `limite = 99`, o valor 98 passa a 99; uma nova execucao passa a zero. `++contador` soma um.

Uma forma compacta para o intervalo de 0 a 99 e:

```cpp
contador = (contador + 1) % 100;
```

`%` calcula o resto da divisao inteira. Nao e percentagem. Aqui o divisor e uma constante positiva. Nao use `% 0`.

Para a selecao de tres opcoes, comece com valores de 0 a 2. Descer pode usar `(selecionado + 1) % 3`; subir pode usar `(selecionado + 2) % 3`. Acrescentar um valor positivo evita depender de um resto negativo.

## 4. Funcoes e responsabilidades

```cpp
int somar(int primeiro, int segundo) {
  return primeiro + segundo;
}
```

`somar(2, 3)` produz 5. Os parametros sao as entradas; `return` devolve o resultado. Uma funcao `void` nao devolve um valor.

No OS vamos separar funcoes por responsabilidade:

- Uma funcao interpreta as teclas.
- Outra atualiza o que deve ser apresentado.
- Uma funcao de desenho mostra o estado atual.

Nao e necessario criar uma classe para cada linha de codigo. Primeiro procure nomes que expliquem tarefas reais.

## 5. Estados com enum class

```cpp
enum class App { Menu, Contador, Sobre };
App appAtual = App::Menu;
```

Um estado e a situacao atual do programa. Em vez de comparar numeros sem significado, podemos escrever:

```cpp
if (appAtual == App::Contador) {
  contador = (contador + 1) % 100;
}
```

```mermaid
stateDiagram-v2
    [*] --> Menu
    Menu --> Contador: Enter na primeira opcao
    Menu --> Sobre: Enter na segunda opcao
    Contador --> Contador: Enter soma um
    Contador --> Menu: Backspace
    Sobre --> Menu: Backspace
```

O diagrama permite discutir o comportamento antes de escrever mais codigo. Note que Enter em Sobre nao precisa de fazer nada.

## 6. Ciclos e colecoes

O teclado pode devolver varios caracteres. Um ciclo percorre cada elemento:

```cpp
for (char tecla : keys.word) {
  if (tecla == 's') {
    selecionado = 1;
    break;
  }
}
```

Neste trecho, `keys` e `selecionado` teriam de existir no programa onde o inserir. `break` termina o ciclo; nao termina a app.

Uma colecao tambem tem limites. Se existirem tres opcoes, os indices validos sao 0, 1 e 2. O indice 3 ja fica fora da colecao.

## 7. Bibliotecas, referencias e auto

`#include <M5Cardputer.h>` disponibiliza a biblioteca do equipamento. `M5Cardputer.Display` acede ao objeto que controla o ecra.

```cpp
auto& ecra = M5Cardputer.Display;
```

`auto` pede ao compilador que deduza o tipo. `&` cria aqui uma referencia ao objeto existente, em vez de uma copia do ecra.

Em `const Keyboard_Class::KeysState& keys`, `const` impede modificar esse estado atraves da referencia, e `&` evita copia-lo para a funcao.

No projeto tambem existe `String`, um tipo da API Arduino para texto. Nao o confunda com `char`, nem suponha que uma `String` valida significa que um ficheiro abriu com sucesso.

## 8. Exercicios com resposta

1. Qual o valor de `(9 + 1) % 10`? **Zero.**
2. Que operador compara? **`==`.**
3. Que tipo representa sim ou nao? **`bool`.**
4. Quantos indices validos tem uma lista de tres elementos? **Tres: 0, 1 e 2.**
5. Mudar `appAtual` desenha automaticamente o ecra? **Nao: temos de chamar a logica de desenho.**

**Desafio:** explique o que deve acontecer se Backspace e Enter forem recebidos no mesmo evento. No exemplo do livro damos prioridade a Backspace usando `if` e `else if`.

**Checkpoint:** consiga ler o diagrama e prever a proxima app sem executar o codigo.

[Anterior](../03-ferramentas/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: ecra](../05-ecra/README.md)
