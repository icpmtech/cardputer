# Capitulo 18 - Mercado financeiro (experimental)

[Anterior](../17-instalar-apps-microsd/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../19-wifi-csi/README.md)

## Objetivo

Compreender a app **Mercado**: como pesquisa um instrumento financeiro,
mostra a cotacao e um grafico simples, guarda a ultima cotacao no microSD e
como o codigo esta dividido em modulos com uma responsabilidade cada.

![Mercado: pesquisa, cotacao e cache no microSD](../../imagens/18-mercado-financeiro.svg)

*Figura 18.1: percurso dos dados da pesquisa ate a cache. Representacao conceptual.*

**Experimental:** esta app esta disponivel apenas na variante **Lite
experimental** (tecla `M` no launcher). Foi experimentada num Cardputer ADV
com o espelho de depuracao do [capitulo 20](../20-espelho-depuracao/README.md)
e os testes automatizados passam, mas continua experimental: a Yahoo Finance
pode mudar ou bloquear os enderecos sem aviso.

## 1. O que a app faz e o que nao faz

A app **Mercado** pesquisa um simbolo ou nome de empresa, mostra a sua
cotacao mais recente, um grafico do fecho diario do ultimo mes e, se
pedido, algumas noticias recentes. Os dados vem dos enderecos publicos (nao
oficiais) `query1.finance.yahoo.com` e `feeds.finance.yahoo.com`, pela mesma
rede Wi-Fi ja usada pela app Sabemos ou configurada em Definicoes.

**O que NAO e:** nao e uma plataforma de compra e venda, nao coloca ordens,
nao garante que o preco mostrado e o preco de mercado nesse instante e nao
constitui aconselhamento financeiro. A Yahoo Finance pode atrasar, limitar
ou bloquear estes enderecos sem aviso, por serem publicos mas nao oficiais;
a app mostra um erro em vez de inventar um preco quando isso acontece.

## 2. Arquitetura em modulos

O pedido original foi para dividir o codigo em modulos, cada um com uma
responsabilidade clara. Num firmware sem classes abstratas nem heranca,
isto traduz-se em separar ficheiros por aquilo que cada um conhece:

| Modulo | Conhece | Nao conhece |
| --- | --- | --- |
| `MarketTypes.h` | A forma de uma cotacao e de um resultado de pesquisa | Rede, JSON ou microSD |
| `MarketJson` | Como ler um numero, texto ou array por chave num JSON | O significado das chaves da Yahoo Finance |
| `MarketParser` | As chaves concretas da Yahoo Finance (`regularMarketPrice`, `quotes`, ...) | HTTP, tempos limite ou o microSD |
| `MarketFormat` | Como transformar uma cotacao em texto e vice-versa | Ficheiros ou o cartao |
| `MarketCache` | Onde e como gravar e ler esse texto no microSD | O significado dos campos |
| `MarketApi` | Pedidos HTTPS, cabecalhos e tempos limite | O ecra ou o teclado |
| `Market` | O ecra, o teclado e quando pedir dados novos ou em cache | Nao faz pedidos de rede nem conhece o formato do JSON diretamente |

Cada modulo testa-se sozinho: `MarketJson` e `MarketParser` com texto JSON
gravado em teste (sem rede nem hardware); `MarketFormat` e `MarketCache` com
um microSD simulado; `Market` com um teclado simulado. So o transporte HTTPS
dentro de `MarketApi` exige o Cardputer real, pela mesma razao que a app
Sabemos tambem so testa esse troco no aparelho.

```mermaid
flowchart LR
    UI[Market: ecra e teclado] --> Api[MarketApi: pedidos HTTPS]
    Api --> Parser[MarketParser: le o JSON]
    Parser --> Json[MarketJson: utilitario generico]
    UI --> Cache[MarketCache: grava e le]
    Cache --> Format[MarketFormat: texto <-> cotacao]
    Api -->|Wi-Fi| Yahoo[(Yahoo Finance)]
    Cache -->|microSD| Ficheiro[/mercado-SIMBOLO.txt/]
```

**Leitura do diagrama:** o ecra nunca fala diretamente com a rede nem com o
formato do ficheiro; passa sempre por `MarketApi` ou por `MarketCache`. Isto
permite, por exemplo, trocar a fonte de dados no futuro sem alterar o ecra,
desde que o novo modulo continue a preencher os mesmos tipos.

## 3. Como pesquisar e ler uma cotacao

1. Ligue-se a uma rede Wi-Fi autorizada pela app Sabemos ou em
   **Definicoes** (tecla `W`, variante Lite experimental).
2. Abra **Mercado** com `M` no launcher.
3. Escreva um nome de empresa ou um simbolo (por exemplo `AAPL`) e prima
   Enter.
4. Escolha um resultado com as setas cima/baixo e prima Enter. Se a
   pesquisa nao encontrar nada, Enter usa diretamente o texto escrito como
   simbolo.
5. O ecra mostra o preco, a variacao percentual, o intervalo do dia, o
   intervalo de 52 semanas, o volume negociado (formatado de forma compacta,
   por exemplo `41.3M`) e um grafico do fecho diario do ultimo mes.
   `N` abre a **lista de noticias** do simbolo (setas escolhem, Enter abre o
   artigo, Backspace volta); `A` define um **alerta de preco**; `R`
   atualiza a cotacao; `L` liga ou desliga a atualizacao automatica
   ("ao vivo"). Com o som ligado nas Definicoes, cada atualizacao toca duas
   notas a subir, duas a descer ou um tique se o preco nao mudou.

![Resultados da pesquisa](../../imagens/ecras/mercado-resultados.png)

*Figura 18.2: resultados da pesquisa por "aapl".*

![Ecra de cotacao](../../imagens/ecras/mercado-cotacao.png)

*Figura 18.3: cotacao com intervalo do dia, 52 semanas, grafico, volume, origem dos dados, noticias e alerta.*

![Lista de noticias](../../imagens/ecras/mercado-noticias.png)

*Figura 18.4: lista de noticias navegavel; Enter abre o artigo.*

Os alertas, os sons e a lista de noticias sao explicados em detalhe no
[capitulo 21](../21-som-alertas-redes/README.md).

### Cotacao em tempo real ("ao vivo")

Premir `L` no ecra de cotacao liga um modo de atualizacao automatica: a app
volta a pedir so o preco (sem noticias) a cada 15 segundos, numa tarefa
propria que nunca interfere com uma pesquisa ou atualizacao manual em
curso. Enquanto ligado, aparece um indicador `AUTO Xs` com a contagem
decrescente ate ao proximo pedido. Atualizar manualmente com `R` no mesmo
simbolo mantem o modo ligado; escolher outro simbolo ou sair da app
desliga-o sempre, para nunca ficar a pedir dados de um instrumento que ja
nao esta visivel.

Simbolos de indices costumam comecar por `^` (por exemplo `^GSPC`); a app
aceita esse caracter na pesquisa e substitui-o por `_` apenas no nome do
ficheiro de cache, nunca no pedido feito a Yahoo Finance.

## 4. Cache no microSD

Depois de obter uma cotacao com sucesso, a app grava-a em
`/mercado-<SIMBOLO>.txt` na raiz do cartao, substituindo qualquer versao
anterior desse mesmo simbolo. O ficheiro e texto simples, uma linha por
campo:

```
schema=1
symbol=AAPL
name=Apple Inc.
currency=USD
price=338.6500
changePercent=-0.8140
dayHigh=342.3530
dayLow=338.1700
weekHigh52=360.8300
weekLow52=243.4200
closes=354.8800,356.2700,352.7800,...
```

Se o pedido de cotacao falhar (por exemplo, sem Wi-Fi ou com a Yahoo
Finance indisponivel), a app tenta carregar esta cache antes de mostrar um
erro, e assinala claramente **"Dados: em cache"** em vez de **"Dados: ao
vivo"**. As noticias nao ficam em cache: sem rede, a app mostra o grafico e
a cotacao antiga, mas nao noticias antigas como se fossem novas. O ficheiro
pode ser lido no explorador **microSD**, como qualquer outro TXT.

## 5. Controlos

| Fase | Tecla | Acao |
| --- | --- | --- |
| Pesquisa | Letras e numeros | Escrever o nome ou simbolo |
| Pesquisa | Enter | Procurar |
| Pesquisa | Backspace | Apagar um caracter; sem texto, volta ao menu |
| Resultados | Setas cima/baixo | Mover a selecao |
| Resultados | Enter | Abrir a cotacao do resultado selecionado |
| Resultados | Backspace | Voltar a pesquisa |
| Cotacao | `N` | Abrir a lista de noticias |
| Cotacao | `A` | Definir ou apagar um alerta de preco |
| Noticias | Setas e Enter | Escolher e abrir um artigo; Backspace volta |
| Alerta | Digitos, `.`, Enter, `X` | Escrever o alvo, guardar, apagar |
| Cotacao | `R` | Atualizar a cotacao e as noticias |
| Cotacao | `L` | Ligar ou desligar a atualizacao automatica ("ao vivo") |
| Cotacao | Backspace | Voltar a pesquisa |
| Qualquer fase | `Fn`+Backspace | Voltar diretamente ao launcher |

## 6. Erros e limites conhecidos

- **Sem Wi-Fi:** a app indica isso de imediato e nao tenta a rede; tente
  outra vez depois de se ligar em Definicoes ou no Sabemos.
- **Yahoo Finance indisponivel ou a bloquear:** mostra o erro HTTP e o
  respetivo codigo (por exemplo `Falha HTTP: 403` ou `Falha de ligacao
  (codigo -1)` para falhas de rede antes de chegar uma resposta), e tenta
  a cache antes de desistir.
- **Resposta maior do que o esperado:** a app limita o tamanho lido (ate
  24 KB para a cotacao e 16 KB para as noticias). Na cotacao assinala o
  excesso; nas noticias aceita um feed cortado e usa so os itens completos,
  ignorando o ultimo incompleto.
- **Nao cancela um pedido em curso:** ao sair com `Fn`+Backspace durante
  "A pesquisar..." ou "A carregar...", o pedido em segundo plano continua
  e so atualiza o ecra se a app Mercado ainda estiver aberta quando
  terminar.
- **Ligacoes persistentes:** a leitura do corpo para assim que o tamanho
  indicado em `Content-Length` e atingido, em vez de esperar que o
  servidor feche a ligacao; a Yahoo Finance mantem a ligacao aberta
  (`keep-alive`), e sem esta verificacao a app aguardava ate ao tempo
  limite mesmo apos uma resposta HTTP 200 completa.
- **Grafico so com o ultimo mes:** o historico mostrado e sempre o fecho
  diario dos ultimos ~30 dias; a app nao oferece ainda outros periodos.
- **Nomes muito longos ou com acentos** sao abreviados ou simplificados
  para caberem no ecra pequeno, tal como acontece no leitor Sabemos.
- **Pilha da tarefa de cotacao:** a cotacao e ate oito noticias ocupavam
  quase 4 KB na pilha da tarefa que faz os dois pedidos HTTPS (cotacao e
  noticias). Nos primeiros testes, isso esgotava a pilha de 8 KB e
  reiniciava o aparelho a meio do pedido, deixando o ecra preto. A lista
  temporaria usa heap durante o pedido e a pilha da tarefa de detalhe
  subiu para 12 KB. As listas residentes guardam apenas titulo, resumo e
  autor, poupando 3200 bytes na variante Arduino sem alterar o ecra.

## 7. Simulador de rede (sem hardware)

O bloco que mais falhava sem hardware real era a leitura do corpo HTTP. O
teste `market_api_device_test.cpp` simula um servidor controlado pelo
proprio teste (um "guiao" com o codigo HTTP, o corpo e se a ligacao se
mantem aberta), e reproduz exatamente o cenario que causava o bug descrito
acima: resposta completa, HTTP 200, ligacao "keep-alive" que nunca fecha
sozinha. O teste confirma que o pedido termina quase de imediato (sem se
aproximar do tempo limite de 8 segundos) e devolve os dados corretos, alem
de cobrir erros HTTP reais, respostas maiores do que o limite e a ausencia
de Wi-Fi. Isto nao substitui o teste no Cardputer real, mas prova o
comportamento do codigo sem depender dele.

## 8. Galeria visual de testes (UI/UX sem hardware)

Para rever como cada ecra realmente fica desenhado sem precisar do
Cardputer, `tests/host/ui_snapshot_tool.cpp` conduz a app Mercado, atraves
do mesmo simulador de rede do ponto anterior, por dez cenarios reais:
pesquisa vazia e com texto, resultados (com e sem correspondencia),
cotacao a subir e a descer, noticias, modo ao vivo, sem Wi-Fi e um erro de
rede real (`Falha HTTP: 404`). Cada ecra e gravado como uma lista ordenada
de comandos de desenho (retangulos, linhas, texto com posicao e cor) num
ficheiro JSON, sem depender de nenhuma biblioteca grafica.

`scripts/Render-UiSnapshots.py` (usa a biblioteca Pillow, ver
`scripts/requirements-ui-snapshots.txt`) converte esses JSON em imagens PNG
ampliadas e numa galeria `index.html` para revisao rapida no browser.
`tests\host\Snapshot-Ui.ps1` faz os dois passos de uma vez:

```powershell
.\tests\host\Snapshot-Ui.ps1
```

Isto gera `.pio\ui-snapshots\json\index.html` com as dez capturas. E a
mesma tecnica que confirmou visualmente as duas correcoes deste capitulo:
o preco mostra a cor certa consoante a variacao, o volume aparece
formatado (`Vol: 52.2M`), o indicador `AUTO Xs` aparece com o modo ao vivo
ligado, e um erro de rede real mostra o codigo HTTP exato em vez de uma
mensagem generica.

### Emulador interativo (o OS inteiro, num browser)

As capturas acima sao uteis para rever estados fixos, mas nao deixam
premir teclas. `tests/host/emulator_server.cpp` vai mais longe: compila o
`CardputerOS.cpp` completo (launcher, Sabemos, Mercado, Sensores, etc.)
exatamente como no firmware real, e mantem-no vivo a ler comandos (uma
tecla, uma seta, um avanco do relogio) de uma linha de cada vez, devolvendo
o ecra atual em JSON apos cada um. `tools/emulador/server.js` (sem
dependencias externas) pilota esse processo e serve uma pagina com a
imagem do Cardputer, o ecra sobreposto na posicao certa e um teclado em
ecra, para testar e validar qualquer funcionalidade do OS (nao so o
Mercado) sem hardware:

```powershell
.\tests\host\Build-Emulator.ps1
node tests\host\emulator_storage_test.js
node tools\emulador\server.js
# depois abra http://localhost:4180/
# (com EMULATOR_PORT=4181 pode correr ao lado de outro servidor)
```

O Wi-Fi simulado (`tests/host/emulator_fakes/`) liga-se de imediato com
quaisquer credenciais e responde com dados de demonstracao para AAPL, MSFT, GOOGL e
BRK-A (e para o feed do Sabemos), para poder percorrer o launcher inteiro,
ligar-se ao Wi-Fi pela app Sabemos, abrir o Mercado e chegar ao grafico tal
como ficaria no aparelho.

O microSD simulado existe apenas na memoria do processo: contem `/books`
com dois textos de exemplo, incluindo um com varias paginas. As alteracoes
simuladas perdem-se ao reiniciar e nao modificam o microSD fisico nem
ficheiros do computador.

A imagem do aparelho e uma ilustracao propria (nao uma fotografia oficial),
conferida com fotografias do produto e com o desenho mecanico oficial
(84 x 54 x 19.6 mm) — ver a Figura 1b do
[capitulo 1](../01-conhecer-cardputer/README.md). O corpo (branco, grelha
do altifalante, ecra, painel decorativo) vem da imagem; o **teclado e
desenhado em CSS** (nao faz parte da imagem), com a disposicao real de 4
filas de 14 teclas do Cardputer ADV, confirmada pelo mapa de teclas do
firmware oficial M5Stack (`keyboard.cpp`): a 1a fila tem `` ` `` e
Backspace, a 2a `Tab` e `\`, a 3a `Fn`/`Aa` e Enter, a 4a `Ctrl`/`Opt`/`Alt`
e a barra de espaco. Cada tecla mostra as legendas impressas no aparelho: o
simbolo com Shift em cima (por exemplo `!` sobre `1`) e o carácter normal
em baixo. As setas nao tem teclas proprias: neste OS, `;` (cima),
`.` (baixo), `,` (esquerda) e `/` (direita) navegam sem Fn. Fora da app
Teclado, estas teclas e os seus simbolos com Shift nao inserem pontuacao.
As teclas no ecra enviam as setas diretamente e reagem ao rato.

Os modificadores `Ctrl`, `Opt`, `Aa` (shift), `Alt` e `Fn` funcionam a
serio e sao de uso unico: clicar liga-os para a proxima tecla e desligam-se
logo depois, para que um `Fn` esquecido nao transforme o `Backspace` noutra
tecla. Com `Aa` ativo, a tecla envia o simbolo de cima (`1` envia `!`). O
estado de cada modificador aparece no ecra **Teclado** (`KeyboardTest`),
exatamente como o firmware real o reporta. `Esc` no aparelho e `Fn` + `` ` ``,
mas o protocolo do emulador (`Keyboard_Class::KeysState`) nao tem campo
"esc"; por isso a tecla `` ` `` envia apenas o caractere.


**Ecra grande** amplia apenas o ecra simulado; **Ecra inteiro** amplia a
imagem do aparelho e o teclado, mantendo a proporcao tanto na vertical
como na horizontal. Ambos podem usar a API Fullscreen do browser. No
modo de aparelho inteiro, o botao "Sair do ecra inteiro" fica visivel.

## 9. Exercicios

**Basico:** explique porque `MarketJson` nao sabe nada sobre acoes ou
simbolos, e porque isso facilita testa-lo sem uma ligacao a Internet.

**Intermedio:** desenhe a sequencia de modulos chamados entre premir Enter
na pesquisa e o ecra mostrar o primeiro resultado. Identifique o unico
modulo que precisa do Cardputer real para ser testado.

**Projeto:** proponha como guardar mais do que um simbolo "favorito" no
microSD e como a app decidiria qual mostrar primeiro ao abrir. Nao
implemente; descreva apenas a ideia e os ficheiros que mudariam.

**Checkpoint:** explique porque a app mostra "Dados: em cache" em vez de
fingir uma cotacao ao vivo quando a rede falha, e porque isso e importante
para quem usa dados financeiros.

## Fontes para continuar

- [Wi-Fi no ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/wifi.html).
- [Verificacao de certificados HTTPS no ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/protocols/esp_crt_bundle.html).
- [Capitulo 13: perifericos, teclado e conectividade](../13-perifericos-externos/README.md).
- [Capitulo 14: noticias no Sabemos](../14-sabemos/README.md), cujo leitor RSS e reaproveitado pelas noticias do Mercado.

Os enderecos da Yahoo Finance usados aqui sao publicos mas nao oficiais;
podem mudar, atrasar ou deixar de responder sem aviso. Nao sao um servico
documentado nem garantido para uso continuo.

[Anterior](../17-instalar-apps-microsd/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../19-wifi-csi/README.md)
