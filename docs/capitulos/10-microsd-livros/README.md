# Capitulo 10 - Preparar e ler livros no microSD

[Anterior](../09-firmware-real/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: gravar e testar](../11-flash-testes/README.md)

## O que vai aprender

Preparar a estrutura de livros, reconhecer limitacoes de texto e compreender o barramento SPI sem montar circuitos.

![Pasta books no cartao com dois ficheiros TXT e ligacao ao leitor](../../imagens/10-biblioteca.svg)

*Figura 10: organizacao dos ficheiros reconhecidos pelo firmware.*

## 1. Antes de formatar

Faca uma copia dos dados importantes do cartao. **Formatar apaga o conteudo.** Nao escolha discos apenas pela letra sem confirmar que correspondem ao microSD pretendido.

Use FAT32, conforme a documentacao do fabricante e o percurso deste projeto. Nao e necessario formatar um cartao ja preparado corretamente so para copiar outro livro.

O firmware atual nao formata, escreve nem apaga livros. A preparacao e feita no computador.

## 2. Criar a estrutura correta

Na raiz do cartao, crie:

```text
/
`-- books/
    |-- boas-vindas.txt
    `-- outro-livro.txt
```

Pode copiar o [exemplo de boas-vindas](../../../exemplos/boas-vindas.txt). Nao basta copiar um atalho para um ficheiro que continua no computador.

O leitor procura TXT diretamente em `books`. Nao pesquisa subpastas. Nao interpreta PDF, EPUB ou documentos de processadores de texto.

Se o editor esconder extensoes, confirme que o ficheiro nao ficou com um nome como `livro.txt.docx`.

## 3. Conteudo de teste

Crie um TXT simples com linhas como:

```text
O meu primeiro livro

Este texto vive no microSD.
Use D para avancar.
Use A para recuar.
Backspace volta a biblioteca.
```

Comece com ASCII sem acentos. Depois crie um ficheiro mais longo para testar a navegacao.

O livro deste repositorio e escrito em Markdown para leitura no computador. Copiar diretamente os capitulos para o leitor atual nao faz aparecer imagens ou diagramas. O dispositivo so apresenta texto simples, e os ficheiros `.md` nem sequer entram na listagem de TXT.

## 4. Controlos

| Tecla | Acao |
| --- | --- |
| W / S | Escolher no menu ou na biblioteca |
| Enter | Abrir |
| A / D | Pagina anterior ou seguinte |
| Backspace | Voltar |
| R na biblioteca | Remontar o cartao e atualizar a lista |

A lista tem ate 40 livros, na ordem devolvida pelo cartao. Cada abertura permite ate 2048 paginas. O nome pode ser abreviado visualmente; o ficheiro completo continua a ser a referencia usada para abrir.

Ao fechar o livro, o indice de paginas e libertado da RAM; o ficheiro no
cartao nao e alterado.

## 5. O que cabe numa pagina

O leitor usa ate 39 caracteres por linha e 11 linhas. A largura e fixa e palavras longas podem ser partidas.

Quebras de linha Windows usam habitualmente `CRLF`; Unix usa `LF`. O codigo ignora `CR` e interpreta `LF` como nova linha.

O suporte de texto e limitado: sequencias nao ASCII nao sao renderizadas integralmente e surgem como `?`. Uma fonte com acentos, so por si, nao corrigiria toda a descodificacao.

Um ficheiro vazio deve abrir sem reiniciar o equipamento, mas nao mostrara conteudo. Um ficheiro curto pode ocupar apenas uma pagina.

## 6. SPI: os fios ja estao ligados

SPI e o barramento usado para comunicar com o cartao.

| Sinal | Funcao | GPIO no ADV |
| --- | --- | --- |
| SCK | Relogio da comunicacao | 40 |
| MISO | Dados do cartao para o controlador | 39 |
| MOSI | Dados do controlador para o cartao | 14 |
| CS | Selecionar o cartao | 12 |

```mermaid
flowchart LR
    MCU[ESP32-S3] -->|SCK GPIO40| SD[microSD]
    MCU -->|MOSI GPIO14| SD
    SD -->|MISO GPIO39| MCU
    MCU -->|CS GPIO12| SD
```

As ligacoes estao dentro do aparelho. O diagrama nao e uma instrucao para acrescentar fios. O CS do microSD e diferente do CS existente no conector de expansao.

## 7. Mensagens e recuperacao

| Situacao | Acao sugerida |
| --- | --- |
| Falha no microSD | Verificar insercao e FAT32; voltar e tentar R |
| Pasta em falta | Criar `books` na raiz |
| Lista vazia | Confirmar TXT diretamente na pasta |
| Ficheiro nao abre | Verificar o ficheiro no computador e voltar a listar |
| Erro de leitura | Sair do leitor, verificar o cartao e atualizar |

Evite retirar o cartao com o livro aberto. Uma biblioteca atualizada nao garante que um cartao retirado depois continue acessivel.

## 8. Laboratorio de leitura

Prepare quatro ficheiros: um vazio, um curto, um com mais de uma pagina e um com linhas maiores do que a largura disponivel.

1. Abra cada ficheiro.
2. Confirme se existe uma proxima pagina.
3. Avance e recue quando possivel.
4. Saia e reabra o mesmo livro.
5. Observe que a posicao de leitura nao e recuperada.

**Desafio:** explique por que uma pagina nao corresponde necessariamente a 429 bytes do ficheiro, apesar de 39 vezes 11 ser 429. Considere novas linhas e bytes que nao sao desenhados.

[API e exemplo oficial microSD](https://docs.m5stack.com/en/arduino/m5cardputer/sdcard).

[Anterior](../09-firmware-real/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: gravar e testar](../11-flash-testes/README.md)
