# Capitulo 26 - Voz pelo Cardputer e pelo PC

[Anterior](../25-microkernel-memoria/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../../../README.md#livro-aprender-cardputer)

## O que vai aprender

Fazer uma chamada de voz entre o **Cardputer ADV** e um **PC**, pela rede
Wi-Fi local ou pela web. Vai ver como o aparelho grava o microfone em blocos,
como o PC os encaminha, como a chamada e sinalizada (tocar, atender, desligar)
e como proteger o acesso remoto com um token.

A app **Voz** tem contactos e um ecra de chamada. O transporte Wi-Fi e o unico
que funciona nesta versao: o transporte LoRa ainda nao transmite voz (ver o
ponto 8).

```mermaid
flowchart LR
    Mic[Microfone do Cardputer] -->|blocos| Wifi[Wi-Fi local]
    Wifi --> Srv[Servidor de voz<br/>porta 4181]
    Srv --> Pag[Pagina do PC<br/>voz.html]
    Pag -->|token| Srv
    Srv -->|blocos| Alt[Altifalante do Cardputer]
```

*Figura 26.0: o audio segue pela rede local; o acesso pela web exige o token.*

## 1. As tres partes

| Parte | Onde esta | Funcao |
| --- | --- | --- |
| App Voz | `CardputerOS/Voice.cpp` | Contactos, chamada, toque e janela «CHAMADA DO PC» |
| Servidor de voz | `tools/emulador/voz.js` | Filas de audio e estado da chamada, dentro do emulador |
| Pagina do PC | `tools/emulador/public/voz.html` | Ecra igual ao do aparelho, botoes e microfone do PC |

O servidor e o mesmo do emulador (porta 4181). O aparelho fala com ele pela
LAN; o PC fala com ele pelo browser.

## 2. O audio

O microfone do Cardputer grava **8000 amostras por segundo, 16 bits, mono**
(PCM). Cada bloco tem 512 amostras, ou seja 64 ms de som, e ocupa 1 KB.

```
Aparelho -- POST /voz/aparelho/enviar --> fila do PC -- GET /voz/telemovel/receber --> browser
Browser  -- POST /voz/telemovel/enviar --> fila do aparelho -- GET /voz/aparelho/receber --> aparelho
```

Cada fila guarda no maximo 32 KB. Se encher, descarta o audio mais antigo:
e preferivel ouvir o presente do que um atraso de segundos.

Dentro do aparelho, o bloco gravado vai para `M5Cardputer.Mic.record` e o
bloco recebido para `M5Cardputer.Speaker.playRaw`. A chamada so toca enquanto
o estado for **ativa**.

> Experimente: 8 kHz e pouco para musica, mas chega para voz. A 16 kHz a
> qualidade sobe e o dobro dos bytes tambem.

## 3. A sinalizacao

Quem liga e quem atende troca mensagens curtas. O servidor guarda um estado
de cada vez:

| Estado | Quando |
| --- | --- |
| `livre` | Sem chamada |
| `pc_liga_aparelho` | O PC chamou o aparelho, que toca |
| `aparelho_liga_pc` | O aparelho chamou o PC, que toca |
| `ativa` | As duas pontas atenderam e falam |

O aparelho pergunta ao servidor o estado uma vez por segundo, so quando a app
Voz esta aberta com Wi-Fi ligado. Um toque sem resposta acaba sozinho ao fim
de 60 segundos.

No aparelho, o estado `pc_liga_aparelho` troca o ecra de chamada pela janela
**CHAMADA DO PC**: mostra o nome da maquina que chama (campo `de`, o nome do
PC onde corre o servidor) e as teclas **ENTER** (atender) e **BACKSPACE**
(recusar). Enquanto toca, o aparelho emite um tom de 1000 Hz durante 450 ms a
cada 2 segundos, com o volume no maximo.

## 4. Acesso pela web

O servidor esta na LAN. Para ligar de qualquer rede, o Cloudflare Tunnel expoe
apenas um hostname (por exemplo `voz.exemplo.app`) e apenas as rotas do PC:
estado, ligar, atender, desligar e audio do PC. As rotas do aparelho
(`/voz/aparelho/*`) e as do dispositivo (`/device/*`) ficam bloqueadas e
respondem 404 pela web.

Como qualquer pessoa com o URL poderia ouvir o microfone do aparelho, o acesso
pela web exige um **token**:

1. Gere um token aleatorio (32 caracteres hexadecimais) e guarde-o num
   ficheiro fora do repositorio, por exemplo `~/.cloudflared/voz-token.txt`.
2. Abra uma vez `https://<hostname>/voz?t=<token>`. O servidor grava um cookie
   `HttpOnly; Secure` valido 30 dias.
3. Para revogar o acesso, troque o token no ficheiro e reinicie o servidor. Os
   cookies antigos deixam de valer.

Pedidos da rede local nao pedem token, porque o aparelho e o PC ja estao
dentro da casa.

## 5. Passo a passo no aparelho

1. Abra a app **Voz**. Com os contactos por omissao (Ana e Bruno), escolha um
   com as setas (`;` para cima, `.` para baixo). Pode escolher qualquer
   contacto da lista; as teclas `1` e `2` funcionam tambem.
2. Carregue em `T` para escolher o transporte **Wi-Fi** (no ecra de
   contactos).
3. Carregue em **ENTER**: o aparelho liga ao Wi-Fi guardado e chama o contacto.
4. No PC, abra `http://localhost:4181/voz`. A lista de contactos e as teclas
   sao iguais as do aparelho. Quando o aparelho chama, o simulador passa para o
   ecra de chamada e mostra **Chamada do aparelho!** com o botao **Atender**.
5. Para o PC chamar o aparelho, carregue em **Ligar ao aparelho** no PC. O
   aparelho mostra a janela **CHAMADA DO PC**: **ENTER** atende.

Se o aparelho nao tocar, confirme que esta na app Voz (o menu nao consulta o
servidor) e que o Wi-Fi esta ligado.

## 6. Como o codigo se liga

- `Voice::update()` (chamado a cada ciclo da app Voz) faz a consulta do estado
  uma vez por segundo e, em chamada, envia e recebe um bloco de audio.
- `vozSinal()` le o campo `estado` e o campo `de` da resposta JSON.
- `drawRingWindow()` desenha a janela modal sobre o ecra de chamada.
- `Voice::handleDirection()` recebe as setas (`CardputerOS.cpp` encaminha
  `Screen::Voice`) e move a selecao na lista de contactos.
- `public/voz.html` replica a lista de contactos e o ecra de chamada; o
  estado do servidor (`/voz/estado`) decide qual ecra mostrar.
- `handleVoz()` em `tools/emulador/voz.js` distribui as rotas e aplica o token
  apenas a pedidos com o host publico.

## 7. Validacao

Para validar a chamada, use o emulador antes do aparelho:

```
curl -X POST http://localhost:4181/voz/pc/ligar
curl http://localhost:4181/voz/estado
curl -X POST http://localhost:4181/voz/pc/atender
curl -X POST http://localhost:4181/voz/desligar
```

Com o aparelho, o criterio de aceitacao e: o toque soa, a janela mostra o nome
da maquina, **ENTER** leva o estado a `ativa` e o som passa nos dois sentidos.

## 8. Limites desta versao

- **LoRa:** o transporte existe na app, mas nao transmite voz. O plano e
  usar o Codec2 a 1200 bit/s sobre o CAP LoRa-1262, com a limitacao de
  duty cycle de cada sub-banda (capitulo 16).
- **Toque so na app Voz:** o aparelho so consulta o servidor com a app Voz
  aberta. Uma janela sobre qualquer ecra exige tratar a chamada no ciclo
  principal do OS.
- **Sem cifra na LAN:** o trafego de audio entre aparelho e PC e HTTP simples.
  Pela web, o Cloudflare cifra o caminho com TLS.
- **Memoria:** a app disputa a RAM com o Wi-Fi. Se o Wi-Fi falhar com «reserva
  para Wi-Fi: falhou», feche outras apps antes de ligar.

## 9. Exercicios

1. Mude a frequencia do toque para 800 Hz e a duracao para 300 ms. Compare
   o que ouve.
2. Mostre tambem a hora da chamada na janela. Dica: use o valor `desde` que
   o servidor devolve.
3. Acrescente um contacto novo na app e confirme que ele sobrevive a um
   reinicio. Os contactos ficam no microSD (`/voz-contactos.txt`) e nao no NVS,
   porque neste aparelho o NVS nao gravou de forma fiavel. O capitulo 21
   explica como as preferencias sao gravadas e porque e que o SD serve de
   reserva.

## Fontes para continuar

- [Cap LoRa-1262 e Cardputer ADV (M5Stack)](https://docs.m5stack.com/en/products/sku/K152)
- [Cloudflare Tunnel: publicar um servico local](https://developers.cloudflare.com/cloudflare-one/connections/connect-networks/)
- Codigo do capitulo: `CardputerOS/Voice.cpp`, `tools/emulador/voz.js`,
  `tools/emulador/public/voz.html`.
