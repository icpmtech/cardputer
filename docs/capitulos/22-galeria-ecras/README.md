# Capitulo 22 - Galeria de ecras das aplicacoes

[Anterior](../21-som-alertas-redes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../23-sub-ghz-cc1101/README.md)

## O que vai encontrar

Uma visita guiada, em imagens, a todas as apps do Cardputer OS. Cada figura
foi capturada no emulador com o **firmware real** (capitulo 20): o desenho, os
textos e a navegacao sao os do aparelho. A rede, as cotacoes, as noticias e o
CSI usam dados de demonstracao.

![Como as capturas sao produzidas](../../imagens/22-galeria-ecras.svg)

*Figura 22.1: do codigo do firmware a imagem PNG de 960 x 540.*

```mermaid
flowchart LR
    Menu[Launcher] --> P1[Pagina 1]
    Menu --> P2[Pagina 2]
    P1 --> Bib[1 Biblioteca]
    P1 --> Sen[2 Sensores]
    P1 --> Sob[3 Sobre]
    P1 --> Tec[4 Teclado]
    P1 --> Sab[5 Sabemos]
    P1 --> SD[6 microSD]
    P2 --> Def[7 Definicoes]
    P2 --> Csi[8 Wi-Fi CSI]
    P2 --> Gps[9 GPS]
    P2 --> Mer[M Mercado]
```

## 1. Launcher

![Launcher, pagina 1](../../imagens/ecras/menu-1.png)

*Figura 22.2: pagina 1 do launcher. Setas movem, Enter abre, 1 a 9 e M sao atalhos.*

![Launcher, pagina 2](../../imagens/ecras/menu-2.png)

*Figura 22.3: pagina 2 (Q/E muda de pagina), com as apps da variante experimental.*

## 2. Biblioteca e leitor

![Biblioteca](../../imagens/ecras/biblioteca.png)

*Figura 22.4: livros TXT em /books no microSD (capitulo 10).*

![Leitor de TXT](../../imagens/ecras/leitor.png)

*Figura 22.5: leitor paginado; esquerda e direita mudam de pagina.*

## 3. Sensores, Sobre e Teclado

![Sensores](../../imagens/ecras/sensores.png)

*Figura 22.6: acelerometro, giroscopio, bateria e microfone (identificado, sem captar audio).*

![Sobre](../../imagens/ecras/sobre.png)

*Figura 22.7: versao do Cardputer OS e resumo das apps desta variante.*

![Teste de teclado](../../imagens/ecras/teclado.png)

*Figura 22.8: teste de teclado depois de escrever "ola" (capitulo 6).*

## 4. Sabemos

![Nome da rede no Sabemos](../../imagens/ecras/sabemos-redes.png)

*Figura 22.9: pedido do nome da rede Wi-Fi.*

![Palavra-passe](../../imagens/ecras/sabemos-senha.png)

*Figura 22.10: palavra-passe oculta; a rede fica guardada cifrada (capitulo 21).*

![Lista de noticias do Sabemos](../../imagens/ecras/sabemos-noticias.png)

*Figura 22.11: titulos do feed RSS (capitulo 14).*

![Noticia aberta no Sabemos](../../imagens/ecras/sabemos-artigo.png)

*Figura 22.12: resumo de uma noticia.*

## 5. microSD e Definicoes

![Explorador microSD](../../imagens/ecras/microsd.png)

*Figura 22.13: explorador na raiz do cartao; [D] marca pastas (capitulo 15).*

![Definicoes](../../imagens/ecras/definicoes.png)

*Figura 22.14: brilho e opcoes de som.*

## 6. Mercado

![Pesquisa no Mercado](../../imagens/ecras/mercado-pesquisa.png)

*Figura 22.15: pesquisa por nome ou simbolo.*

![Resultados da pesquisa](../../imagens/ecras/mercado-resultados.png)

*Figura 22.16: resultados; Enter abre a cotacao.*

![Cotacao com grafico](../../imagens/ecras/mercado-cotacao.png)

*Figura 22.17: preco, variacao, intervalos, grafico de um mes e volume (capitulo 18).*

![Escrever um alerta](../../imagens/ecras/mercado-alerta-escrever.png)

*Figura 22.18: a escrever o preco-alvo de um alerta (capitulo 21).*

## 7. Wi-Fi CSI e GPS

![Radar com a sala calma](../../imagens/ecras/csi-radar-calmo.png)

*Figura 22.19: radar depois da calibracao (capitulo 19).*

![Cascata 3D](../../imagens/ecras/csi-3d.png)

*Figura 22.20: cascata 3D com movimento.*

![Pessoa entre o aparelho e o router](../../imagens/ecras/csi-radar-linha.png)

*Figura 22.21: zona estimada entre o Cardputer e o router.*

![Lugar aprendido reconhecido](../../imagens/ecras/csi-lugares-sofa.png)

*Figura 22.22: lugar aprendido reconhecido pela impressao digital do CSI (capitulo 19).*

![GPS](../../imagens/ecras/gps.png)

*Figura 22.23: app GPS do CAP LoRa-1262 a iniciar; no emulador nao ha recetor, por isso nao chega posicao.*

## 8. Exercicios

**Basico:** escolha tres figuras e escreva a sequencia de teclas que leva do
launcher a cada uma.

**Intermedio:** abra o emulador e reproduza a figura 22.17; depois carregue
em `N` e compare com a figura 21.6.

**Projeto:** acrescente uma captura nova ao livro: escolha um ecra que ainda
nao aparece, capture-o no emulador e escreva a legenda numerada.

[Anterior](../21-som-alertas-redes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../23-sub-ghz-cc1101/README.md)
