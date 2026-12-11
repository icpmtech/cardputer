# Capitulo 3 - Preparar as ferramentas

[Anterior](../02-eletricidade-memoria/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: C++](../04-cpp/README.md)

## O que vai aprender

Abrir o projeto certo, identificar a configuracao de compilacao e separar os exercicios do firmware principal. Neste capitulo pode compilar sem gravar o equipamento.

![Sequencia de trabalho: VS Code, PlatformIO, compilacao e binario](../../imagens/03-ferramentas.svg)

*Figura 3: editar e compilar no computador sao tarefas diferentes de gravar o aparelho.*

## 1. Lista de preparacao

| Necessario | Finalidade |
| --- | --- |
| Cardputer ADV | Alvo dos exemplos |
| Cabo USB-C de dados | Comunicacao e gravacao |
| VS Code com PlatformIO IDE | Caminho principal do projeto |
| Internet na primeira preparacao | Descarregar ferramentas e bibliotecas |
| Arduino IDE, opcional | Executar os sketches independentes do livro |
| Node.js e Chrome, opcionais | Instalador web local |

Nao precisa de preparar o microSD para desenhar uma mensagem ou usar o Contador. Introduza uma variavel de cada vez no processo de aprendizagem.

## 2. Abrir a pasta, nao apenas um ficheiro

No VS Code, abra a pasta raiz deste projeto. Nela devem aparecer o [README principal](../../../README.md), a [configuracao PlatformIO](../../../platformio.ini) e a [pasta do firmware](../../../CardputerOS).

Abrir apenas um ficheiro de codigo pode dificultar a descoberta da configuracao. O PlatformIO trabalha com o projeto, nao apenas com o texto que esta no editor.

A estrutura relevante e:

```text
cardputer
|-- platformio.ini
|-- CardputerOS
|   |-- CardputerOS.ino
|   |-- CardputerOS.cpp
|   |-- Launcher.cpp
|   |-- Storage.cpp
|   `-- outros modulos das apps
|-- src
|   `-- CardputerOSAdapter.cpp
|-- docs
|-- scripts
`-- web
```

O ficheiro `.ino` apenas identifica a organizacao do sketch. Os pontos de entrada estao em `CardputerOS.cpp`, e as apps estao nos restantes modulos. No build integrado, `src/CardputerOSAdapter.cpp` inclui o controlador e o filtro de fontes acrescenta os modulos separados. O ambiente `cardputer-os` compila o controlador diretamente, sem o core Meshtastic.

## 3. Ler o platformio.ini

No ambiente atual:

- A pasta de fontes PlatformIO e `src`; o filtro do ambiente inclui tambem os modulos em `CardputerOS`.
- `env:cardputer-adv` da nome a configuracao.
- A configuracao herdada usa `platformio/espressif32@6.13.0`.
- `m5stack-stamps3` e a definicao de placa utilizada para compilar.
- `framework = arduino` escolhe o ambiente de programacao.
- `board_upload.flash_size = 8MB` define a flash do alvo.
- `lib_deps` inclui M5Cardputer 1.1.1.

O identificador generico de placa usado aqui segue a abordagem de configuracao do fabricante para PlatformIO. Nao significa que o hardware tenha deixado de ser um ADV.

As flags USB permitem a configuracao de USB nativo usada pelo projeto. Nao as altere ao acaso para resolver uma porta ausente: primeiro confirme cabo, modo de download e configuracao.

## 4. Primeira compilacao, sem upload

Abra o terminal do PlatformIO no VS Code e execute:

```powershell
platformio run -e cardputer-adv
```

Em alternativa, use **Build** na interface do PlatformIO.

Para a variante mais pequena, sem Meshtastic e sem malha LoRa:

```powershell
platformio run -e cardputer-os
```

Este ambiente instala apenas M5Cardputer e as bibliotecas Arduino necessarias. A versao completa continua no ambiente `cardputer-adv`.

```mermaid
flowchart LR
    Codigo[Codigo C++] --> Config[Configuracao]
    Config --> Dependencias[Bibliotecas e ferramentas]
    Dependencias --> Compilar[Compilar e ligar]
    Compilar --> Binario[Binarios na pasta .pio]
    Binario -. passo separado .-> Gravar[Gravar dispositivo]
```

A primeira execucao pode descarregar muitos ficheiros. Espere pelo resultado final. **SUCCESS** confirma a compilacao; nao comprova um teste no ecra.

Se surgir um erro, guarde a primeira mensagem util e consulte o [capitulo 12](../12-diagnostico-evolucao/README.md). Nao instale varias versoes de ferramentas em simultaneo sem perceber qual esta a ser usada.

## 5. Preparar sketches independentes

Os exemplos completos dos capitulos 5 e 7 sao materiais de estudo, nao ficheiros ja integrados no OS. Para os executar no Arduino IDE:

1. Crie uma pasta fora deste projeto chamada `MeuPrimeiroOS`.
2. Crie dentro dela `MeuPrimeiroOS.ino`.
3. Cole apenas um sketch completo de cada vez.
4. Instale o pacote de placas M5Stack e selecione **M5Cardputer**.
5. Instale M5Cardputer e as dependencias pedidas pelo gestor.
6. Compile primeiro; so grave depois de aceitar substituir o firmware atual.

Para as funcionalidades atuais, incluindo bateria, use pacote M5Stack >= 3.2.3, M5Cardputer >= 1.1.1, M5Unified >= 0.2.10 e M5GFX >= 0.3.0 no Arduino IDE. O caminho Arduino e o caminho PlatformIO gerem ferramentas separadamente; os numeros das suas plataformas nao sao diretamente equivalentes.

## 6. Regras para nao misturar programas

Um programa Arduino precisa de uma unica definicao de `setup()` e de `loop()`. Colar dois exemplos completos na mesma pasta causa conflitos.

Tambem nao copie o exemplo Contador para a pasta de firmware principal sem planear substituir o programa. O PlatformIO pode compilar todos os fontes dessa pasta.

Uma organizacao simples para aprender e:

- Projeto original: leitura e evolucao do Cardputer OS.
- Pasta externa: uma experiencia pequena de cada vez.
- Notas pessoais: resultado observado e alteracao feita.

## 7. Atividade e checkpoint

1. Localize a opcao que define a pasta de codigo.
2. Execute apenas Build.
3. Registe se terminou com sucesso ou qual foi o primeiro erro.
4. Confirme que nao escolheu Upload.

**Perguntas:** onde se define a biblioteca? O ficheiro binario e o mesmo que o codigo C++? Que acao ainda falta para executar a nova versao no aparelho?

**Respostas:** em `lib_deps`; nao, o binario e resultado da compilacao; falta gravar e testar.

[Preparacao Arduino oficial](https://docs.m5stack.com/en/arduino/m5cardputer/program).

[Anterior](../02-eletricidade-memoria/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: C++](../04-cpp/README.md)
