# Aprender Cardputer: do primeiro programa ao nosso OS

![Capa de Aprender Cardputer: um Cardputer a mostrar o radar Wi-Fi CSI; Dr. Pedro Martins, Solution Arquitecto](imagens/capa.svg)

**Autor: Dr. Pedro Martins** · Solution Arquitecto

[Descarregar o livro em EPUB](https://livro.sabemos.app/aprender-cardputer.epub) — para Kobo e outros leitores EPUB; no Kindle, envie-o atraves do [Send to Kindle](https://www.amazon.com/sendtokindle).

[Instalador USB do Cardputer OS](https://livro.sabemos.app/flash/) — consulte a disponibilidade da imagem; a gravacao substitui o firmware existente.

**2.a edicao.** Acrescenta os capitulos 19 a 22 (Wi-Fi CSI, espelho de depuracao, som, alertas e redes cifradas, galeria), atualiza os capitulos 14, 15 e 18 e inclui capturas reais das apps tiradas no emulador com o firmware do aparelho.

Este livro e um curso pratico para iniciantes no **M5Stack Cardputer ADV**. A edicao por capitulos substitui o texto unico anterior: cada capitulo tem uma pasta com o seu README, navegacao, exercicios, um diagrama Mermaid e uma ilustracao SVG original.

![Percurso do livro: conhecer o hardware, programar e criar aplicacoes](imagens/percurso-livro.svg)

## Indice dos 22 capitulos

| Numero | Capitulo | Resultado da aprendizagem |
| --- | --- | --- |
| 01 | [Conhecer o Cardputer ADV](capitulos/01-conhecer-cardputer/README.md) | Distinguir hardware, firmware e app |
| 02 | [Eletricidade, memoria e dados](capitulos/02-eletricidade-memoria/README.md) | Compreender RAM, flash e microSD |
| 03 | [Preparar as ferramentas](capitulos/03-ferramentas/README.md) | Abrir e compilar o projeto |
| 04 | [C++ para o nosso OS](capitulos/04-cpp/README.md) | Ler variaveis, funcoes e estados |
| 05 | [Primeiro programa no ecra](capitulos/05-ecra/README.md) | Mostrar uma mensagem |
| 06 | [Ler o teclado](capitulos/06-teclado/README.md) | Interpretar entradas sem esperas longas |
| 07 | [Primeiro OS com uma app](capitulos/07-primeiro-os/README.md) | Construir menu, Contador e Sobre |
| 08 | [Adicionar novas apps](capitulos/08-criar-apps/README.md) | Integrar Ajuda no exercicio |
| 09 | [Ler o firmware real](capitulos/09-firmware-real/README.md) | Seguir o caminho de uma acao |
| 10 | [Livros no microSD](capitulos/10-microsd-livros/README.md) | Preparar TXT e compreender SPI |
| 11 | [Compilar, gravar e testar](capitulos/11-flash-testes/README.md) | Usar o instalador USB no Chrome |
| 12 | [Diagnosticar e evoluir](capitulos/12-diagnostico-evolucao/README.md) | Investigar problemas com metodo |
| 13 | [Perifericos, teclado e conectividade](capitulos/13-perifericos-externos/README.md) | CAP LoRa-1262, Meshtastic, Wi-Fi e BLE |
| 14 | [Noticias no Sabemos](capitulos/14-sabemos/README.md) | Criar um leitor RSS com Wi-Fi e teclado |
| 15 | [Explorador microSD e definicoes](capitulos/15-microsd-definicoes/README.md) | Navegar nas pastas, abrir TXT e ajustar o brilho |
| 16 | [Mesh Kit e Meshtastic](capitulos/16-mesh-kit/README.md) | Instalar o OS com a app de malha, testar no emulador Mesh Kit e no espelho |
| 17 | [Aplicacoes do microSD no Lite experimental](capitulos/17-instalar-apps-microsd/README.md) | Compreender instalacao e recuperacao de firmware |
| 18 | [Mercado financeiro (experimental)](capitulos/18-mercado-financeiro/README.md) | Pesquisar cotacoes, ler o grafico e compreender a cache no microSD |
| 19 | [Wi-Fi CSI: detetar pessoas e estimar a zona](capitulos/19-wifi-csi/README.md) | Ler radar, 3D e grafico; perceber zonas; aprender lugares |
| 20 | [Espelho de depuracao e emulador](capitulos/20-espelho-depuracao/README.md) | Depurar o aparelho real a partir do browser |
| 21 | [Som, alertas de preco e redes Wi-Fi cifradas](capitulos/21-som-alertas-redes/README.md) | Guardar preferencias na NVS e dados cifrados no microSD |
| 22 | [Galeria de ecras das aplicacoes](capitulos/22-galeria-ecras/README.md) | Reconhecer cada app pelas capturas numeradas |
| 23 | [Sub-GHz com o Cap CC1101](capitulos/23-sub-ghz-cc1101/README.md) | Analisador de espectro so de rececao, antenas 868/433/315 e os dois CAPs no emulador |
| 24 | [Apps: catalogo online e instalador](capitulos/24-apps-catalogo/README.md) | Catalogo M5Burner em fluxo, imagens .bin, ota_1, modo instalador e o bootloader de recuperacao |

## Numeracao

- **Capitulos** numerados de 01 a 22, pela ordem de estudo.
- **Figuras** numeradas por capitulo: "Figura 19.4" e a quarta figura do capitulo 19. As figuras dos capitulos 1 a 13 mantem a numeracao original.
- **Paginas:** no **Modo livro** o rodape mostra o capitulo e a pagina (por exemplo "Cap. 19 | Pagina 3 de 12"). No EPUB, a numeracao de paginas e a do leitor.

## Como estudar

No leitor web, escolha **Modo livro** para virar paginas com os botoes ou as setas esquerda e direita. Em **Leitura Aa** pode mudar o tema, o tipo e o tamanho de letra; as preferencias ficam guardadas neste navegador. Use **Leitura continua** para voltar ao formato normal. Blocos de codigo e tabelas extensas podem ser percorridos dentro da pagina; os links do capitulo abrem os capitulos seguintes.

1. Leia o objetivo e observe a imagem.
2. Siga o diagrama antes de ler o codigo.
3. Distinga trechos explicativos de sketches completos.
4. Preveja o resultado de cada exercicio.
5. Compile antes de gravar.
6. Registe o que realmente observou no aparelho.

Os capitulos 5 e 7 apresentam sketches independentes. O capitulo 8 explica alteracoes ao sketch do capitulo 7. O capitulo 9 estuda o firmware principal, que continua separado desses exemplos.

**Gravar substitui o firmware existente.** Guarde uma copia de seguranca antes de experimentar. O livro nao afirma que os sketches foram testados no seu dispositivo.

## Formato e limites

- Cada README de capitulo tem um limite de **30 000 caracteres**, contando texto, codigo e marcacao Markdown.
- Nao existe um minimo artificial nem enchimento para atingir o teto.
- As ilustracoes SVG ficam em [imagens](imagens) e nao dependem de servidores externos.
- As ilustracoes SVG dos capitulos sao conceptuais. As capturas em [imagens/ecras](imagens/ecras) foram tiradas no emulador com o firmware real e dados de demonstracao; nao sao fotografias do aparelho.
- A capa e a contracapa sao geradas por `python scripts/Generate-Capas.py` a partir dessas capturas.
- Os diagramas Mermaid sao apresentados por visualizadores compativeis, incluindo o GitHub. Se o editor mostrar o codigo do diagrama, use tambem a ilustracao local e o texto explicativo.
- O livro e para leitura no computador. O leitor TXT do Cardputer nao apresenta Markdown, SVG ou Mermaid.
- Para atualizar o EPUB apos alterar o livro, use Python 3.9 ou superior, instale as dependencias de [requirements-epub.txt](../scripts/requirements-epub.txt), tenha o Microsoft Edge instalado e execute `python scripts/Generate-Epub.py`. A geracao dos diagramas requer Internet.

## O projeto que acompanha o livro

O [firmware atual](../CardputerOS/CardputerOS.cpp) implementa menu de apps, biblioteca e explorador de TXT, definicoes de brilho, Sensores, Sobre, teste de teclado, leitor RSS do Sabemos e uma app Meshtastic para o CAP LoRa-1262. Sensores mostra acelerometro, giroscopio e bateria do ADV e identifica o microfone sem captar audio. Sabemos usa Wi-Fi; Meshtastic usa BLE para configuracao e LoRa para a malha. Iniciar Sabemos desliga BLE ate reiniciar. A variante Lite experimental acrescenta Wi-Fi CSI, GPS e Mercado (com alertas de preco); todas as variantes tem sons configuraveis e um cofre de redes Wi-Fi cifrado no microSD. A variante de depuracao envia o ecra e os registos para o PC. O nosso OS e um ambiente de apps integradas, nao um kernel independente nem um instalador de executaveis do cartao.

Notas, brilho persistente, marcadores persistentes e Unicode completo continuam a ser ideias futuras; as opcoes de som ja sao guardadas. A app Contador e a integracao de Ajuda sao exercicios, nao funcionalidades adicionadas automaticamente ao firmware principal.

Consulte o [README principal](../README.md) para a instalacao e o [capitulo 11](capitulos/11-flash-testes/README.md) para a gravacao pelo Chrome na porta **8090**.

![Contracapa: resumo do livro e quatro capturas das apps](imagens/contracapa.svg)

[Comecar no capitulo 1](capitulos/01-conhecer-cardputer/README.md) | [Indice principal](../README.md#livro-aprender-cardputer)
