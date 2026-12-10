# Capitulo 8 - Como adicionar novas apps

[Anterior](../07-primeiro-os/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: firmware real](../09-firmware-real/README.md)

## O que vai aprender

Transformar a ideia de uma app num conjunto de responsabilidades e integrar uma app Ajuda no exercicio do capitulo 7. Os trechos deste capitulo substituem partes desse exercicio; nao sao um segundo sketch para colar inteiro.

![Tres pilares de uma app: dados, apresentacao e entrada](../../imagens/08-contrato-app.svg)

*Figura 8: o contrato minimo de uma app integrada no nosso firmware.*

## 1. Uma app precisa de um contrato

Antes de programar, escreva:

- Qual a tarefa da app?
- Que dados utiliza?
- Como se entra e sai?
- Que teclas aceita?
- O que acontece num erro?
- O que fica guardado quando muda de ecra?

Para **Ajuda**, as respostas sao simples: mostra os controlos, nao altera dados, abre pelo menu e fecha com Backspace.

Para uma app de notas, as respostas seriam mais exigentes: seria preciso escolher ficheiro, tamanho maximo, politica de gravacao e mensagens de falha. Essa app continua a ser uma ideia futura, nao uma funcionalidade implementada pelo livro.

```mermaid
flowchart LR
    Menu[Entrada pelo menu] --> Estado[Estado da app]
    Estado --> Desenho[Apresentacao]
    Teclas[Teclas permitidas] --> Estado
    Estado --> Dados[Dados da app]
    Estado -->|Backspace| Regresso[Regresso ao menu]
```

## 2. Acrescentar um estado

No exemplo anterior, substitua a definicao de `App` por:

```cpp
enum class App { Menu, Contador, Sobre, Ajuda };
```

Isto apenas permite representar o novo estado. Ainda nao existe um caminho de abertura nem um desenho para ele.

## 3. Tornar o menu coerente

Com tres opcoes, a troca `1 - selecionado` deixou de servir. Para reduzir a possibilidade de associar uma etiqueta a uma app errada, use duas listas correspondentes:

```cpp
constexpr int totalOpcoes = 3;
const char* nomes[totalOpcoes] = {"Contador", "Sobre", "Ajuda"};
const App destinos[totalOpcoes] = {
  App::Contador, App::Sobre, App::Ajuda
};
```

Coloque estas declaracoes depois do `enum`, fora das funcoes. O indice zero significa Contador nas duas listas, um significa Sobre e dois significa Ajuda.

Na parte Menu de `desenhar()`, substitua as duas opcoes escritas manualmente por:

```cpp
for (int i = 0; i < totalOpcoes; ++i) {
  ecra.setCursor(4, 36 + i * 16);
  ecra.print(i == selecionado ? "> " : "  ");
  ecra.print(nomes[i]);
}
```

Mantenha o titulo e o rodape. As linhas das opcoes ficam em Y 36, 52 e 68, sem ocupar o rodape.

## 4. Atualizar abertura e navegacao

Dentro do ramo de Enter no Menu, substitua a expressao que escolhia entre apenas duas apps por:

```cpp
appAtual = destinos[selecionado];
```

Mantenha a regra de incremento quando a app e Contador. Nao altere a prioridade de Backspace.

No ramo de caracteres do Menu, substitua o ciclo anterior pelo seguinte:

```cpp
for (char tecla : keys.word) {
  if (tecla == 's' || tecla == 'S') {
    selecionado = (selecionado + 1) % totalOpcoes;
    break;
  }
  if (tecla == 'w' || tecla == 'W') {
    selecionado = (selecionado + totalOpcoes - 1) % totalOpcoes;
    break;
  }
}
```

O valor inicial continua a ser zero. Estas operacoes mantem o indice no intervalo de zero a dois.

## 5. Nao deixar um else mostrar a app errada

No capitulo 7, o ultimo `else` desenha Sobre porque so existiam tres estados. Agora precisa de distinguir Sobre de Ajuda.

Mantenha os ramos Menu e Contador. Substitua o ultimo ramo por:

```cpp
} else if (appAtual == App::Sobre) {
  ecra.println("SOBRE");
  ecra.setCursor(4, 40);
  ecra.print("A minha primeira app no ADV");
  ecra.setCursor(4, 112);
  ecra.print("Backspace: menu");
} else if (appAtual == App::Ajuda) {
  ecra.println("AJUDA");
  ecra.setCursor(4, 36);
  ecra.print("W/S: escolher no menu");
  ecra.setCursor(4, 52);
  ecra.print("Enter: abrir ou contar");
  ecra.setCursor(4, 68);
  ecra.print("Backspace: voltar");
}
```

O trecho inclui a passagem entre ramos: adapte-o na cadeia existente, sem duplicar chavetas.

Esta e uma alteracao do exercicio, nao do [Cardputer OS real](../../../CardputerOS/CardputerOS.cpp). Nao procure a app Ajuda no firmware principal antes de a implementar explicitamente nesse projeto.

## 6. Verificacao da integracao

| Teste | Resultado esperado |
| --- | --- |
| Descer tres vezes a partir de Contador | Volta a Contador |
| Subir uma vez a partir de Contador | Seleciona Ajuda |
| Abrir cada etiqueta | Mostra a app correspondente |
| Backspace em Ajuda | Volta ao menu |
| Enter em Contador | Continua a contar |
| Enter em Sobre ou Ajuda | Nao altera a app |

Se o cursor chega a um item mas abre outro, verifique a correspondencia entre `nomes` e `destinos`.

## 7. Quando separar ficheiros

Enquanto o exemplo e pequeno, um unico ficheiro facilita a leitura. Quando cada app tiver bastante codigo, pode separar declaracoes em `.h` e implementacoes em `.cpp`.

Nao crie novos `setup()` e `loop()` para cada app. O programa continua a ter um ponto de inicializacao e um ciclo principal; estes chamam as funcoes necessarias.

Uma divisao util deve reduzir a confusao, nao esconder uma simples mudanca de estado atras de muitas camadas.

## 8. Exercicio de projeto

Desenhe uma app de notas sem a implementar:

1. Defina um limite de texto.
2. Mostre como indicar alteracoes por guardar.
3. Planeie confirmacao antes de substituir um ficheiro.
4. Escreva a mensagem para uma falha de gravacao.
5. Defina o que acontece ao premir Backspace com alteracoes pendentes.

**Checkpoint:** explique a diferenca entre mostrar o nome de uma app no menu e integrar o seu comportamento.

[Anterior](../07-primeiro-os/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: firmware real](../09-firmware-real/README.md)
