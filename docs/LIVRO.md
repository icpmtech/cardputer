# Cardputer ADV: do Zero ao Seu Próprio Sistema

![Capa do livro: um Cardputer a mostrar o radar Wi-Fi CSI; Dr. Pedro Martins, Solution Arquitecto](imagens/capa.svg)

**Um guia prático de programação, aplicações, sensores e conectividade.**

**Autor: Dr. Pedro Martins** · Solution Arquitecto

[Descarregar o livro em EPUB](https://livro.sabemos.app/aprender-cardputer.epub) — para Kobo e outros leitores EPUB; no Kindle, envie-o atraves do [Send to Kindle](https://www.amazon.com/sendtokindle).

[Instalador USB do Cardputer OS](https://livro.sabemos.app/flash/) — consulte a disponibilidade da imagem; a gravacao substitui o firmware existente.

**2.ª edição.** Inclui os capítulos 19 a 28: Wi-Fi CSI, espelho de depuração, som e redes, galeria, Sub-GHz, catálogo de apps, micro-kernel e memória, voz, sintetizador de fala e um resumo do estado atual. As capturas das apps foram tiradas no emulador com o firmware do aparelho.

Este livro é um percurso prático pelo **M5Stack Cardputer ADV**, desde os primeiros conceitos de hardware e C++ até à exploração do Cardputer OS e das suas aplicações. Ao longo de 28 capítulos, vai escrever pequenos programas, conhecer o firmware real e aprender a testar as suas ideias.

### Para quem é

Para curiosos, estudantes e criadores que querem aprender com um computador de bolso. Não precisa de experiência prévia com o Cardputer: os primeiros capítulos apresentam as ferramentas e os conceitos essenciais. Um computador com acesso à Internet ajuda a compilar, consultar as fontes e usar o emulador.

### O que vai aprender

- Distinguir memória, armazenamento, firmware e aplicações.
- Programar em C++, desenhar no ecrã e ler o teclado sem bloquear o sistema.
- Guardar e consultar ficheiros no microSD e compreender a partilha do barramento SPI.
- Explorar sensores, Wi-Fi, Meshtastic, Sub-GHz e aplicações experimentais.
- Compilar, experimentar no emulador e diagnosticar problemas no aparelho.

Nem todas as experiências exigem periféricos adicionais. As que usam CAPs de rádio ou outros acessórios identificam o hardware necessário; disponibilidade e comportamento dependem da variante de firmware e do equipamento.

![Percurso do livro: conhecer o hardware, programar e criar aplicacoes](imagens/percurso-livro.svg)

## Indice dos 28 capitulos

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
| 25 | [Micro-kernel e gestao de memoria](capitulos/25-microkernel-memoria/README.md) | Porque falta RAM, o que a fase 1 do micro-kernel faz e ler @@PROC e @@MEM |
| 26 | [Voz pelo Cardputer e pelo PC](capitulos/26-voz/README.md) | Chamada Wi-Fi, toque e janela CHAMADA DO PC, acesso pela web com token |
| 27 | [Sintetizador de fala e sons do Meshtastic](capitulos/27-sintetizador-fala/README.md) | Gerar som em blocos de 1,5 KB, ler mensagens do Meshtastic e ajustar o volume com Fn |
| 28 | [Resumo em texto simples](capitulos/28-resumo-simples/README.md) | Estado de GPS, mapas, sintetizador, volume, chamada com o PC e LoRa, e como confirmar no aparelho |

## Numeracao

- **Capitulos** numerados de 01 a 28, pela ordem de estudo.
- **Figuras** numeradas por capitulo: "Figura 19.4" e a quarta figura do capitulo 19. As figuras dos capitulos 1 a 13 mantem a numeracao original.
- **Paginas:** no **Modo livro** o rodape mostra o capitulo e a pagina (por exemplo "Cap. 19 | Pagina 3 de 12"). No EPUB, a numeracao de paginas e a do leitor.

## Como estudar

No leitor web, escolha **Modo livro** para virar paginas com os botoes ou as setas esquerda e direita. Em **Leitura Aa** pode mudar o tema, o tipo e o tamanho de letra; as preferencias ficam guardadas neste navegador. Use **Leitura continua** para voltar ao formato normal. Blocos de codigo e tabelas extensas podem ser percorridos dentro da pagina; os links do capitulo abrem os capitulos seguintes.

Se está a começar, siga os capítulos 1 a 12 pela ordem. Para explorar uma funcionalidade específica, consulte os capítulos 13 a 28 e regresse aos fundamentos sempre que precisar. O emulador ajuda a conhecer os ecrãs, mas não substitui os testes no dispositivo.

1. Leia o objetivo e observe a imagem.
2. Siga o diagrama antes de ler o codigo.
3. Distinga trechos explicativos de sketches completos.
4. Preveja o resultado de cada exercicio.
5. Compile antes de gravar.
6. Registe o que realmente observou no aparelho.

Os capitulos 5 e 7 apresentam sketches independentes. O capitulo 8 explica alteracoes ao sketch do capitulo 7. O capitulo 9 estuda o firmware principal, que continua separado desses exemplos.

**Gravar substitui o firmware existente.** Guarde uma copia de seguranca antes de experimentar. O autor nao garante que os sketches foram testados no seu dispositivo. Desligue a alimentacao antes de ligar ou remover um CAP e instale a antena adequada antes de alimentar um CAP de radio.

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

O [firmware atual](../CardputerOS/CardputerOS.cpp) reune um menu de apps, biblioteca e explorador de TXT, definicoes, sensores, Sabemos e Meshtastic. Outras funcionalidades incluem GPS, Mercado, Wi-Fi CSI, depuracao e catalogo de apps, conforme a variante e o hardware disponivel. Audio Lab e uma experiencia de gravacao no microSD; o envio Wi-Fi ainda nao foi testado no aparelho. Meshtastic usa BLE para configuracao e LoRa para a malha; iniciar Sabemos desliga BLE ate reiniciar.

O Cardputer OS e um ambiente de apps integradas, nao um kernel independente. O catalogo e o instalador de imagens de firmware sao experimentais: consulte o [capitulo 24](capitulos/24-apps-catalogo/README.md) e confirme as limitacoes antes de gravar.

Desde a fase 1 do micro-kernel, o Nivel, a Bateria, o Ultrassom, o Som, o GPS (caminho sem Meshtastic), o Localizador e a Calculadora RF correm em tarefas proprias, com o barramento I2C protegido por um mutex (capitulo 25). O estado de cada funcionalidade, e o que ainda falta confirmar no aparelho, esta no capitulo 28.

Notas, brilho persistente, marcadores persistentes e Unicode completo continuam a ser ideias futuras; as opcoes de som ja sao guardadas. A app Contador e a integracao de Ajuda sao exercicios, nao funcionalidades adicionadas automaticamente ao firmware principal.

Consulte o [README principal](../README.md) para a instalacao e o [capitulo 11](capitulos/11-flash-testes/README.md) para a gravacao pelo Chrome na porta **8090**.

![Contracapa: resumo do livro e cinco capturas das apps, incluindo Meshtastic](imagens/contracapa.svg)

[Comecar no capitulo 1](capitulos/01-conhecer-cardputer/README.md) | [Indice principal](../README.md#livro-aprender-cardputer)
