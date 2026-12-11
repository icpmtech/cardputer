# Capitulo 15 - Explorar o microSD e ajustar o ecra

[Anterior](../14-sabemos/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../16-mesh-kit/README.md)

## O que vai aprender

Navegar por pastas no microSD, abrir ficheiros TXT, reconhecer erros e compreender como o launcher desenha cartoes com icones. Vai tambem ajustar o brilho do ecra.

![Cartoes do explorador microSD e das definicoes, com pastas e ficheiros](../../imagens/15-microsd-definicoes.svg)

*Figura 15: representacao conceptual do menu e do explorador.*

## 1. Biblioteca e explorador

A **Biblioteca** continua a listar livros TXT diretamente em `/books`. A nova app **microSD** comeca na raiz `/` e permite entrar noutras pastas. Abre ficheiros `.txt`, incluindo a extensao em maiusculas; outros formatos sao listados, mas nao abrem. PDF, EPUB e imagens nao sao interpretados no aparelho.

O firmware abre os ficheiros apenas para leitura: nao escreve, apaga nem formata o cartao. Use FAT32 e faca copia de seguranca no computador antes de alterar os seus dados.

```text
/
|-- books/
|   `-- livro.txt
`-- notas/
    `-- exemplo.TXT
```

## 2. Escolher uma app e navegar

O launcher tem duas paginas de cartoes, cada um com nome e icone. Na primeira pagina use W/S/A/D; Q ou E troca de pagina. Na segunda pagina, A/D escolhe **microSD** ou **Definicoes**. Tambem pode premir `7` ou `8` diretamente no menu.

| Tecla | Na app microSD |
| --- | --- |
| W / S | Escolher um item |
| Enter | Entrar numa pasta ou abrir um TXT |
| Backspace | Subir uma pasta; na raiz, voltar ao menu |
| R | Remontar o cartao e atualizar a pasta atual |
| A / D | Recuar / avancar paginas de um TXT aberto |

`[D]` marca uma pasta e `[F]` um ficheiro. Depois de ler um TXT, Backspace regressa a pasta em que estava. O ecra abrevia nomes longos, mas o caminho completo e usado para abrir. Cada pasta mostra ate 40 itens na ordem devolvida pelo cartao; se houver mais, surge um aviso. O caminho completo tem limite de 240 bytes.

O leitor partilha os limites da Biblioteca: ate 2048 paginas por abertura e texto ASCII, com outros caracteres apresentados como `?`. A posicao de leitura nao e guardada. Nao retire o cartao enquanto um ficheiro estiver aberto.

## 3. Definicoes

Abra **Definicoes** com `8` e use A/D para ajustar o brilho entre 25% e 100%, em passos de 25%. Backspace volta ao menu. A escolha permanece enquanto o firmware estiver ligado, mas nao e guardada no cartao nem na flash: ao reiniciar volta a 100%.

## 4. Percurso dos dados

```mermaid
flowchart LR
    Menu[Cartao microSD] --> Montar[Montar cartao]
    Montar --> Pasta[Listar pasta]
    Pasta -->|Pasta| Pasta
    Pasta -->|TXT| Leitor[Leitor paginado]
    Pasta -->|Outro formato| Erro[Mostrar formato nao suportado]
    Leitor -->|Backspace| Pasta
```

Em [Storage.cpp](../../../CardputerOS/Storage.cpp), `loadExplorer` monta o cartao quando necessario, abre a pasta atual e limita a lista. `openExplorerEntry` distingue pastas de ficheiros, verifica o tamanho do caminho e reutiliza `openBook` para ler um TXT. O leitor guarda a origem para regressar ao explorador ou a Biblioteca.

No [Launcher.cpp](../../../CardputerOS/Launcher.cpp), `drawMenu` desenha o cartao e chama `drawAppIcon` para cada app. O icone do microSD e desenhado com pequenos retangulos; nao e uma imagem lida do cartao. Assim, o menu continua visivel mesmo sem microSD.

O ajuste das definicoes chama a API do ecra com um valor proporcional entre 0 e 255:

```cpp
M5Cardputer.Display.setBrightness(brightnessPercent * 255 / 100);
```

O trecho esta em [Settings.cpp](../../../CardputerOS/Settings.cpp); o [controlador](../../../CardputerOS/CardputerOS.cpp) encaminha as teclas para essa app. O trecho nao substitui o programa completo.

## 5. Erros e verificacoes

- **Falha no microSD:** confirme a insercao e o formato FAT32 e prima R.
- **Pasta inacessivel:** volte atras e verifique o cartao no computador.
- **Formato nao suportado:** selecione um TXT; renomear um PDF nao o transforma em texto.
- **Caminho demasiado longo:** reduza nomes de pastas ou mova o ficheiro no computador.
- **Lista limitada:** reduza o numero de itens na pasta para ver os restantes.

Os testes no computador simulam o cartao e o ecra. Confirme tambem num Cardputer ADV real com cartao ausente, pasta vazia, subpasta, TXT, formato nao suportado e brilho; a simulacao nao substitui o hardware.

## 6. Exercicios

1. Abra os dois TXT da estrutura de exemplo e volte a raiz.
2. Tente abrir um ficheiro de outro formato e observe a mensagem.
3. Explique por que o cartao nao precisa estar presente para desenhar o icone.
4. Ajuste o brilho, reinicie e confirme que a definicao nao e persistente.

[Anterior](../14-sabemos/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../16-mesh-kit/README.md)
