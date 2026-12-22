# Capitulo 9 - Ler o Cardputer OS real

[Anterior](../08-criar-apps/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: microSD](../10-microsd-livros/README.md)

## O que vai aprender

Encontrar o caminho de uma acao no codigo existente, compreender a paginacao e distinguir capacidades atuais de exercicios futuros.

![Camadas do projeto: entrada, estados, aplicacoes e acesso ao cartao](../../imagens/09-arquitetura.svg)

*Figura 9: mapa conceptual para orientar a leitura do firmware.*

## 1. Comecar por uma pergunta pequena

Abra [CardputerOS.cpp](../../../CardputerOS/CardputerOS.cpp). Este ficheiro coordena o ciclo principal; as responsabilidades das apps estao separadas em modulos. Escolha uma pergunta: "o que acontece quando primo Enter no menu?".

Comece em `loop()`, onde a biblioteca e atualizada e as teclas sao lidas. Depois siga `handleEnter()`. O estado `screen` decide qual regra se aplica.

O launcher apresenta cartoes com icones de cores diferentes, ajustados ao ecra horizontal de 240 x 135. A app selecionada usa a sua cor no cartao e tem um marcador claro. Q/E mudam de pagina, e as teclas 1 a 8 abrem diretamente as apps. A Biblioteca usa as setas cima/baixo para mover pela lista e esquerda/direita para paginar. A app Teclado recebe caracteres e trata Tab, Enter e Backspace sem gravar texto. Sabemos usa Wi-Fi para ler um feed RSS e mostra titulos e resumos. A mesma tecla pode ter uma acao diferente conforme o ecra.

Em Definicoes, Idioma permite escolher PT, EN, ES ou FR e guarda a escolha
na NVS. O launcher e as Definicoes acompanham a escolha; os textos das
restantes apps ainda nao estao traduzidos.

Na variante `cardputer-os`, o launcher tem sete cartoes: nao existe a app Meshtastic, `6` abre microSD e `7` abre Definicoes. As restantes apps mantem-se.

Este metodo chama-se seguir um percurso de execucao. E mais eficaz do que ler nomes ao acaso.

## 2. Mapa de funcoes

| Modulo | Responsabilidade |
| --- | --- |
| [CardputerOS.cpp](../../../CardputerOS/CardputerOS.cpp) e [Navigation.h](../../../CardputerOS/Navigation.h) | Ciclo, ecra atual e encaminhamento das teclas |
| [Launcher.cpp](../../../CardputerOS/Launcher.cpp) | Cartoes, icones e selecao das apps |
| [Ui.cpp](../../../CardputerOS/Ui.cpp) | Cabecalho, fundo, rodape e nomes abreviados |
| [BoardPins.h](../../../CardputerOS/BoardPins.h) | Pinos SPI partilhados pelo controlador e armazenamento |
| [Storage.cpp](../../../CardputerOS/Storage.cpp) | Biblioteca, explorador microSD e leitor paginado |
| [Sensors.cpp](../../../CardputerOS/Sensors.cpp) | Amostragem e apresentacao da IMU e bateria |
| [KeyboardTest.cpp](../../../CardputerOS/KeyboardTest.cpp) | Entrada de texto temporaria |
| [Sabemos.cpp](../../../CardputerOS/Sabemos.cpp) e [SabemosFeed.cpp](../../../CardputerOS/SabemosFeed.cpp) | Interface de noticias, rede e descodificacao RSS |
| [MeshUi.cpp](../../../CardputerOS/MeshUi.cpp) e [MeshtasticApp.cpp](../../../CardputerOS/MeshtasticApp.cpp) | Interface de malha e adaptador ao core |
| [Settings.cpp](../../../CardputerOS/Settings.cpp) | Ajuste do brilho |

Cada modulo guarda o seu estado interno e declara em `.h` as operacoes usadas pelos outros. `CardputerOS.cpp` encaminha os eventos; as apps nao precisam de conhecer os dados internos das restantes. O nome de uma funcao e uma pista, nao uma prova: leia tambem as condicoes e os dados que altera.

## 3. Do menu ao leitor

```mermaid
flowchart TD
    Tecla[Enter recebido no loop] --> Handler[handleEnter]
    Handler --> Ecra{Qual e o ecra?}
    Ecra -->|Menu: Biblioteca| Lista[loadLibrary e drawLibrary]
    Ecra -->|Menu: Sobre| Sobre[drawAbout]
    Ecra -->|Menu: Sensores| Sensores[updateSensors e drawSensors]
    Ecra -->|Menu: Sabemos| Feed[Configurar Wi-Fi e consultar RSS]
    Feed --> Parse[parseSabemosRss]
    Parse --> Noticias[Lista e resumo]
    Ecra -->|Biblioteca com selecao valida| Abrir[openBook]
    Abrir --> Sucesso{Ficheiro abriu?}
    Sucesso -->|Sim| Pagina[drawPage]
    Sucesso -->|Nao| Erro[Mensagem na biblioteca]
```

Uma lista vazia nao deve tentar abrir um indice inexistente. O codigo verifica se existem livros e se nao ha uma mensagem impeditiva antes de abrir.

## 4. Dados da biblioteca

Em `Storage.cpp`, `books` guarda nomes, `bookCount` indica quantos estao validos e `selectedBook` identifica a selecao.

O limite e de 40 livros por listagem. A ordem e a devolvida pelo cartao; nao existe ordenacao alfabetica implementada.

`displayName()` prepara uma apresentacao curta do nome. O nome mostrado pode ser abreviado, mas a abertura usa o nome guardado, nao a etiqueta cortada do ecra.

**Pergunta:** porque nao devemos substituir o nome completo pela etiqueta abreviada? Porque varios ficheiros podem comecar da mesma maneira e o caminho deixaria de identificar o livro certo.

## 5. Paginacao por offsets

Um offset e uma posicao em bytes a partir do inicio de um ficheiro. O primeiro offset e zero.

`pageOffsets` regista o inicio das paginas visitadas. `pageIndex` escolhe qual desses offsets usar. `nextOffset` guarda onde comecaria a proxima pagina e `hasNextPage` indica se existe mais conteudo.

Ao avancar para uma pagina nova, o programa guarda o respetivo inicio. Ao recuar, usa `seek()` para voltar a uma posicao conhecida. Assim, nao precisa de manter o livro inteiro na RAM.

Os offsets nao representam o numero de caracteres visiveis: quebras de linha e sequencias de bytes podem ocupar espaco sem desenhar uma letra.

## 6. Limites e operacoes sincronas

O leitor usa 39 colunas por 11 linhas. Cada abertura permite ate 2048 paginas. A posicao perde-se ao sair porque os offsets sao reinicializados na abertura seguinte.

`drawPage()` faz leitura sincrona: so depois de terminar volta ao ciclo de entrada. Ler uma pagina de cada vez limita o trabalho, mas nao transforma o firmware em multitarefa entre apps. Desde a fase 1 do micro-kernel, algumas apps leem sensores em tarefas proprias; o capitulo 25 explica como e porque.

A lista tambem e obtida numa operacao sincrona. Esta arquitetura e adequada para aprender, mas deve ser medida antes de prometer tempos de resposta.

### A app Sensores

O ciclo principal chama `updateSensors()`, que so consulta o hardware quando Sensores esta aberta. A IMU e lida a cada 200 ms e a bateria a cada 1000 ms, usando diferencas de `millis()` em vez de uma espera longa.

O ADV tem uma IMU BMI270: aceleracao X/Y/Z em `g` e velocidade angular X/Y/Z em `dps` (graus por segundo). O codigo verifica se acelerometro e giroscopio produziram dados e rejeita valores nao finitos. Uma falha substitui as linhas anteriores por um aviso; nao simula uma amostra com zeros.

O nivel da bateria e estimado pela tensao, em conjunto com a leitura em mV. A API deste hardware nao permite indicar corrente ou estado de carga. Para observar a bateria, use o interruptor em ON; OFF com USB pode desligar a bateria do circuito. O Cardputer ADV tambem tem um microfone MEMS; a app identifica-o como integrado, mas nao o ativa nem recolhe audio. Nao ha bussola ou sensor de temperatura ambiente integrados. Sensores adicionais dependem de perifericos ligados as portas de expansao.

O desenho usa o ecra na horizontal e atualiza apenas a zona de conteudo, mantendo cabecalho e tecla de regresso. Backspace sai e as consultas periodicas da app param. Nao existe gravacao das amostras no cartao.

**Experiencia:** abra Sensores sem microSD, incline e rode suavemente o aparelho e observe os eixos. Confirme que Backspace permite sair sem aguardar um segundo.

## 7. Seguir o caminho de saida

Ao receber Backspace no leitor, o controlador encaminha a acao para `Storage::handleBack()`. Este fecha `book` e regressa a Biblioteca ou a pasta do explorador que abriu o ficheiro.

Fechar um recurso e parte da responsabilidade de uma app. Numa futura app de notas, seria necessario considerar alteracoes pendentes antes de sair; essa regra nao existe no leitor porque ele nao edita os livros.

## 8. Erros sao estados visiveis

O projeto mostra mensagens para montagem falhada, pasta em falta, lista vazia e falhas ao abrir ou ler.

Nao substitua um erro por uma mensagem de sucesso apenas para o menu continuar bonito. Uma boa interface deve indicar o problema e oferecer uma forma de tentar novamente.

Tambem nao assuma que remover o cartao durante uma leitura sera sempre detetado imediatamente em cada ponto da API. O procedimento recomendado e sair do leitor antes de o retirar.

## 9. Exercicios de leitura

1. Localize as constantes dos pinos SPI e onde sao usadas pelo controlador e pelo armazenamento.
2. Siga a tecla R desde `CardputerOS::handleKey()` ate a nova listagem em `Storage.cpp`.
3. Procure a condicao que impede avancar depois da ultima pagina.
4. Encontre o limite de paginas.
5. Explique por que os marcadores nao persistem.

**Checkpoint:** desenhe o percurso completo "abrir livro, avancar, recuar, fechar" e indique em que pontos o ficheiro e usado.

Nao e necessario alterar codigo para concluir este capitulo.

[Anterior](../08-criar-apps/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: microSD](../10-microsd-livros/README.md)
