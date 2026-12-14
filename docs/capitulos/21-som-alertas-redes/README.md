# Capitulo 21 - Som, alertas de preco e redes Wi-Fi cifradas

[Anterior](../20-espelho-depuracao/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../22-galeria-ecras/README.md)

## O que vai aprender

Acrescentar tres funcionalidades que tornam o OS mais pratico no dia a dia:
**sons** de navegacao e de cotacao (com opcao para desligar), **alertas de
preco** no Mercado guardados no microSD e um **cofre de redes Wi-Fi** que
guarda as palavras-passe **cifradas** no cartao, para o aparelho ligar
sozinho depois de reiniciar.

![Som, alertas e cofre de redes](../../imagens/21-som-alertas-cofre.svg)

*Figura 21.1: tres modulos pequenos, cada um com uma responsabilidade.*

## 1. Som: o modulo Sound

O Cardputer ADV tem um altifalante. O modulo
[Sound.cpp](../../../CardputerOS/Sound.cpp) toca tons curtos com
`M5Cardputer.Speaker.tone()`:

| Evento | Tom |
| --- | --- |
| Mover nas setas | 2400 Hz, 8 ms (um "tique") |
| Enter | 1760 Hz, 25 ms |
| Backspace | 1100 Hz, 25 ms |
| Cotacao subiu | 880 Hz e depois 1320 Hz |
| Cotacao desceu | 1320 Hz e depois 880 Hz |
| Cotacao igual | 1000 Hz, 20 ms |
| Alerta de preco | tres notas: 1568, 2093, 1568 Hz |

Os tons das cotacoes tocam em **fila** (`queue = true`), para se ouvir a
subida ou descida como duas notas. Os sons sao curtos de proposito: a
interface nao pode esperar por eles.

### Ligar e desligar nas Definicoes

As **Definicoes** tem agora tres linhas: Brilho, **Som ao navegar** e **Som
cotacoes/alertas**. Setas cima/baixo escolhem a linha; esquerda/direita ou
Enter mudam o valor.

![Definicoes com as opcoes de som](../../imagens/ecras/definicoes-som.png)

*Figura 21.2: som ao navegar desligado; sons das cotacoes ligados.*

As duas escolhas ficam na **NVS** (memoria nao volatil do ESP32) com a
biblioteca `Preferences`, no espaco `cpos`, chaves `snd_nav` e `snd_quote`.
Por isso sobrevivem a um reinicio, ao contrario do brilho. O espaco e aberto
em modo de escrita logo no arranque: abrir so para leitura um espaco que
ainda nao existe produz o erro `nvs_open failed: NOT_FOUND` no registo.

## 2. Alertas de preco no Mercado

No ecra de cotacao, `A` abre o editor de alerta do simbolo:

1. Escreva o preco-alvo (digitos e ponto; a virgula vira ponto).
2. Enter guarda. Se o alvo for **maior** que o preco atual, e um alerta
   "acima de"; se for menor, "abaixo de".
3. `X` apaga os alertas do simbolo; Backspace apaga um digito ou sai.

![Editor de alerta vazio](../../imagens/ecras/mercado-alerta-vazio.png)

*Figura 21.3: o editor mostra o preco atual e os alertas existentes.*

![Alerta guardado](../../imagens/ecras/mercado-alerta-guardado.png)

*Figura 21.4: alerta "acima de 240.00" guardado no microSD.*

![Cotacao com o resumo do alerta](../../imagens/ecras/mercado-cotacao-alerta.png)

*Figura 21.5: a linha de baixo mostra `A: >240.00`.*

### Formato no microSD

O modulo [MarketAlerts.cpp](../../../CardputerOS/MarketAlerts.cpp) guarda
ate 16 alertas em `/mercado-alertas.txt`, um por linha:

```text
cardputer-alertas v1
AAPL;240;0;00
MSFT;0;400;01
```

Campos: simbolo; alvo acima (0 = sem alvo); alvo abaixo; e dois digitos que
dizem se cada alerta ja disparou. Um alerta dispara **uma vez**: quando uma
cotacao nova (manual ou "ao vivo") passa o alvo, a app mostra
`ALERTA AAPL >= 240.00!`, toca as tres notas e marca o alerta como
disparado. Guardar um alvo novo volta a arma-lo.

```cpp
// MarketAlerts::check (resumido)
if (alert->above > 0 && !alert->aboveTriggered && price >= alert->above) {
  alert->aboveTriggered = true;
  return Hit::Above;
}
```

Um alerta so e verificado quando a app recebe uma cotacao: com o Mercado
fechado nao ha pedidos a rede e, por isso, nao ha alertas.

## 3. Lista de noticias navegavel

As noticias do Mercado passaram a ser uma **lista**: setas escolhem, Enter
abre o artigo (titulo, simbolo, posicao e resumo, com rolagem) e Backspace
volta a lista e depois a cotacao. Se o feed vier cortado a meio, a app usa
os itens completos e ignora o ultimo incompleto.

![Lista de noticias do simbolo](../../imagens/ecras/mercado-noticias.png)

*Figura 21.6: lista de noticias; a seta marca a selecionada.*

![Artigo aberto](../../imagens/ecras/mercado-artigo.png)

*Figura 21.7: artigo aberto a partir da lista.*

## 4. O cofre de redes Wi-Fi (WifiVault)

Antes, a palavra-passe ficava so na RAM e perdia-se a cada reinicio ou
gravacao. Agora o modulo [WifiVault.cpp](../../../CardputerOS/WifiVault.cpp)
guarda ate **5 redes** em `/wifi-redes.bin`, **cifradas com AES-256-GCM**.

### Onde fica cada coisa

| Elemento | Onde | Porque |
| --- | --- | --- |
| Chave de 32 bytes (aleatoria) | NVS do ESP32 (`cpos` / `wifi_key`) | nunca sai do aparelho |
| Ficheiro cifrado | microSD, `/wifi-redes.bin` | sozinho nao revela nada |
| IV de 12 bytes | no ficheiro, novo a cada gravacao | o mesmo texto nunca da o mesmo cifrado |
| Etiqueta GCM de 16 bytes | no ficheiro | deteta ficheiros alterados ou de outro aparelho |

Formato: `CPWV` | versao | IV | etiqueta | tamanho | dados cifrados. Os
primeiros 5 bytes entram como dados autenticados (AAD): mudar a versao
tambem invalida o ficheiro.

```mermaid
flowchart LR
    Ligar[Ligacao Wi-Fi com sucesso] --> Lista[Rede no topo da lista, max. 5]
    Lista --> Pack[Empacotar SSID e palavra-passe]
    Chave[(Chave na NVS)] --> GCM[AES-256-GCM com IV novo]
    Pack --> GCM
    GCM --> SD[/wifi-redes.bin no microSD/]
    SD --> Abrir[Arranque: decifrar e verificar etiqueta]
    Chave --> Abrir
    Abrir -->|etiqueta valida| Auto[Ligar a rede mais recente]
    Abrir -->|alterado ou outro aparelho| Recusa[Recusar e avisar]
```

### Como se usa

- Ligue-se uma vez pelo Sabemos ou em Definicoes > `W`. Depois da ligacao
  com sucesso, o registo mostra `rede guardada (cifrada) em /wifi-redes.bin`.
- No arranque (firmware sem Meshtastic) o aparelho tenta a rede mais
  recente: `a ligar a rede guardada...`.
- Na lista de redes, Enter numa rede guardada liga **sem pedir** a
  palavra-passe.
- Em **Definicoes**, `E` esquece todas as redes: apaga o ficheiro **e** a
  chave. Mesmo uma copia antiga do ficheiro fica ilegivel.

![Pedido de palavra-passe](../../imagens/ecras/sabemos-senha.png)

*Figura 21.8: o ecra avisa que a rede fica guardada cifrada no microSD.*

### O que o cofre protege e o que nao protege

- **Protege** contra quem leve o cartao microSD: sem a chave da NVS, o
  ficheiro e ruido.
- **Deteta** alteracoes: um byte mudado faz falhar a etiqueta e a app recusa
  o ficheiro (`Corrupt`), em vez de usar dados errados.
- **Nao protege** contra quem tenha o proprio aparelho desbloqueado e saiba
  ler a flash: a chave esta la. Para isso seria preciso a encriptacao da
  flash do ESP32 (flash encryption), que este projeto nao ativa.
- Os buffers com o texto em claro sao apagados depois de usados.

## 5. Testes

- `wifi_vault_test.cpp`: empacotar e desempacotar, cifrar e decifrar, ficheiro
  alterado recusado, ordem "mais recente primeiro", limite de 5 e `forgetAll`.
- `market_navigation_test.cpp`: formato dos alertas, editor, disparo unico
  com `receiveQuoteForTest`, lista de noticias e tons tocados.
- `firmware_test.cpp`: linhas das Definicoes e opcoes de som.

Os testes no PC usam uma versao falsa de `mbedtls/gcm.h` e de `Preferences`;
o formato e a logica sao os mesmos do aparelho.

## 6. Exercicios

**Basico:** desligue o "Som ao navegar", reinicie o aparelho e confirme que a
opcao se manteve. Faca o mesmo com o brilho e compare.

**Intermedio:** crie um alerta abaixo do preco atual de um simbolo, ligue o
modo "ao vivo" (`L`) e observe o que acontece quando o preco desce.

**Projeto:** acrescente uma opcao de volume nas Definicoes, guardada na NVS.

**Checkpoint:** explique porque a chave nao pode ficar no microSD, o que faz a
etiqueta do GCM e porque `E` apaga tambem a chave.

## Fontes para continuar

- [Preferences (NVS) no Arduino-ESP32](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/preferences.html).
- [AES-GCM na mbedTLS](https://mbed-tls.readthedocs.io/).
- [Flash encryption no ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/flash-encryption.html).
- [Capitulo 18: Mercado financeiro](../18-mercado-financeiro/README.md).

[Anterior](../20-espelho-depuracao/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../22-galeria-ecras/README.md)
