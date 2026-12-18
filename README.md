# Cardputer OS

Firmware experimental para o **M5Stack Cardputer ADV**: um ambiente OS com menu de aplicacoes, leitor de livros offline, monitor de sensores e uma app Meshtastic para o CAP LoRa-1262. Usa Arduino/FreeRTOS no ESP32-S3; nao e um kernel proprio nem tem processos isolados ou instalacao de apps externas.

Durante a inicializacao, o ecra apresenta o simbolo **Sabemos OS** e
"A iniciar..." durante pelo menos 1,5 segundos, sem carregar uma imagem
do microSD. O teclado continua a ser atualizado durante esta apresentacao.

No firmware completo, **Definicoes > Meshtastic** permite desligar ou ligar
a malha. Confirme com `Y` para guardar a escolha na NVS e reiniciar, ou
cancele com `N` ou Backspace. Quando desligada, a malha nao e inicializada:
as suas alocacoes dinamicas ficam disponiveis para outras apps, mas a memoria
estatica do firmware continua reservada. LoRa Meshtastic, BLE de configuracao da malha e GPS da malha
ficam indisponiveis. A escolha persiste ate voltar a liga-la; antes de ligar
um CAP, instale a antena e confirme a configuracao de regiao e TX.

Em **Definicoes > Idioma**, as setas esquerda/direita ou Enter escolhem PT,
EN, ES ou FR. A escolha e guardada na NVS. Atualmente estao traduzidos o
launcher, as Definicoes e o BLE Scanner; as restantes apps ainda mantem texto
em portugues.

Na app Wi-Fi CSI, `W` abre a configuracao de rede. Na variante com Meshtastic
e pedida confirmacao para reiniciar sem a malha se estiver ativa; no firmware de depuracao o
espelho e pausado para libertar memoria.

**BLE Scanner** (firmware completo, atalho `J`) procura passivamente anuncios
Bluetooth Low Energy, sem emparelhar. Antes de iniciar, Enter confirma que o
Wi-Fi sera desligado e o Meshtastic interrompido; Backspace cancela. Se a malha
estiver ativa, o aparelho reinicia temporariamente sem ela. Ao sair depois de
iniciar BLE, reinicia para libertar o Bluetooth e restaura a preferencia da
malha. Se estiver desligada nas Definicoes, continua desligada. O Wi-Fi fica
desligado ate uma app voltar a pedi-lo; as redes guardadas nao sao apagadas.
No firmware de depuracao o espelho e pausado para libertar RAM.

Na app **Tempo**, a hora e sincronizada pela rede antes do acesso HTTPS ao
IPMA, quando ainda nao estiver valida. Se a sincronizacao falhar, verifique a
rede e tente novamente com `R`. A pedido do utilizador, a app Tempo usa HTTPS
sem verificar o certificado ou a identidade do servidor: previsoes e avisos
podem ser adulterados por alguem na rede. Esta excecao nao se aplica as outras
apps.
No firmware de depuracao, o espelho pode ser pausado quando faltar memoria.

O ecra mostra ate 24 enderecos observados nos ultimos 30 segundos, nome
quando anunciado, RSSI e distancia `~m` **nao calibrada**; as setas mudam de
pagina. `+` indica que o limite foi excedido. Enderecos aleatorios e anuncios
intermitentes podem distorcer a contagem; alguns dispositivos nao aparecem.
`V` alterna entre lista, radar e malha temporal. No radar a distancia radial e
aproximada e limitada a 20 m; os angulos sao arbitrarios, nao direcoes reais.
A malha mostra, de dois em dois segundos, a quantidade de dispositivos por
quatro bandas RSSI usando a ultima leitura nos ultimos 30 segundos. Mostra ate
oito amostras e a altura satura em oito dispositivos por banda; nao representa
posicoes 3D nem conta pessoas.
As distancias assumem -59 dBm a um metro e propagacao ideal, podendo estar muito
erradas. Nao e CSI Bluetooth, nao conta pessoas e nao serve para seguranca.
Os resultados ficam apenas em RAM ate sair; nao sao guardados nem enviados.
Para diagnostico, a consola serie recebe apenas a contagem agregada, sem nomes
ou enderecos.

## Capturas

Capturas do simulador (firmware real com hardware simulado) e do aparelho
real, feitas a partir da pagina do emulador (`node tools\emulador\server.js`).

![Simulador: pagina do emulador com o aparelho, teclas e controlos](docs/imagens/readme/simulador-pagina.png)

| Menu (pagina 1) | Menu (pagina 2) |
| --- | --- |
| ![Menu de aplicacoes, pagina 1](docs/imagens/readme/app-menu.png) | ![Menu de aplicacoes, pagina 2](docs/imagens/readme/app-menu-pagina-2.png) |

| Biblioteca | Sensores |
| --- | --- |
| ![Biblioteca de livros](docs/imagens/readme/app-biblioteca.png) | ![Sensores IMU e bateria](docs/imagens/readme/app-sensores.png) |

| Sobre | Teclado integrado |
| --- | --- |
| ![Ecra Sobre](docs/imagens/readme/app-sobre.png) | ![Teclado integrado](docs/imagens/readme/app-teclado.png) |

## Aplicacoes do OS

**Audio Lab (em desenvolvimento):** no codigo do firmware completo, abra
Audio Lab no launcher (atalho `V`), ou Meshtastic > Inicio > Enter > Audio Lab.
Enter inicia uma gravacao de cinco
segundos, `P` reproduz e Backspace cancela ou regressa. O WAV PCM mono
de 8 kHz e 16 bits e guardado em `/audio-lab` no microSD; a pasta e criada se
necessario e os ficheiros existentes nao sao substituidos. A gravacao e a
reproducao ainda nao foram validadas no dispositivo fisico.

O recetor experimental para computador inicia-se com
`node tools\audio-lab\server.js` e apresenta uma chave temporaria. Aceita WAV
PCM mono de 5 segundos e permite ouvir a ultima gravacao numa pagina da rede
local. Ligue o Cardputer a mesma rede atraves de Sabemos, abra Audio Lab e
use `I` para o IPv4 do computador, `K` para a chave mostrada no servidor e
`S` para enviar a ultima gravacao da sessao. A porta e 4182. Backspace
cancela o envio; o servidor confirma a rececao. HTTP nao cifra o audio nem a
chave: utilize apenas uma rede de confianca. O envio foi testado no computador,
mas ainda nao no aparelho. BLE ainda nao esta implementado; nao existe envio
LoRa de audio pelo CAP SX1262.

- **Biblioteca:** lista e le ficheiros TXT do microSD, com navegacao por paginas.
- **Sensores:** aceleracao X/Y/Z em `g`, velocidade angular X/Y/Z em graus por segundo (`dps`), bateria em mV com percentagem estimada e identificacao do microfone MEMS integrado (sem captura de audio).
- **Sobre:** identifica o firmware e a versao 0.3.
- **Teclado:** testa entrada temporaria de caracteres; nao grava no microSD.
- **Sabemos:** consulta titulos e resumos do feed RSS de `sabemos.app` por Wi-Fi. Nao e um navegador web completo nem carrega artigos integrais.
- **Meshtastic:** apresenta nos e a ultima mensagem recebida; permite preparar e confirmar uma mensagem de difusao no canal primario. Requer o CAP LoRa-1262.
- **microSD:** explora pastas e abre ficheiros TXT em qualquer pasta.
- **Definicoes:** ajusta o brilho do ecra durante a sessao.

O launcher usa um visual desktop compacto: cartoes com icones originais, uma cor por app e barra inferior, desenhados para o ecra horizontal 240 x 135. A selecao usa a cor da app e um marcador claro; a navegacao continua disponivel pelo teclado integrado.

Estao em desenvolvimento prototipos de firmware independente para Sensores, Nivel,
Bateria, Som, Ultrassom, Tempo, GPS, Teclado e variantes Sub-GHz. Nao incluem launcher
nem Meshtastic. O prototipo GPS usa a UART diretamente e nao substitui a
integracao com o mapa Meshtastic. A integracao no menu, o regresso seguro e
os testes no aparelho ainda nao estao concluidos; nao grave os prototipos
manualmente. O efeito na RAM e no HTTPS ainda nao foi medido.

Ao fechar um livro, o leitor liberta os indices de paginas da RAM; o ficheiro
no microSD nao e alterado.

Use **;** (cima), **.** (baixo), **,** (esquerda) e **/** (direita),
sem Fn, nos menus, listas, leitor e brilho. Enter abre ou confirma;
Backspace regressa. Q/E e os atalhos numericos continuam disponiveis.
Estas teclas e os seus simbolos com Shift sao reservados para navegacao e
nao escrevem pontuacao, exceto na app Teclado, que testa as teclas.

A variante **OS sem Meshtastic** mantem as restantes sete apps, incluindo Sabemos por Wi-Fi, mas nao inclui o core Meshtastic, BLE de configuracao ou suporte de malha LoRa. No launcher desta variante, `6` abre microSD e `7` abre Definicoes. A versao completa continua disponivel sem alteracao dos seus atalhos.

### Trocar entre os CAPs LoRa-1262 e CC1101

Instale uma vez o firmware completo `cardputer-adv` (ou `cardputer-adv-debug`
para usar o espelho). Ele inclui **Meshtastic** e **Sub-GHz/RF**: nao e
necessario compilar nem gravar de novo ao trocar entre estes dois CAPs. O
Lite `cardputer-os` nao inclui Meshtastic; no emulador, escolha o firmware
simulado **Completo cardputer-adv (Meshtastic)** para ver a app.

1. Desligue completamente o aparelho e retire o cabo USB.
2. Retire o CAP e monte o outro, com a antena adequada ja instalada.
3. Ligue o aparelho: escolha Meshtastic para o LoRa-1262 ou Sub-GHz/RF para
   o CC1101. So cabe um CAP de cada vez; nao os troque com alimentacao ligada.

O LoRa pode transmitir automaticamente se tiver uma regiao e TX previamente
configuradas. Confirme a configuracao e as regras locais antes de o alimentar;
para testes sem emissao, desative TX com o CAP removido e confirme que ficou
inativa. Nao e necessario alterar a regiao para trocar de CAP. A variante debug
nao disponibiliza BLE. Veja os capitulos [Mesh Kit](docs/capitulos/16-mesh-kit/README.md)
e [CC1101](docs/capitulos/23-sub-ghz-cc1101/README.md).

No Lite, o microSD usa um controlador SPI separado do ecra e o CAP fica
desselecionado no barramento partilhado. Se aparecer "Falha no microSD", prima
`R` para tentar novamente, confirme a insercao e teste um cartao FAT32; o
firmware nao formata cartoes. Depois de usar o CC1101, o proximo acesso ao
cartao volta a monta-lo para recuperar a leitura no barramento partilhado.

Na variante **Lite experimental**, existe tambem a app **Wi-Fi CSI** (tecla `8`).
Depois de ligar a uma rede autorizada pela app Sabemos, volte ao launcher e abra
Wi-Fi CSI. Deixe o espaco quieto durante a calibracao; `C` reinicia-a e
Backspace regressa ao menu. O ecra mostra o SSID ligado, RSSI em dBm e canal;
so os lugares aprendidos (`L`) sao guardados, em `/csi-lugares.txt` no microSD,
com o BSSID do router e o perfil medio do sinal. `R` reinicia o CSI ou volta a tentar quando indisponivel.
Se nao chegarem amostras, gere algum trafego na rede autorizada. Uma mudanca
de ponto de acesso ou canal reinicia a calibracao. A app compara a forma do sinal recebido do ponto
de acesso com uma referencia, nao identifica objetos ou pessoas e nao e um
sensor de presenca fiavel. Precisa de amostras CSI suficientes, pode falhar ou
dar falsos alertas; foi testada num Cardputer ADV real (capitulo 19). Nao use para
seguranca. Consulte o [capitulo de conectividade](docs/capitulos/13-perifericos-externos/README.md).
O radar mostra movimento possivel e o lugar aprendido mais parecido como
`Alvo: nome?`; e uma comparacao experimental, nao uma identificacao de uma
pessoa nem uma posicao medida. O boneco e fixo e ilustrativo.

A app experimental **GPS** (tecla `9`) le localmente o recetor GNSS do CAP
LoRa-1262 e mostra a ultima posicao recente quando existe fix. Requer o CAP,
uma antena LoRa instalada antes de o alimentar e boas condicoes de rececao GNSS.
Nao envia nem guarda a posicao. Ainda nao inclui mapa OSM, calculo de rotas ou
indicacoes e nao foi testada no dispositivo fisico.

Na app **Sub-GHz**, `f` no espectro ou na cascata permite introduzir uma
frequencia em MHz e centrar uma janela de zoom. `z` alterna o zoom e `x`
ajusta o passo do cursor; as setas deslocam-no ou mudam de faixa. A antena
instalada tem de ser escolhida fisicamente com o aparelho desligado. Consulte
o [capitulo do CC1101](docs/capitulos/23-sub-ghz-cc1101/README.md).
Ao reabrir, o firmware aguarda que o CAP saia da suspensao; se o SPI nao
responder, mostra um erro e permite tentar novamente.
O pico e a mediana sao estimativas de RSSI, nao identificam a origem do sinal.
Na Sintonia, `t` testa a coluna e `-`/`=` ajustam o volume; a escuta dos dados
digitais do CC1101 e experimental e nao garante voz FM inteligivel.
Com `k`, a frequencia do cursor abre a captura OOK experimental: `r` capta,
`c` escolhe a posicao, `s` guarda numa posicao livre do microSD e `l` le essa
posicao. E necessaria
a antena de 433 MHz e uma frequencia entre 430 e 440 MHz. A captura guarda
impulsos brutos, nao descodifica nem transmite comandos.

A app separada **RF** (tecla `d`) reutiliza o recetor CC1101: espectro,
cascata, sintonia e gravacao OOK. `-` e `=` ajustam o limiar RSSI; na
gravacao, `w` percorre o grafico dos impulsos. A captura e experimental,
so recebe e ainda nao foi validada com um sinal real.
Na Sintonia, `j` abre o seletor de escuta e o teste curto de RSSI para AM.
AM de voz ainda nao esta disponivel.

A app experimental **Mercado** (tecla `M` no launcher) pesquisa um simbolo ou
nome de empresa, mostra a cotacao, a variacao, o intervalo do dia e de 52
semanas, um grafico do fecho diario do ultimo mes e, com `N`, ate seis titulos
de noticias. Usa a mesma rede Wi-Fi ja ligada pelo Sabemos ou por Definicoes,
pelos enderecos publicos (nao oficiais) `query1.finance.yahoo.com` e
`feeds.finance.yahoo.com`. A ultima cotacao de cada simbolo fica gravada em
`/mercado-<SIMBOLO>.txt` no microSD e e usada como reserva, assinalada como
"Dados: em cache", quando a rede falha. Nao e aconselhamento financeiro nem
garante precos em tempo real; a codificacao esta dividida em modulos
(`MarketJson`, `MarketParser`, `MarketFormat`, `MarketCache`, `MarketApi`) com
testes proprios, descritos no [capitulo do Mercado](docs/capitulos/18-mercado-financeiro/README.md).
Ainda nao foi validada no Cardputer fisico.

Nesta variante experimental, em **Definicoes**, `W` procura redes Wi-Fi
de 2,4 GHz sem depender do feed Sabemos. Escolha com W/S e Enter; `M` permite
introduzir uma rede oculta. A palavra-passe comeca visivel para facilitar o
diagnostico; `Tab` permite oculta-la. Nao partilhe o ecra enquanto estiver
visivel. A pesquisa e a ligacao ainda precisam de validacao fisica.

Esta variante acrescenta um registo por tentativa concluida ou falha ao iniciar ao ficheiro
`/wifi-diagnostico.txt` na raiz do microSD, sem apagar registos anteriores.
Contem tempos, estados e o ultimo codigo de desconexao recebido, mas nao o
SSID, a palavra-passe ou enderecos de rede. O ecra indica se o cartao ou a
escrita falharam. `motivo=-1` significa que nao foi recebido um motivo; um
evento atrasado pode pertencer a uma tentativa anterior. O codigo, por si so,
nao prova a causa da falha. O ficheiro tambem pode ser lido no explorador microSD.

Na app Sensores, a interface usa o ecra na horizontal. A IMU e consultada a cada 200 ms e a bateria a cada segundo, sem esperas longas no ciclo principal. Backspace volta ao menu e interrompe essas consultas da app. Nao precisa de microSD para usar Sensores.

As apps individuais incluem Bateria e Ultrassom. Em Ultrassom, B alterna o bip,
U muda a unidade, Z limpa as leituras e Backspace regressa ao menu. Sem eco,
o ecra indica como verificar o Ranger e mostra as transicoes no pino G2.

O ESP32-S3 oferece Wi-Fi 2,4 GHz e Bluetooth Low Energy (BLE). A app Sabemos usa Wi-Fi para ler o feed RSS com HTTPS; depois de uma ligacao com sucesso, a rede fica guardada no microSD cifrada com AES-256-GCM (chave na NVS do aparelho) e pode ser esquecida em Definicoes com `E`. A app Meshtastic integra o core upstream v2.7.26 para o CAP LoRa-1262 e usa BLE para configuracao com a app mobile. O firmware Meshtastic nao mantem Wi-Fi e BLE ativos ao mesmo tempo: ao iniciar Sabemos, BLE e desativado ate reiniciar. A regiao LoRa tem de ser configurada pela app Meshtastic e a antena instalada antes de alimentar o CAP. Consulte o [capitulo do Mesh Kit](docs/capitulos/16-mesh-kit/README.md) e a [app Sabemos](docs/capitulos/14-sabemos/README.md).

A IMU de seis eixos do ADV e o BMI270. Uma amostra so e apresentada quando acelerometro e giroscopio foram atualizados e os valores sao finitos. A ausencia da IMU ou de uma amostra valida e indicada no ecra, sem apresentar zeros inventados ou a ultima amostra como se fosse nova.

O nivel da bateria e uma estimativa da biblioteca baseada na tensao, nao uma medicao exata de autonomia. Uma leitura invalida e sinalizada. Com o interruptor em OFF e alimentacao USB, a bateria pode estar desligada do circuito e a leitura nao representar o seu estado; use ON para a observar. O hardware nao disponibiliza corrente nem estado de carga por esta API. O microfone MEMS integrado e identificado na app, mas nao e ativado nem amostrado. Nao sao apresentados bussola, temperatura ambiente ou outros sensores inexistentes; sensores externos exigem hardware ligado as portas de expansao.

## Livro: aprender Cardputer

**Cardputer ADV: do Zero ao Seu Próprio Sistema** e um curso para iniciantes, do hardware ao desenvolvimento de apps para o nosso OS. Cada capitulo tem a sua pasta com um **README**, objetivos, explicacoes, exercicios, um diagrama Mermaid e uma ilustracao SVG original guardada no projeto. Os capitulos mais recentes incluem capturas reais das apps, com figuras numeradas (Figura capitulo.numero).

O limite e de **30 000 caracteres por capitulo**, incluindo Markdown e exemplos de codigo. E um teto, nao um objetivo de preenchimento: cada texto tem o tamanho necessario para a sua licao. As imagens locais podem ser abertas pelo respetivo link; os diagramas Mermaid requerem um visualizador compativel, como o GitHub.

| Capitulo | Tema | O que vai construir ou compreender |
| --- | --- | --- |
| [01](docs/capitulos/01-conhecer-cardputer/README.md) | Conhecer o Cardputer ADV | Hardware, firmware e apps |
| [02](docs/capitulos/02-eletricidade-memoria/README.md) | Eletricidade e memoria | RAM, flash, microSD e dados |
| [03](docs/capitulos/03-ferramentas/README.md) | Ferramentas | VS Code, PlatformIO e sketches separados |
| [04](docs/capitulos/04-cpp/README.md) | C++ essencial | Variaveis, funcoes e estados |
| [05](docs/capitulos/05-ecra/README.md) | Ecra | Primeiro sketch e coordenadas |
| [06](docs/capitulos/06-teclado/README.md) | Teclado | Entrada, prioridades e tempo de resposta |
| [07](docs/capitulos/07-primeiro-os/README.md) | Primeiro OS | Menu com Contador e Sobre |
| [08](docs/capitulos/08-criar-apps/README.md) | Criar apps | Integrar uma app Ajuda no exercicio |
| [09](docs/capitulos/09-firmware-real/README.md) | Firmware real | Seguir funcoes e paginacao no projeto |
| [10](docs/capitulos/10-microsd-livros/README.md) | microSD e livros | TXT, estrutura de pastas e SPI |
| [11](docs/capitulos/11-flash-testes/README.md) | Flash USB e testes | Compilar, empacotar e usar o Chrome |
| [12](docs/capitulos/12-diagnostico-evolucao/README.md) | Diagnostico e evolucao | Investigar problemas e planear novas apps |
| [13](docs/capitulos/13-perifericos-externos/README.md) | Perifericos, teclado e conectividade | Extensoes, teclado, LoRa, Wi-Fi e BLE |
| [14](docs/capitulos/14-sabemos/README.md) | Noticias no Sabemos | Criar um leitor RSS com Wi-Fi e teclado |
| [15](docs/capitulos/15-microsd-definicoes/README.md) | Explorador microSD e definicoes | Navegar em pastas, abrir TXT e ajustar o brilho |
| [16](docs/capitulos/16-mesh-kit/README.md) | Mesh Kit e Meshtastic | Instalar o OS com a app de malha, testar no emulador Mesh Kit e no espelho |
| [17](docs/capitulos/17-instalar-apps-microsd/README.md) | Instalacao experimental no Lite | Firmware de aplicacao e recuperacao |
| [18](docs/capitulos/18-mercado-financeiro/README.md) | Mercado financeiro (experimental) | Pesquisar cotacoes, ler o grafico e a cache no microSD |
| [19](docs/capitulos/19-wifi-csi/README.md) | Wi-Fi CSI | Detetar movimento, estimar a zona e aprender lugares da casa |
| [20](docs/capitulos/20-espelho-depuracao/README.md) | Espelho de depuracao e emulador | Ver ecra e registos do aparelho real no PC |
| [21](docs/capitulos/21-som-alertas-redes/README.md) | Som, alertas e redes cifradas | Sons configuraveis, alertas de preco e cofre Wi-Fi AES-GCM |
| [22](docs/capitulos/22-galeria-ecras/README.md) | Galeria de ecras | Capturas numeradas de todas as apps |
| [23](docs/capitulos/23-sub-ghz-cc1101/README.md) | Sub-GHz com o Cap CC1101 | Espectro, cascata e sintonia; antenas 868/433/315; CAP no emulador |
| [24](docs/capitulos/24-apps-catalogo/README.md) | Apps: catalogo online e instalador | Catalogo M5Burner, instalar .bin em ota_1 e voltar com RST |
| [25](docs/capitulos/25-microkernel-memoria/README.md) | Micro-kernel e gestao de memoria | Porque falta RAM e como a fase 1 do micro-kernel a mede |
| [26](docs/capitulos/26-voz/README.md) | Voz pelo Cardputer e pelo PC | Chamada Wi-Fi, toque, janela CHAMADA DO PC e acesso pela web com token |

Comece no [capitulo 1](docs/capitulos/01-conhecer-cardputer/README.md) e use os links Anterior/Seguinte. O [guia do livro](docs/LIVRO.md) explica a organizacao. Os exemplos didaticos nao alteram automaticamente o firmware; gravar um exemplo substitui o programa instalado.

## Instalar

1. Abra a pasta no VS Code e instale a extensao **PlatformIO IDE**.
2. Aguarde o PlatformIO instalar a plataforma e dependencias declaradas. O ambiente `cardputer-adv` usa a variante oficial Meshtastic para o Cardputer ADV e inclui M5Cardputer.
3. Execute `platformio run -e cardputer-adv` ou escolha **Build** no PlatformIO. O build nao grava o dispositivo; **Upload** substitui o firmware existente.
4. Se a porta nao aparecer, siga o [modo de download oficial](https://docs.m5stack.com/en/core/Cardputer-Adv).
5. Formate um microSD em FAT32, crie na raiz a pasta `books` e copie para ela ficheiros `.txt`. Por exemplo, copie `exemplos/boas-vindas.txt`. Insira o cartao e abra **Biblioteca**.

O core Meshtastic esta fixado no commit `54e0d8d0ab2ff56b3a9ce967e53f79e49af560fb` e distribuido sob GPL-3.0; consulte [LICENSE](LICENSE). A inicializacao do CAP e do seu expansor de antena segue a variante oficial do Cardputer ADV.

Para compilar apenas o OS, sem as dependencias Meshtastic:

```powershell
platformio run -e cardputer-os
```

O ambiente `cardputer-os` usa apenas M5Cardputer e as bibliotecas Arduino necessarias. Os seus binarios ficam em `.pio\build\cardputer-os`; a primeira compilacao instala as dependencias em falta.

Para recompilar incrementalmente o firmware completo de diagnostico no Windows,
execute `.\scripts\Build-CardputerAdvDebug.ps1`. O script reutiliza
`.pio\build-audio-check\cardputer-adv-debug` e nao grava o dispositivo. Nao
execute duas compilacoes nessa pasta ao mesmo tempo nem apague a pasta entre
builds. Mudancas de configuracao, dependencias ou flags podem exigir uma
recompilacao maior. No Windows, os caminhos de inclusao comprimidos sao
reutilizados durante cada build para evitar recalculos repetidos.

### Compilar com PlatformIO no VS Code

Abra a pasta do projeto no VS Code com a extensao PlatformIO IDE instalada. Aguarde a instalacao do PlatformIO Core e, na barra inferior, escolha **Build** (visto). A primeira compilacao descarrega a plataforma e as bibliotecas. O Build nao grava o dispositivo; a opcao **Upload** substitui o firmware existente.

### Gravar por cabo no Chrome

Para verificar se existe uma imagem disponivel, abra o [instalador online](https://livro.sabemos.app/flash/) no Chrome de computador e escolha a versao completa ou [sem Meshtastic](https://livro.sabemos.app/flash/?versao=os). O projeto e experimental e ainda nao foi testado em hardware fisico.

Para compilar e servir a sua propria imagem, precisa tambem de Node.js:

1. Compile o firmware com **Build** ou `platformio run -e cardputer-adv`.
2. No PowerShell, na raiz do projeto, execute `.\scripts\Prepare-WebFlash.ps1`. Se necessario, indique `-PlatformIO "caminho\para\platformio.exe"`. O script usa os binarios da ultima compilacao, nao recompila.
3. Execute `node .\web\serve.mjs` e abra **http://localhost:8090** no Chrome. Pare o servidor com Ctrl+C quando terminar.
4. No ADV, coloque o interruptor em OFF, mantenha G0 premido, ligue o cabo USB-C de dados e solte G0.
5. Leia e confirme o aviso na pagina, clique em **Conectar por USB**, escolha a porta do Cardputer e confirme **Install** no dialogo. Feche primeiro outros monitores serie.

Isto substitui o firmware anterior; a opcao de apagar tambem remove dados da flash interna. O microSD nao e formatado. A gravacao so comeca apos as confirmacoes no navegador. Nao desligue o cabo durante a gravacao; no fim reinicie e coloque o interruptor em ON.

Para preparar a versao sem Meshtastic, compile `cardputer-os`, execute `.\scripts\Prepare-WebFlash.ps1 -Environment cardputer-os` e selecione **OS sem Meshtastic** na pagina local. Cada versao usa a sua propria imagem e manifesto.

A pagina usa [ESP Web Tools](https://esphome.github.io/esp-web-tools/) 10.5.2, carregado do unpkg (requer Internet). Sirva sempre por localhost ou HTTPS, nao abra o HTML diretamente. O manifesto aceita ESP32-S3, mas nao distingue o ADV de outras placas com o mesmo chip: escolha apenas o seu Cardputer ADV.

O script gera `docs/flash/firmware.bin` para a versao completa ou `docs/flash/firmware-os.bin` para o OS sem Meshtastic: uma imagem completa para flash de 8 MB configurada em DIO/80 MHz, com bootloader em `0x0000`, particoes em `0x8000`, boot_app0 em `0xe000` e aplicacao em `0x10000`. Se alterar a placa ou as particoes, atualize tambem o empacotamento. Recrie a imagem depois de uma compilacao bem-sucedida para atualizar a versao distribuida.

## Controlos

| Tecla | Acao |
| --- | --- |
| W / S / A / D | Mover a selecao no launcher |
| Q / E | Trocar de pagina no launcher |
| 1 / 2 / 3 / 4 / 5 / 6 / 7 / 8 | Abrir diretamente Biblioteca, Sensores, Sobre, Teclado, Sabemos, Meshtastic, microSD ou Definicoes |
| W / S | Mover nas listas da Biblioteca, microSD e Sabemos |
| Enter | Abrir a opcao, o livro ou o resumo de uma noticia |
| A / D | Pagina anterior / seguinte no leitor |
| Backspace | Voltar; na app Sabemos, apagar texto ou regressar |
| R | Atualizar o cartao na Biblioteca ou o feed Sabemos |
| R no microSD | Remontar o cartao e atualizar a pasta atual |
| A / D em Definicoes | Diminuir / aumentar o brilho |
| C | Reconfigurar Wi-Fi na app Sabemos |
| T | Iniciar uma mensagem de difusao na app Meshtastic |
| Enter / Y / N em Meshtastic | Confirmar a mensagem; Y coloca-a na fila e N volta a editar |
| Teclas imprimiveis em Teclado | Escrever caracteres temporarios |
| Tab / Enter / Backspace em Teclado | Recuo / nova linha / apagar |
| Fn + Backspace em Teclado ou Sabemos | Voltar ao launcher |

Na variante sem Meshtastic, os atalhos `1` a `5` mantem-se; `6` abre microSD e `7` abre Definicoes.

Na app Sabemos, introduza SSID e palavra-passe diretamente no Cardputer. A palavra-passe comeca oculta; no Lite experimental, `Tab` permite mostra-la. As novas credenciais sao configuradas para armazenamento em RAM. Versoes anteriores podem ter guardado credenciais na flash, que nao sao apagadas automaticamente por esta alteracao. O leitor valida o certificado HTTPS, sincroniza a hora pela rede e carrega ate oito entradas RSS. A app mostra titulos e resumos; nao executa JavaScript nem substitui um navegador no computador ou telemovel. Backspace durante a ligacao cancela-a; R tenta novamente apos um erro.

Na app Meshtastic, W/S percorrem os nos conhecidos e T abre a composicao de uma mensagem de difusao no canal primario (0). Enter apresenta uma confirmacao explicita; Y envia e N volta a editar. O envio fica bloqueado enquanto a regiao nao estiver configurada, o radio nao estiver pronto ou TX estiver desativada. Configure a regiao pela app Meshtastic mobile usando BLE antes de transmitir. Iniciar Sabemos desliga BLE durante a sessao; reinicie o Cardputer para voltar a ligar-se por Bluetooth. O firmware ainda nao foi gravado ou testado por RF nesta integracao.

O leitor mostra os primeiros 40 ficheiros TXT diretamente em `/books`, na ordem do cartao. O texto e apresentado com largura fixa; caracteres nao ASCII sao substituidos por `?`, pelo que se recomendam ficheiros ASCII sem acentos. Quebras de linha Windows e Unix sao aceites. Cada livro permite navegar ate 2048 paginas por abertura; a posicao nao e guardada. Nomes longos sao abreviados no ecra, mas o ficheiro completo e aberto. Cartoes removidos durante a leitura podem causar erros; volte e atualize a biblioteca.

Na app **microSD**, `[D]` identifica pastas e `[F]` ficheiros; Enter abre pastas e ficheiros TXT, e Backspace sobe uma pasta ou regressa ao menu na raiz. Outros formatos sao listados mas nao abertos. Sao mostrados os primeiros 40 itens de cada pasta e caminhos ate 240 bytes. A app nao escreve, apaga nem formata o cartao. Em **Definicoes**, A/D ajustam o brilho entre 25% e 100%, em passos de 25%; a escolha fica apenas na RAM e volta a 100% ao reiniciar.

## Projeto

- [Cardputer ADV: do Zero ao Seu Próprio Sistema](docs/LIVRO.md): curso pratico de programacao, aplicacoes, sensores e conectividade.
- [Skill para assistentes de IA](.github/skills/cardputer-adv/SKILL.md).
- [Exemplo de livro](exemplos/boas-vindas.txt).
- [Controlador do OS](CardputerOS/CardputerOS.cpp): ciclo principal e encaminhamento de eventos.
- [Modulos do OS](CardputerOS/): launcher, interface, armazenamento, sensores, teclado, Sabemos, Meshtastic e definicoes. Cada modulo mantem o seu estado e expoe uma interface pequena em `.h`.
- [Core Meshtastic upstream](src/).

## Validar

Compile com `platformio run -e cardputer-adv` ou `platformio run -e cardputer-os`. Os testes no computador usam um compilador C++17 `g++` no PATH: compile primeiro `cardputer-os-experimental` para instalar a dependencia TinyGPSPlus e execute `.\tests\host\run.ps1` no PowerShell. Pode indicar outro caminho para g++ com `-Cxx`. Os testes simulam o hardware, incluindo a navegacao das variantes; nao substituem um teste no ADV, uma ligacao real a Wi-Fi/BLE ou um teste autorizado por RF.

Para rever visualmente os ecras da app Mercado sem hardware, execute `.\tests\host\Snapshot-Ui.ps1`: conduz a app por cenarios reais (pesquisa, resultados, cotacao a subir/descer, noticias, modo ao vivo, sem Wi-Fi, erro de rede) atraves do simulador de rede em `tests/host/market_network_fakes`, grava cada ecra em JSON e usa `scripts/Render-UiSnapshots.py` (requer Python com Pillow, ver `scripts/requirements-ui-snapshots.txt`) para gerar PNG e uma galeria `index.html` em `.pio/ui-snapshots/json/`.

Para testar e validar o OS inteiro de forma interativa, sem hardware, execute `.\tests\host\Build-Emulator.ps1` e depois `node tools\emulador\server.js`, e abra `http://localhost:4180/`: uma pagina mostra uma ilustracao fiel ao Cardputer ADV real (branco, ecra no canto superior esquerdo, teclado de 56 teclas com os acentos de cor certos) com o ecra 240x135 sobreposto na posicao exata, e pilota o mesmo binario compilado do firmware (`CardputerOS.cpp` e todos os modulos, incluindo Mercado e Sabemos) atraves do teclado fisico ou de botoes, com Wi-Fi, HTTPS e microSD simulados (`tests/host/emulator_fakes/`). Liga-se instantaneamente com quaisquer credenciais e responde com dados simulados para alguns simbolos conhecidos (AAPL, MSFT, GOOGL, BRK-A) e para o feed do Sabemos, para poder percorrer o launcher, a pesquisa, o grafico, as noticias e o modo ao vivo tal como ficariam no aparelho real. Os botoes **Ecra grande** e **Ecra inteiro** ampliam o ecra simulado para uma leitura clara (ate ecra inteiro do monitor, via API Fullscreen do browser).


### Espelho e depuracao do aparelho real

A variante `cardputer-os-debug` mantem uma copia do ecra em RAM (cerca de 65 KB) e envia-a pela USB, com batimentos de memoria e ciclo, eventos de ecra e tecla, o motivo do ultimo reinicio e os registos `[E]`/`[W]` das apps. **Desativar debug** ou desligar o espelho liberta essa memoria; ao voltar a ligar, a copia e criada novamente. Grave com `pio run -e cardputer-os-debug -t upload --upload-port COM7`, corra `node tools\emulador\server.js` e, na seccao **Dispositivo real** da pagina, escolha a porta e prima **Ligar**. A imagem do aparelho aparece ao vivo, e **Fonte do ecra: Dispositivo real** mostra-a dentro da imagem do emulador e envia-lhe as teclas. O painel **Erros detetados** junta panicos (com backtrace descodificado pelo `firmware.elf`), watchdog, falta de memoria, interface bloqueada, reinicios anormais e erros do ESP-IDF e do Arduino. Cada sessao fica gravada em `.pio\device-logs\`.

No Windows, reabrir a porta USB do ESP32-S3 deixa-o no modo de gravacao. Por isso, **Ligar** reinicia primeiro a aplicacao pelo esptool (bootloader e reinicio por watchdog) e mantem depois a porta aberta. Se o ecra parar e deixarem de chegar registos, use **Recuperar**. Pela mesma razao, esta variante termina a gravacao com reinicio por watchdog em vez de RTS.

No dispositivo, abra Sensores sem cartao, confirme variacao dos eixos ao inclinar e rodar suavemente, observe a bateria com o interruptor em ON e use Backspace para regressar. Confirme tambem que Biblioteca e Sobre continuam acessiveis. Depois de recompilar, execute novamente o empacotador para atualizar a imagem de gravacao no Chrome.

## Referencias

- [Cardputer ADV: especificacoes e pinagem](https://docs.m5stack.com/en/core/Cardputer-Adv).
- [Teclado Arduino](https://docs.m5stack.com/en/arduino/m5cardputer/keyboard).
- [microSD Arduino](https://docs.m5stack.com/en/arduino/m5cardputer/sdcard).
- [IMU do ADV](https://docs.m5stack.com/en/arduino/m5cardputer/imu).
- [Bateria e limitacoes de leitura](https://docs.m5stack.com/en/arduino/m5cardputer/battery).
