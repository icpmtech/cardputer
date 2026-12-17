# Capitulo 19 - Wi-Fi CSI: detetar pessoas e estimar a zona

[Anterior](../18-mercado-financeiro/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../20-espelho-depuracao/README.md)

## O que vai aprender

Perceber o que e o **CSI** (Channel State Information) do Wi-Fi, como a app
**Wi-Fi CSI** deteta alteracoes com uma so ligacao entre o Cardputer e o
router, e como sugere uma **zona** por regras experimentais.
Vai tambem ler as vistas da app (radar, cascata 3D, grafico e lugares) e
ensinar o Cardputer a reconhecer sitios da casa pela impressao digital do CSI.

![Router, Cardputer e as tres zonas estimadas](../../imagens/19-wifi-csi.svg)

*Figura 19.1: as tres zonas sugeridas pelas regras experimentais. Representacao conceptual.*

**Experimental:** a app existe na variante **Lite experimental** (tecla `8`
na segunda pagina do launcher) e na variante de depuracao. Os testes no
computador passam e o emulador simula pacotes CSI; no aparelho real os
resultados dependem muito da sala, do router e do trafego.

## 1. O que e o CSI

Cada trama Wi-Fi comeca com simbolos de treino conhecidos. O recetor compara
o que chegou com o que devia ter chegado e obtem, para cada **subportadora**
(64 no LLTF de 20 MHz), uma amplitude e uma fase. Esse conjunto e o CSI: uma
"fotografia" de como o espaco entre o router e o aparelho deformou o sinal.

Um corpo humano absorve e reflete 2,4 GHz. Quando alguem se mexe, as
reflexoes mudam e o CSI muda de forma visivel, mesmo sem a pessoa estar na
linha direta. Isto permite **detetar movimento**; nao permite reconhecer quem
e, contar pessoas com certeza, nem ver atraves de paredes como uma camara.

O ESP32-S3 entrega o CSI num callback (`esp_wifi_set_csi_rx_cb`). A app so
aceita tramas vindas do router a que esta ligada (mesmo endereco MAC) e com
pelo menos 128 bytes (64 pares de valores).

## 2. Gerar trafego: pings ao router

Sem trafego nao ha tramas e sem tramas nao ha CSI. Por isso a app envia
**pings ao gateway** a cerca de 20 por segundo (`esp_ping`). Cada resposta
do router traz um CSI novo. A linha "Sinal" mostra as amostras por segundo
(`20/s`); se o router nao responder a pings, a app avisa
"Router nao responde aos pings".

No registo de depuracao (capitulo 20) aparece a cada 5 segundos uma linha
como esta, util para perceber porque nao ha amostras:

```text
[I] csi: callbacks 412: aceites 100 (40MHz 0), curtos 0, outro MAC 312 (...); pings ok 100 falhas 0; 20/s
```

`outro MAC` sao tramas de outros aparelhos na mesma rede; `40MHz` conta
tramas de canal largo, de que a app usa so as 64 subportadoras iniciais.
O diagnostico tambem apresenta o numero de subportadoras com amplitude
nao nula, o pico do perfil normalizado, a variacao bruta (`var`), a variacao
suavizada (`suav`) e o limite. Estes valores ajudam a investigar um perfil
que nao muda, mas nao confirmam a presenca nem identificam pessoas.
`brutas` conta as amostras copiadas para processamento e `mudancas` conta
quantas diferem da amostra bruta anterior desde a ultima calibracao.

## 3. Do CSI a um numero: o detetor

O modulo [CsiSignal.cpp](../../../CardputerOS/CsiSignal.cpp) reduz cada amostra
a uma **variacao** em relacao a sala calma:

1. **Amplitude por subportadora:** `sqrt(I*I + Q*Q)`, dividida pela soma da
   amostra (assim um sinal globalmente mais forte ou mais fraco nao conta
   como movimento). Usam-se 51 subportadoras: 2 a 63, sem as do centro e de
   guarda (27 a 37). A variacao e a soma das diferencas para a linha de base.
2. **Calibracao (10 s, sala quieta):** guarda a media de cada subportadora
   (a linha de base) e a estatistica da variacao (algoritmo de Welford).
3. **Limite:** `media + 4 x desvio padrao + 0,02`. Uma sala com ruido sobe
   o limite automaticamente.
4. **Suavizacao:** media exponencial com fator 0,3, para um pico isolado nao
   decidir sozinho.
5. **Histerese:** o movimento liga com duas amostras seguidas acima do
   limite e desliga abaixo de 70% do limite, para o estado nao piscar.

```cpp
// Trecho simplificado de CsiSignal::Detector::sample
smoothed_ = smoothed_ + SMOOTHING * (difference - smoothed_);
if (smoothed_ > threshold_) {
  if (above_ < 1000) ++above_;
  if (above_ >= 2) motion_ = true;
} else {
  above_ = 0;
  if (smoothed_ < threshold_ * 0.7f) motion_ = false;
}
```

Depois da ultima alteracao a app mostra durante 30 segundos ha quanto tempo
houve movimento possivel. Isso nao confirma que alguem continua na sala.

![Calibracao em curso](../../imagens/ecras/csi-calibrar.png)

*Figura 19.2: os primeiros 10 segundos servem para medir a sala calma. Fique quieto.*

## 4. Onde esta a pessoa? Zonas em relacao ao router

Uma so ligacao (um router, um recetor) **nao da angulo nem distancia**. Para
isso seriam precisos varios recetores ou antenas. Mas ha dois sinais que,
juntos, separam tres situacoes:

| Zona | O que acontece ao RSSI | O que acontece ao CSI |
| --- | --- | --- |
| Entre o aparelho e o router | desce 3 dB ou mais: o corpo tapa o caminho direto | muda bastante |
| Perto do Cardputer | fica quase igual | muda 3 vezes o limite ou mais |
| Na sala, fora da linha | fica quase igual | muda pouco acima do limite |

O **RSSI** (forca do sinal, em dBm) de cada trama aceite e guardado com a
amostra. Durante a calibracao calcula-se a media (a base); depois segue uma
media exponencial. A queda e `base - atual`. Estas regras sao apenas
indicadores experimentais: alteracoes de potencia, obstaculos ou reflexoes
podem produzir as mesmas leituras sem haver uma pessoa nessa zona.

```cpp
// CsiSignal.h
inline Zone classifyZone(bool active, float rssiDropDb, float intensity) {
  if (!active) return Zone::None;
  if (rssiDropDb >= LINE_DROP_DB) return Zone::BetweenRouter;  // 3 dB
  if (intensity >= NEAR_INTENSITY) return Zone::NearCardputer; // 3x limite
  return Zone::Room;
}
```

A zona nao vem de uma so amostra. A app guarda as zonas das ultimas 40
amostras com movimento (cerca de 2 s) e mostra a **mais frequente**. Assim a
zona segue a pessoa quando ela muda de sitio, sem trocar a cada amostra.
Uma versao anterior guardava o indicio mais forte de todo o evento. No
aparelho real isso falhou: com uma pessoa sempre a mexer-se, o evento durou
minutos e a zona ficou presa em "entre aparelho e router". O registo mostra
cada mudanca:

```text
[I] csi: zona estimada: entre aparelho e router (RSSI 6.0 dB abaixo da base, forca 7.4x)
```

```mermaid
flowchart TD
    Pkt[Trama do router] --> Amp[Amplitudes das subportadoras]
    Pkt --> Rssi[RSSI da trama]
    Amp --> Det[Variacao vs. sala calma]
    Det -->|acima do limite 2x| Mov[Movimento]
    Rssi --> Queda[Queda vs. base]
    Mov --> Zona{Queda >= 3 dB?}
    Queda --> Zona
    Zona -->|sim| Linha[Entre aparelho e router]
    Zona -->|nao, forca >= 3x| Perto[Perto do Cardputer]
    Zona -->|nao| Sala[Na sala, fora da linha]
```

## 5. As vistas (tecla V)

**Radar.** O router esta no topo (marca azul). O raio do eco mostra a
**forca** da alteracao; o varrimento e so animacao. O boneco fixo no centro
simboliza movimento possivel, a vermelho enquanto ativo e a azul durante os
30 segundos seguintes. Nao representa uma pessoa localizada nem o numero de
pessoas. `Alvo: nome?` mostra o lugar aprendido cujo perfil mais se parece
com o atual; `Alvo: nao reconhecido` significa que a referencia da calibracao
foi mais parecida. O ponto de interrogacao lembra que outras alteracoes podem
produzir um resultado semelhante. `L` ensina lugares.

Se o movimento ficar ativo mais de 2 minutos seguidos, o radar mostra
"Ativo >2 min: C recalibra". Uma sala que mudou desde a calibracao (porta
aberta, aparelho mudado de sitio) pode manter a variacao sempre acima do
limite.

![Radar com a sala calma](../../imagens/ecras/csi-radar-calmo.png)

*Figura 19.3: sala calma depois da calibracao; variacao abaixo do limite.*

![Pessoa na linha entre o aparelho e o router](../../imagens/ecras/csi-radar-linha.png)

*Figura 19.4: captura de uma versao anterior, com uma posicao ilustrativa que a versao atual deixou de desenhar.*

![Pessoa perto do Cardputer](../../imagens/ecras/csi-radar-perto.png)

*Figura 19.5: captura de uma versao anterior, com uma posicao ilustrativa.*

![Presenca provavel depois do movimento](../../imagens/ecras/csi-presenca.png)

*Figura 19.6: captura de uma versao anterior; a versao atual indica movimento recente, nao presenca confirmada.*

**Cascata 3D.** Cada linha e o perfil de amplitudes das subportadoras numa
amostra; as mais antigas ficam atras e acima. Uma sala calma parece um campo
de linhas paralelas; uma pessoa a mexer-se faz ondular as linhas da frente
(a mais recente fica a vermelho com movimento).

![Cascata 3D com uma pessoa a mexer-se](../../imagens/ecras/csi-3d.png)

*Figura 19.7: subportadoras (eixo horizontal) ao longo do tempo (profundidade).*

**Grafico.** Historico das ultimas 60 variacoes suavizadas, com a linha do
limite. As barras acima do limite ficam a vermelho.

![Grafico da variacao com o limite](../../imagens/ecras/csi-grafico.png)

*Figura 19.8: historico da variacao; a linha horizontal e o limite calibrado.*

## 6. Aprender lugares (tecla L)

As zonas usam regras fixas. **Aprender lugares** usa outra ideia: em vez de
adivinhar, o Cardputer grava a "impressao digital" do CSI com a pessoa num
sitio concreto (sofa, porta, secretaria) e depois compara o que mede agora
com essas impressoes. E a tecnica a que os artigos chamam *fingerprinting*.

**Ensinar um lugar.** Na vista Lugares (`V` ate aparecer) ou em qualquer
vista:

1. Prima `L` e escreva o nome (ate 15 letras; `;` e `,` passam a `_`).
2. `Enter` inicia uma contagem de 3 s: tempo para ir para o sitio.
3. Fique parado 10 s. A app junta as amostras (cerca de 200) num perfil medio
   das 51 subportadoras. Backspace cancela.
4. Com pelo menos 60 amostras o lugar fica guardado no microSD.

![Lista de lugares vazia](../../imagens/ecras/csi-lugares-vazio.png)

*Figura 19.9: a vista Lugares antes de ensinar o primeiro sitio.*

![Escrever o nome do lugar](../../imagens/ecras/csi-lugares-nome.png)

*Figura 19.10: o nome do lugar e escrito no teclado do Cardputer.*

![Gravacao de um lugar](../../imagens/ecras/csi-lugares-gravar.png)

*Figura 19.11: 10 s parado no sitio; a barra mostra o tempo que falta.*

**Reconhecer.** O perfil atual e uma media movel (EMA 0,1) das amplitudes
normalizadas. A app calcula a distancia L1 entre esse perfil e cada lugar
guardado, e tambem a distancia ao perfil da calibracao (a sala sem ninguem
no sitio). Ganha o mais perto:

- `Lugar: sofa (97%)`: o sofa e o mais parecido. A percentagem indica apenas
  quanto o vencedor se destaca do segundo, `(d2 - d1) / d2`; nao e uma
  probabilidade de existir uma pessoa ou de o lugar estar correto.
- `Lugar: sofa?`: ganhou por pouco (confianca abaixo de 15%).
- `Lugar: como na calibracao`: o perfil esta mais perto da sala calma do que
  de qualquer lugar.

As barras mostram a semelhanca de cada lugar, do mais parecido para o menos.

![Lugar reconhecido: sofa](../../imagens/ecras/csi-lugares-sofa.png)

*Figura 19.12: com a pessoa no sofa, o sofa ganha com 97% de separacao entre candidatos.*

Este valor mede apenas a separacao entre candidatos; um perfil desconhecido
pode ainda assim ser associado a um lugar aprendido.

![Lugar reconhecido: porta](../../imagens/ecras/csi-lugares-porta.png)

*Figura 19.13: a mesma sala com a pessoa a porta; a ordem das barras troca.*

**Ficheiro.** Os lugares ficam em `/csi-lugares.txt` no microSD, ate 8. A
primeira linha guarda o BSSID do router (`cardputer-lugares v1 <bssid>`);
cada linha seguinte e `nome;51 valores`. Ao ligar a outro router a app
ignora o ficheiro ("Lugares de outro router ignorados."): o perfil so faz
sentido com o mesmo emissor. Ensinar um nome que ja existe substitui-o.
`X` duas vezes na vista Lugares apaga todos.

**Cuidados.** O perfil depende de tudo o que esta na sala. Mover moveis,
abrir uma porta ou mudar o Cardputer de sitio estraga as impressoes:
recalibre (`C`) e ensine os lugares de novo. Lugares a menos de um metro um
do outro costumam confundir-se.

## 7. Controlos

| Tecla | Acao |
| --- | --- |
| `8` (pagina 2 do launcher) | Abrir Wi-Fi CSI |
| `V` | Trocar de vista: radar, 3D, grafico, lugares |
| `L` | Aprender um lugar (nome, 3 s, 10 s parado) |
| `X` `X` | Na vista Lugares: apagar todos os lugares |
| `C` | Calibrar de novo (fique quieto 10 s) |
| `R` | Tentar novamente depois de um erro |
| `W` | Ligar Wi-Fi e regressar ao CSI |
| Backspace | Voltar ao menu |

A app precisa de Wi-Fi ligado. `W` abre a escolha de rede; ao regressar, o
CSI tenta usar a ligacao. Se o Meshtastic estiver ativo, pede confirmacao para
reiniciar temporariamente sem a malha e volta ao modo normal ao sair do CSI.
Se estiver desligado nas Definicoes, continua desligado ao sair. Na variante de
depuracao o espelho e pausado para libertar memoria para o Wi-Fi; use o ecra
e o teclado do aparelho. Sem microSD, a rede nao fica guardada para o
proximo arranque.

![Wi-Fi CSI sem rede](../../imagens/ecras/csi-sem-wifi.png)

*Figura 19.14: sem Wi-Fi a app explica onde ligar a rede.*

## 8. Testar sem aparelho: CSI simulado no emulador

O emulador (capitulo 20) aceita o comando `CSI <modo>` para gerar pacotes:

| Modo | Simula |
| --- | --- |
| `still` | sala vazia: amplitudes estaveis com ruido pequeno |
| `move` | pessoa a mexer-se perto: o CSI ondula com forca, RSSI -55 dBm |
| `line` | pessoa na linha do router: ondulacao media e RSSI -61 dBm |
| `spotA` / `spotB` | pessoa parada em dois sitios diferentes: subportadoras 8-15 ou 42-49 mais fortes |

As figuras deste capitulo foram tiradas assim, com o firmware real a correr no
computador. Os testes `csi_signal_test.cpp` e `wifi_csi_device_test.cpp`
verificam a histerese, o limite, o historico, as zonas e o texto no ecra;
`csi_places_test.cpp` verifica a aprendizagem, a comparacao e o ficheiro.

## 9. Limites honestos

- **Movimento, nao identidade:** a app nao sabe quem e nem quantas pessoas
  estao na sala.
- **Zona, nao posicao:** sem varios recetores nao ha angulo nem distancia.
  Os lugares aprendidos reconhecem sitios ensinados, mas nao medem posicoes
  entre eles e deixam de servir quando a sala muda.
- **Pessoas paradas** quase nao alteram o CSI; movimento recente durante 30 s
  nao garante que uma pessoa ainda esteja presente.
- **O ambiente muda:** portas, ventoinhas, cortinas e o proprio router a
  mudar de potencia alteram o CSI. Recalibre com `C` quando a sala mudar.
- **Privacidade:** use apenas na sua casa ou com autorizacao. Detetar
  movimento de outras pessoas sem consentimento nao e aceitavel.

## 10. Resultado num Cardputer ADV real

Num teste em casa, com o router no canal 1 em modo de 40 MHz:

- Todas as tramas do router chegaram em 40 MHz. Antes de a app aceitar
  canais largos, isso dava **0 amostras**. Agora sao 15 a 20 amostras por
  segundo, e todos os pings tiveram resposta.
- A calibracao de 10 s deu um limite de cerca de 0,19, mais alto do que no
  emulador, porque uma sala real tem mais ruido.
- Um movimento ao lado do aparelho deu "na sala, fora da linha", com o RSSI
  estavel.
- Uma passagem entre o Cardputer e o router baixou o RSSI 3 dB e deu
  "entre aparelho e router".
- Depois, com a pessoa a andar pela sala, a zona voltou a "na sala". A
  versao anterior desenhava uma posicao ilustrativa; agora o boneco e fixo,
  porque este enlace nao mede angulo nem distancia.

A queda de 3 dB ficou mesmo no limite. Noutra casa pode ser preciso afastar
mais o aparelho do router para a diferenca ser clara.

## 11. Exercicios

**Basico:** calibre a app com a sala vazia e passe entre o Cardputer e o
router. Registe a queda de RSSI que aparece no radar.

**Intermedio:** repita a passagem a um metro da linha direta. A zona mudou
para "na sala"? Explique porque o RSSI quase nao mudou.

**Lugares:** ensine dois lugares a 3 metros um do outro e depois dois a
50 cm. Compare a confianca nos dois casos.

**Projeto:** proponha uma forma de contar eventos por hora e guardar o
resumo no microSD, sem guardar dados que identifiquem pessoas.

**Checkpoint:** explique porque um so router e um so recetor nao chegam para
saber o angulo e a distancia, e porque a histerese evita um ecra a piscar.

## Fontes para continuar

- Papliatseyeu, Osmani e Mayora, *FINDR: Low-Cost Indoor Positioning Using FM
  Radio*: usa varios emissores FM e um recetor movel, com impressoes digitais
  de RSSI e kNN. Nao localiza pessoas passivamente por CSI; a precisao
  publicada nao se aplica a esta app nem ao CAP Sub-GHz.
- [CSI no ESP-IDF (Wi-Fi Channel State Information)](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/wifi.html#wi-fi-channel-state-information).
- [ESP-CSI: exemplos da Espressif](https://github.com/espressif/esp-csi).
- [Algoritmo de Welford para media e variancia](https://en.wikipedia.org/wiki/Algorithms_for_calculating_variance#Welford's_online_algorithm).
- [Capitulo 13: perifericos e conectividade](../13-perifericos-externos/README.md).

[Anterior](../18-mercado-financeiro/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../20-espelho-depuracao/README.md)
