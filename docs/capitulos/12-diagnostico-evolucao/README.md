# Capitulo 12 - Diagnosticar, rever e evoluir

[Anterior](../11-flash-testes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: perifericos e conectividade](../13-perifericos-externos/README.md)

## O que vai aprender

Separar sintomas de causas, testar uma hipotese de cada vez e escolher a proxima evolucao do OS sem confundir ideias com funcionalidades prontas.

![Ciclo de diagnostico: observar, formular hipotese, testar e registar](../../imagens/12-diagnostico.svg)

*Figura 12: um processo repetivel e mais util do que alterar varias coisas ao acaso.*

## 1. Comecar pela observacao

"Nao funciona" nao identifica o problema. Uma observacao util e: "a compilacao terminou, o upload nao foi feito e o ecra continua a mostrar o menu antigo".

Nesse exemplo, mostrar o programa antigo e esperado. A etapa em falta e a gravacao, nao necessariamente uma correcao do C++.

Registe quatro coisas:

1. O que esperava que acontecesse.
2. O que aconteceu realmente.
3. A ultima alteracao feita.
4. A mensagem de erro exata, se existir.

Nao partilhe credenciais ou dados pessoais ao pedir ajuda. Para diagnosticar um menu normalmente bastam o codigo relevante, a configuracao e o erro.

## 2. Um ciclo de investigacao

```mermaid
flowchart TD
    Observar[Descrever o sintoma] --> Hipotese[Escolher uma hipotese]
    Hipotese --> Teste[Fazer uma alteracao pequena]
    Teste --> Resultado{Resultado esperado?}
    Resultado -->|Sim| Confirmar[Repetir e registar a correcao]
    Resultado -->|Nao| Rever[Rever a hipotese com a nova evidencia]
    Rever --> Hipotese
    Confirmar --> Regressao[Testar o comportamento anterior]
```

Evite alterar simultaneamente placa, biblioteca, cabo e codigo. Mesmo que o problema desapareca, nao sabera o que o resolveu.

## 3. Tabela de sintomas

| Sintoma | Primeira verificacao |
| --- | --- |
| Nao aparece porta USB | Cabo de dados, conector e modo G0 |
| Porta COM mudou | Atualizar a selecao; nao fixar uma porta antiga |
| Porta ocupada | Fechar o monitor serie ou programa conhecido que a utiliza |
| `platformio` nao encontrado | Abrir terminal do PlatformIO e verificar instalacao do Core |
| Download interrompido | Distinguir falha de rede de erro no codigo; repetir de forma controlada |
| `setup` ou `loop` duplicados | Separar sketches completos |
| Erro ao compilar | Ler o primeiro erro util, nao apenas a ultima linha |
| Programa antigo no ecra | Confirmar que compilou, empacotou e gravou a versao nova |
| Instalador sem firmware | Executar o empacotador depois de uma compilacao bem-sucedida |
| Web Serial indisponivel | Chrome de computador, localhost ou HTTPS |
| Porta web 8090 ocupada | Identificar o servico, sem interromper processos desconhecidos |
| Falha no microSD | FAT32, insercao e nova tentativa com R |
| Lista vazia | TXT diretamente em `/books` |
| Acentos mostram `?` | Limitacao atual de texto ASCII |
| Perde pagina ao sair | Nao existe marcador persistente |
| IMU nao detetada | Confirmar modelo ADV, biblioteca e reiniciar |
| IMU sem amostra valida | A leitura nao atualizou ambos os sensores ou devolveu valores invalidos |
| Bateria indisponivel ou nivel estranho | Confirmar interruptor em ON; o nivel e uma estimativa por tensao |

Uma mensagem pode ter varias causas. A tabela sugere o primeiro passo, nao uma garantia.

## 4. Validar uma correcao

Se corrigiu a abertura de um livro, nao teste apenas esse livro:

- Tente um livro curto e outro com varias paginas.
- Verifique o caminho de regresso.
- Tente uma biblioteca vazia.
- Confirme que uma falha continua a ser apresentada.

Isto e uma verificacao de regressao: garantir que a alteracao nao estragou comportamento anterior relacionado.

Evite escrever testes que apenas repetem o valor de uma constante. Um teste util observa uma regra: por exemplo, nao avancar para uma pagina inexistente.

## 5. Estado real do projeto

| Capacidade | Situacao |
| --- | --- |
| Menu, Biblioteca, Sensores e Sobre | Implementados no firmware |
| IMU e bateria em tempo real | Implementadas na app Sensores |
| Leitura de TXT e navegacao | Implementadas com limites documentados |
| Instalador Chrome por USB | Implementado separadamente no computador |
| Contador | Exemplo didatico do capitulo 7 |
| Ajuda | Exercicio de integracao do capitulo 8 |
| Notas, brilho configuravel, marcadores | Ideias futuras |
| Unicode completo | Nao implementado |
| Apps externas carregadas do cartao | Nao implementadas |
| Kernel proprio e isolamento de apps | Fora do objetivo atual |

O livro descreve tanto o que existe como o que se pode aprender a construir. Nao confunda os dois ao apresentar o projeto.

## 6. Escolher a proxima app

Uma boa proxima etapa tem objetivo pequeno e criterios observaveis.

Exemplo de proposta, ainda nao implementada: "uma app Ajuda no firmware principal que abre pelo menu, mostra tres controlos e regressa com Backspace".

Antes de escrever:

1. Desenhe o menu alterado.
2. Defina o estado novo.
3. Escolha as teclas.
4. Decida o que fazer com entradas irrelevantes.
5. Escreva os testes esperados.
6. Implemente e compile.
7. Teste no aparelho e atualize a documentacao.

Para notas, acrescente confirmacao de escrita e tratamento de falhas. Para marcadores, pense na identidade do ficheiro e no que acontece se mudar o livro. Para Unicode, pense em descodificacao e fontes.

## 7. Glossario de revisao

| Termo | Significado |
| --- | --- |
| Firmware | Programa gravado no equipamento |
| Biblioteca de codigo | Funcoes reutilizaveis |
| Biblioteca de livros | Lista de TXT do cartao |
| Compilador | Ferramenta que converte codigo |
| Bootloader | Componente de arranque |
| Particao | Regiao organizada da flash |
| Offset | Posicao a partir do inicio |
| Estado | Situacao atual do programa |
| Web Serial | API de comunicacao serie do navegador |
| Regressao | Perda de comportamento que antes funcionava |

## 8. Projeto final e autoavaliacao

Sem copiar a resposta imediatamente:

1. Desenhe o percurso entre Menu, Biblioteca e Leitor.
2. Explique onde vivem programa, livros e selecao atual.
3. Descreva como criar uma terceira opcao no menu do exercicio.
4. Explique a diferenca entre Build, imagem web e Install.
5. Proponha um teste de erro para a app que deseja construir.

Concluiu o percurso inicial quando consegue explicar essas escolhas e demonstrar um comportamento no dispositivo sem apresentar apenas uma mensagem de compilacao.

## Fontes para continuar

- [README do projeto](../../../README.md).
- [Firmware atual](../../../CardputerOS/CardputerOS.cpp).
- [Skill para assistentes de IA](../../../.github/skills/cardputer-adv/SKILL.md).
- [Hardware e pinagem ADV](https://docs.m5stack.com/en/core/Cardputer-Adv).
- [Programacao Arduino](https://docs.m5stack.com/en/arduino/m5cardputer/program).
- [Teclado](https://docs.m5stack.com/en/arduino/m5cardputer/keyboard).
- [microSD](https://docs.m5stack.com/en/arduino/m5cardputer/sdcard).
- [ESP Web Tools](https://esphome.github.io/esp-web-tools/).

[Anterior](../11-flash-testes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: perifericos e conectividade](../13-perifericos-externos/README.md)
