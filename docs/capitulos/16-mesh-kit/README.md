# Capitulo 16 - Mesh Kit e a app Meshtastic no Cardputer OS

[Anterior](../15-microsd-definicoes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../17-instalar-apps-microsd/README.md) | [Inicio](../01-conhecer-cardputer/README.md)

## O que vai aprender

Identificar os componentes do Mesh Kit, instalar o Cardputer OS com a app Meshtastic integrada, configurar a regiao e compreender o percurso de uma mensagem.

![Cardputer ADV, CAP LoRa com antena e dois nos de uma malha](../../imagens/16-mesh-kit.svg)

*Figura 16.1: esquema conceptual, nao e uma fotografia nem uma montagem validada.*

## 1. O equipamento

O Cardputer Mesh Kit combina o Cardputer ADV com o CAP LoRa-1262. O ADV fornece o ESP32-S3, ecra, teclado, Wi-Fi e Bluetooth Low Energy (BLE). O CAP acrescenta um transceptor SX1262 e um recetor de navegacao GNSS. O LoRa nao esta integrado no ADV sem o CAP.

O GNSS pode fornecer localizacao quando tem sinal e esta configurado. A nossa app nao apresenta atualmente um mapa nem uma pagina de localizacao; a existencia do recetor nao garante posicao valida nem que a mesma esteja a ser partilhada. Verifique as opcoes de privacidade antes de divulgar a localizacao.

A fonte para as caracteristicas do kit e a [documentacao oficial Meshtastic do Cardputer](https://meshtastic.org/docs/hardware/devices/m5stack/cardputer/). As instrucoes de montagem e seguranca estao tambem no [guia da M5Stack](https://docs.m5stack.com/en/guide/cardputer_mesh_kit/meshtastic).

**Qual CAP?** A M5Stack vende dois modulos parecidos com os mesmos pinos do SX1262 (NSS G5, DIO1 G4, RST G3, BUSY G6, SPI G40/G14/G39) e GNSS na UART G15/G13 a 115200:

| Modulo | SKU | Diferenca |
| --- | --- | --- |
| [Cap LoRa-1262](https://docs.m5stack.com/en/cap/Cap_LoRa-1262) | U214 | Tem um expansor PI4IOE5V6408 no I2C interno (endereco 0x43). O pino P0 liga o comutador da antena e tem de ficar em nivel alto. |
| [Cap LoRa868](https://docs.m5stack.com/en/cap/Cap_LoRa868) | U201 | Sem expansor; o comutador nao precisa de ser ligado. |

A variante do ADV procura o expansor no arranque e, se o encontrar, liga P0 com a mesma sequencia do [exemplo Arduino da M5Stack](https://docs.m5stack.com/en/arduino/projects/cap/cap_lora868). O radio usa o TCXO a 3,0 V, como nesse exemplo. O mesmo firmware serve os dois modulos.

**Antena:** coloque a antena adequada no CAP antes de o alimentar. Desligue a alimentacao antes de montar ou retirar o modulo. A M5Stack recomenda retirar o CAP durante a gravacao do firmware; volte a monta-lo com a antena instalada antes de ligar o aparelho.

## 2. Que firmware estamos a instalar?

O **Cardputer OS deste projeto** inclui a sua propria app Meshtastic no launcher, ao lado de Biblioteca, Sensores, Sabemos, microSD, Definicoes e Mercado. Instala-se o firmware completo, nao um pacote de app independente.

Nas **Definicoes do OS**, selecione **Meshtastic** e confirme com `Y` para
ligar ou desligar a malha. O aparelho reinicia e conserva a escolha na NVS
ate ser alterada. Desligada, a malha nao arranca, libertando as suas
alocacoes dinamicas para outras apps; a RAM estatica continua reservada.
LoRa Meshtastic, BLE de configuracao e o GPS da malha ficam indisponiveis. Antes de reativar
com um CAP, instale a antena e confirme a regiao e o estado de TX.

A variante `cardputer-os` nao inclui Meshtastic nem suporte de malha LoRa. Para este capitulo, escolha a versao completa `cardputer-adv`.

O mesmo `cardputer-adv` tambem inclui Sub-GHz/RF para o CAP CC1101. Depois de
instalado, pode alternar entre esse CAP e o LoRa-1262 sem nova compilacao nem
gravacao: desligue toda a alimentacao e o cabo USB, troque o CAP com a antena
adequada montada e volte a ligar. No emulador, escolha **Completo
cardputer-adv (Meshtastic)**; mudar a simulacao nao altera o firmware do
aparelho real.

O codigo inclui um **Audio Lab experimental** no launcher (atalho `V`), ou em
Meshtastic > Inicio > Enter > Audio Lab. Enter grava cinco segundos em WAV no
microSD, `P` reproduz e Backspace cancela ou regressa. Nao substitui gravacoes.
Para enviar por Wi-Fi, ligue a rede em Sabemos e inicie no computador
`node tools\audio-lab\server.js`: no Audio Lab, `I` define o IPv4 do
computador, `K` a chave mostrada no servidor e `S` envia. A porta e 4182.
HTTP nao cifra audio nem chave: use apenas uma rede de confianca. A gravacao,
reproducao e o envio ainda nao foram testados no aparelho. BLE e LoRa audio
nao estao disponiveis.

Ao voltar a ligar com o LoRa, uma regiao e TX ja configuradas podem permitir
transmissoes automaticas. Para testar sem emitir, desative TX com o CAP
removido e confirme o estado antes de o montar. Nao altere a regiao apenas
para trocar o CAP.

O firmware completo tambem inclui estas apps experimentais, com cuidados de hardware e memoria:

| App | No `cardputer-adv` | Porque |
| --- | --- | --- |
| Mercado | Sim (tecla `M`) | Usa Wi-Fi como Sabemos: ao abrir liga a rede guardada e desliga o BLE ate reiniciar |
| Escolher rede Wi-Fi | Sim (Sabemos e Definicoes) | Para o Mercado e Sabemos terem rede sem a app mobile |
| GPS | Sim (tecla `G`) | Apresenta a posicao obtida pelo core Meshtastic, sem abrir outra UART |
| Wi-Fi CSI | Sim (tecla `C`) | Experimental; partilha recursos com o resto do firmware |
| Instalador | Sim (tecla `A`) | Experimental; requer o bootloader de recuperacao para instalar apps externas |

O Mesh Kit pode ser fornecido com firmware Meshtastic. Instalar o nosso OS **substitui o firmware existente**; nao instala o launcher por cima dele. Faca uma copia de seguranca do que for importante e confirme que sabe como recuperar o firmware anterior. O firmware oficial e o nosso OS tem interfaces e funcionalidades diferentes.

A nossa app mostra estado do radio, nos conhecidos e a ultima mensagem, e permite compor uma mensagem de difusao no canal primario. Nao reproduz todas as paginas do Meshtastic oficial, nao seleciona destinatarios individuais e nao oferece mapa GNSS. O core integrado e baseado na versao upstream `v2.7.26`; a interface e uma adaptacao deste projeto.

## 3. Compilar e instalar o OS

Consulte a disponibilidade da imagem experimental no [instalador online](https://livro.sabemos.app/flash/); a integracao foi testada num Cardputer ADV com Cap LoRa-1262 atraves do espelho de depuracao (secao 7), mas ainda sem trocar mensagens entre dois nos. Para compilar a sua propria imagem, siga os passos seguintes.

No computador, abra o projeto no VS Code com PlatformIO e compile o ambiente do ADV. No Windows use o script do projeto:

```powershell
.\scripts\Build-CardputerAdv.ps1
```

Em Linux ou macOS basta `platformio run -e cardputer-adv`. No Windows esse comando falha com `CreateProcess: No such file or directory`: a framework ESP32 traz cerca de 210 pastas de include e, com a pasta do PlatformIO dentro do perfil do utilizador, a linha que o `g++` passa ao compilador interno (`cc1plus`) passa dos 32 767 caracteres que o Windows aceita. O script cria por momentos um atalho curto (junction) para os pacotes e compila atraves dele. A primeira compilacao demora 10 a 15 minutos em Linux e ate uma hora no Windows; depois, so os ficheiros alterados sao recompilados (2 a 4 minutos). Mudar flags no `platformio.ini` obriga a recompilar tudo.

No Windows a ligacao final tambem falhava com `lto-wrapper.exe: fatal error: CreateProcess`: com cerca de 1100 objetos, a otimizacao na ligacao (LTO) cria outra linha de comando demasiado longa. Os ambientes `cardputer-adv` desligam o LTO (`build_unflags = -flto`); o binario fica um pouco maior, cerca de 2,5 MB, e continua a caber na particao.

Confirme que a compilacao terminou. **Se falhar, pare:** um binario antigo pode nao incluir as alteracoes atuais.

Depois de uma compilacao bem-sucedida, prepare a imagem e inicie o instalador local:

```powershell
.\scripts\Prepare-WebFlash.ps1
node .\web\serve.mjs
```

O primeiro comando junta segmentos existentes; nao compila. O segundo serve `http://localhost:8090`. Abra no Chrome: a pagina usa Web Serial e precisa de Internet para carregar o instalador.

Com o ADV desligado e o CAP retirado, mantenha G0 premido enquanto liga o cabo USB-C de dados e solte-o apos a ligacao. Feche os monitores serie. Aceite o aviso, selecione **Conectar por USB**, escolha a porta e confirme **Install**. Nao desligue o cabo durante a gravacao.

O processo substitui o firmware; apagar o dispositivo tambem remove dados da flash interna, mas nao formata o microSD. O manifesto nao distingue todos os modelos ESP32-S3: selecione apenas o Cardputer ADV correto.

Quando terminar, desligue a alimentacao e o cabo, instale a antena no CAP e monte o CAP. So depois ligue o ADV. O [capitulo 11](../11-flash-testes/README.md) explica os detalhes, os offsets e a recuperacao de erros da gravacao.

## 4. Configurar a malha

Tal como o firmware oficial do Mesh Kit, a app do OS define a regiao e o resto do radio no proprio Cardputer. A app mobile e opcional.

1. No launcher, prima `6` para abrir **Meshtastic**.
2. Na pagina **Inicio**, prima ENTER para abrir **Definicoes** e escolha **Regiao LoRa**.
3. Escolha a regiao do seu pais com as setas e confirme com ENTER (Portugal e restante UE: `EU_868`). O OS nao escolhe a regiao sozinho. A lista so mostra as regioes que o CAP consegue usar (862 a 928 MHz); as de 433 MHz e 2,4 GHz ficam de fora.
4. O Cardputer grava a regiao, gera as chaves do no e reinicia ao fim de cerca de 5 segundos, como o firmware oficial.
5. Para comunicar com outro no, use a mesma regiao, a mesma pre-definicao (por omissao `LongFast`) e um canal com a mesma chave.

A documentacao [oficial de configuracao LoRa](https://meshtastic.org/docs/configuration/radio/lora/) explica as opcoes. Nao copie uma regiao, frequencia ou potencia de um exemplo sem confirmar a adequacao. Respeite os limites locais e evite transmissoes desnecessarias. Na `EU_868` o ciclo de emissao esta limitado a 10%.

A app mobile por BLE continua a funcionar no firmware `cardputer-adv` normal: serve para mudancas que a app do OS nao faz (posicao, modulos, partilha de canais por QR). As mensagens da malha usam o radio LoRa. Abrir uma ligacao Wi-Fi na app Sabemos desativa BLE ate reiniciar o Cardputer. Se o Wi-Fi Meshtastic estiver ativo na configuracao, desative-o antes de usar Sabemos. Nao confunda Wi-Fi, BLE e LoRa.

## 5. Usar a app de malha

A app segue o [guia oficial do Mesh Kit](https://docs.m5stack.com/en/guide/cardputer_mesh_kit/meshtastic): fundo preto e barra amarela com bateria e tempo ligado, paginas lado a lado, ENTER para o menu de acoes com `> Back <`, qualquer tecla para comecar uma mensagem e TAB para escolher o destino.

| Tecla | Acao |
| --- | --- |
| `6` no menu | Abrir Meshtastic (`7` microSD, `8` Definicoes, `M` Mercado, `R` Sub-GHz nesta variante) |
| Setas `,` / `/` | Pagina anterior / seguinte: Inicio, Mensagens, Nos, Radar, Mapa, LoRa, Canais, Memoria |
| Setas `;` / `.` | Mover na lista ou no menu; no Radar mudam o alcance, no Mapa o zoom |
| `W` `A` `S` `D` no Mapa | Mover o mapa |
| ENTER | Abrir o menu da pagina (Definicoes, Responder, Mensagem direta, acoes do canal) |
| Qualquer letra ou numero | Comecar uma mensagem (na pagina Nos, direta ao no selecionado) |
| TAB | Escolher o destino: `#canal` ou `@no` |
| ENTER a escrever | Enviar |
| Backspace | Apagar a escrever; nas paginas, voltar a anterior; no Inicio, sair |
| Fn + Backspace | Cancelar ou sair da app |

**Paginas:**

- **Inicio:** nos ouvidos nas ultimas 2 horas, total de nos, BLE, regiao e pre-definicao, radio e TX, utilizacao do canal (ChUtil) com barra, nome do no e a ultima mensagem.
- **Mensagens:** as 12 ultimas, recebidas e enviadas, da mais recente para a mais antiga. Cada uma mostra quem enviou, o destino (`#canal`, `@no` ou `@eu` para diretas) e ha quanto tempo. ENTER responde no mesmo canal ou em direto ao remetente.
- **Nos:** nome curto, nome longo, SNR e ha quanto tempo foi ouvido. O primeiro e o proprio Cardputer, marcado `(eu)`.
- **Radar:** o proprio Cardputer ao centro e o norte para cima. Cada no com posicao aparece pelo rumo e pela distancia (escala em raiz quadrada, para os vizinhos proximos nao se amontoarem; o anel interior marca 1/4 do alcance). A cor diz os saltos: verde 0 (ouvido diretamente), ciano 1, amarelo 2, laranja 3 ou mais, cinzento desconhecido. As linhas mostram a rede: verde escuro de mim a cada vizinho direto, cinzento de cada no ao no mais proximo com menos um salto (a rota provavel, nao a rota real). O circulo verde escuro e a area de alcance direto, ate ao vizinho direto mais distante. A lista a direita tem nome, distancia e rumo. O alcance e automatico; cima/baixo escolhem 500 m a 100 km e ENTER > Alcance automatico repoe-no. Sem GPS proprio, a pagina explica que falta o fix e mostra os satelites em vista.
- **Mapa:** mosaicos OpenStreetMap guardados no microSD em `/mapas/osm/z/x/y.png`, com os nos por cima (as mesmas cores), uma cruz branca na minha posicao, escala e a atribuicao "(c) OpenStreetMap". Ao abrir, o zoom ajusta-se para caberem todos os nos. Cima/baixo mudam o zoom (3 a 17) e `WASD` move. ENTER abre Centrar em mim, Proximo no, Aproximar, Afastar e **Descarregar vista**. Sem mosaicos ou sem memoria para descodificar PNG, aparece a grelha dos mosaicos com os nos, que continua a servir.
- **LoRa:** regiao, faixa de frequencias, ciclo de emissao, pre-definicao, TX, saltos, ChUtil, AirUtilTX e o numero do no.
- **Memoria:** RAM livre e total com barra, o minimo desde o arranque, o maior bloco contiguo, nos na tabela (`x/80`), mensagens guardadas, espaco do firmware e se ha memoria para desenhar mapas (PNG) e para HTTPS. ENTER abre Apagar mensagens e Apagar nos (com confirmacao; o proprio no fica). Abaixo de 12 KB livres a app avisa uma vez por minuto em qualquer pagina.
- **Canais:** os 8 canais. `P` e o primario, `S` os secundarios; "chave padrao" e a chave publica da pre-definicao, "chave propria" uma chave AES-256 aleatoria.

**Definicoes** (ENTER no Inicio ou na pagina LoRa): Regiao LoRa, Pre-definicao (LongFast, LongModerate, LongSlow, MediumSlow, MediumFast, ShortSlow, ShortFast, ShortTurbo, LongTurbo), Ativar/Desativar TX, Limite de saltos (1 a 7), Nome longo, Nome curto (ate 4 caracteres) e Canais. Mudar a regiao ou a pre-definicao reinicia o Cardputer; os outros valores aplicam-se logo.

**Canais:** na pagina Canais, ENTER abre **Novo canal** (nome ate 11 caracteres, chave aleatoria), **Enviar neste canal** e **Apagar canal** (so secundarios). Para outro no entrar no canal tem de receber a mesma chave, por exemplo pela app mobile. Sem isso, o canal so serve a este Cardputer.

A mensagem tem ate 80 caracteres ASCII. Ao escrever, `,` `.` `;` e `/` sao texto e nao setas. Um envio falha se a regiao estiver por definir, o radio indisponivel, TX desativada ou o canal apagado; o erro aparece no fundo do ecra. **Colocar na fila nao comprova entrega:** as mensagens diretas pedem confirmacao ao destino, as de canal nao. Uma mensagem recebida mostra um aviso "Nova de ..." e um `*n` na barra amarela ate abrir a pagina Mensagens.

**Mensagens no microSD.** Cada mensagem recebida ou enviada e acrescentada a `/meshtastic/mensagens.txt`, uma por linha, separada por tabs: hora UTC (0 se o relogio ainda nao foi acertado pela malha ou pelo GPS), `E` enviada ou `R` recebida, `D` direta ou `C` canal, `!de`, `!para`, canal e texto. Ao arrancar, a app recupera as ultimas 12 para a pagina Mensagens; as que nao tem hora aparecem com a idade `antes`. **Apagar mensagens** (pagina Memoria) limpa a RAM e escreve `#apagadas` no ficheiro: o arquivo fica, mas o arranque seguinte nao as volta a mostrar.

A memoria fica assim: a RAM guarda so as 12 mais recentes (cerca de 1,3 KB) e o microSD guarda tudo. A escrita e feita no ciclo principal, nunca dentro do callback do radio, e usa o trinco `spiLock` porque o microSD partilha o SPI com o SX1262. A leitura no arranque so le o fim do ficheiro (3 KB), linha a linha com um buffer fixo de 160 bytes, sem `String` nem memoria dinamica. Sem microSD a app continua a funcionar e a pagina Memoria mostra "sem microSD".

**Ecra sem piscar.** A app redesenha a pagina so quando o que mostra muda (nos, mensagens, estado do radio, minuto do relogio, aviso). Redesenhar o ecra inteiro todos os segundos fazia o LCD piscar.

![Inicio sem regiao definida](../../imagens/ecras/mesh-inicio-sem-regiao.png)

*Figura 16.2: estado de fabrica. Sem regiao, a app pede para a definir em ENTER > Regiao LoRa e recusa enviar.*

![Menu Definicoes](../../imagens/ecras/mesh-definicoes.png)

*Figura 16.3: ENTER no Inicio abre as Definicoes, com `> Back <` como no firmware oficial.*

![Escolher a regiao LoRa](../../imagens/ecras/mesh-regiao.png)

*Figura 16.4: so aparecem as regioes da faixa do CAP. ENTER grava e o Cardputer reinicia.*

![Inicio com regiao definida](../../imagens/ecras/mesh-inicio.png)

*Figura 16.5: regiao EU_868 com LongFast, radio pronto, ChUtil e nos na malha.*

![Escrever uma mensagem](../../imagens/ecras/mesh-escrever.png)

*Figura 16.6: qualquer tecla comeca a mensagem. Por omissao vai para o canal primario.*

![Escolher o destino](../../imagens/ecras/mesh-destino.png)

*Figura 16.7: TAB mostra os canais (`#`) e os nos (`@`) para mensagens diretas.*

![Mensagens recebidas e enviadas](../../imagens/ecras/mesh-mensagens.png)

*Figura 16.8: uma mensagem direta de RUI (`@eu`), uma de ANA1 no canal e a enviada por nos (`eu`).*

![Nos da malha](../../imagens/ecras/mesh-nos.png)

*Figura 16.9: nos com nome, SNR e ha quanto tempo foram ouvidos.*

![Informacao LoRa](../../imagens/ecras/mesh-lora.png)

*Figura 16.10: faixa da regiao, ciclo de emissao e utilizacao do canal.*

![Canais](../../imagens/ecras/mesh-canais.png)

*Figura 16.11: o canal primario LongFast e um canal secundario criado no Cardputer.*

![Radar dos nos](../../imagens/ecras/mesh-radar.png)

*Figura 16.12: radar no emulador, alcance automatico de 50 km. ANA1, LUZ e MAR sao vizinhos diretos (linhas verde-escuras); BASE e SERRA chegam por outros nos. A lista tem distancia e rumo de cada no.*

![Mapa OpenStreetMap](../../imagens/ecras/mesh-mapa.png)

*Figura 16.13: pagina Mapa no emulador, que nao tem mosaicos: grelha, nos, escala e a atribuicao. No aparelho, depois de Descarregar vista, os mosaicos aparecem por baixo.*

![Memoria do aparelho](../../imagens/ecras/mesh-memoria.png)

*Figura 16.14: pagina Memoria. Os numeros do emulador sao tipicos; no aparelho sao medidos com `ESP.getFreeHeap()` e `heap_caps_get_largest_free_block()`.*

### Mapas OpenStreetMap: regras e memoria

Os mosaicos vem de `tile.openstreetmap.org` por HTTPS, com o certificado raiz da GlobalSign no firmware. Respeite a [politica de uso dos mosaicos](https://operations.osmfoundation.org/policies/tiles/): a app so descarrega quando escolhe **Descarregar vista** (no maximo 6 mosaicos, um de cada vez), identifica-se com um User-Agent proprio, guarda tudo no microSD e nunca volta a pedir um mosaico que ja tem. Nao use a app para descarregar regioes inteiras; para isso prepare os mosaicos no PC, respeitando a licenca, e copie-os para `/mapas/osm/`. Os dados sao (c) contribuidores do OpenStreetMap, licenca ODbL; a atribuicao fica sempre no ecra.

Descarregar precisa de Wi-Fi: a app liga a ultima rede guardada em Sabemos (o que desliga o BLE ate reiniciar). O microSD partilha o barramento SPI com o radio LoRa, por isso a leitura e a escrita dos mosaicos usam o mesmo trinco (`spiLock`) que o core usa para o SX1262.

O ESP32-S3 do Cardputer nao tem PSRAM. Descodificar um PNG precisa de um bloco contiguo de cerca de 44 KB (janela zlib de 32 KB mais o descompressor), e o HTTPS de cerca de 38 KB. A app verifica o maior bloco livre antes de comecar. Se faltar, recusa e explica, em vez de o ESP32 reiniciar a meio.

### Memoria do aparelho

O firmware `cardputer-adv` poupa memoria assim ([platformio.ini](../../../platformio.ini)):

| Opcao | Porque |
| --- | --- |
| `MAX_NUM_NODES=80` | Cada no ocupa ate 200 B. Com 200 nos (o valor do core para 8 MB de flash) a tabela levava ~40 KB; com 80, ~16 KB |
| `MESHTASTIC_EXCLUDE_MQTT` | O OS gere o Wi-Fi e nao liga o core a MQTT |
| `MESHTASTIC_EXCLUDE_WEBSERVER` | O servidor web do core nao e usado |
| `MESHTASTIC_EXCLUDE_PAXCOUNTER` e `_AUDIO` | Sem hardware para isso no Cap LoRa-1262 |
| Mercado com memoria pedida por pedido | Os 48 KB de respostas eram estaticos; tirar a RAM ao arranque fazia o core abortar ao criar a tabela de nos |

O toque das mensagens e do OS (`Sound::message()`). O core tambem queria toca-lo pelo seu `AudioThread` no I2S, os mesmos pinos que o M5Unified ja usa para o altifalante. Os dois controladores no mesmo I2S reiniciavam o aparelho (LoadProhibited no core 0) logo a seguir a uma mensagem. Com o OS integrado, a variante deixa de definir `HAS_I2S`.

```mermaid
flowchart LR
    Teclado[Teclado] --> App[App Meshtastic no OS]
    App --> Destino[Destino: canal ou no]
    Destino --> Verificar[Verificar regiao radio TX e canal]
    Verificar --> Core[Core Meshtastic]
    Core --> CAP[CAP SX1262 com antena]
    CAP --> Malha[Outro no compativel]
    Mobile[App mobile] -->|BLE configuracao| Core
```

Os nos precisam de configuracao compativel. Uma malha nao garante entrega, privacidade ou autenticacao em todas as configuracoes. Nao publique chaves, credenciais, mensagens sensiveis ou a localizacao de terceiros.

## 6. Testar sem aparelho: o emulador Mesh Kit

O emulador do capitulo 20 tem agora duas variantes do firmware. Na pagina, em **Firmware simulado e skin**, escolha **Completo cardputer-adv (Meshtastic)**. O servidor reinicia o motor com essa variante: o launcher passa a ter Meshtastic na tecla `6`, como no aparelho.

A app e o `MeshUi.cpp` real: regiao, pre-definicao, nomes, canais e mensagens funcionam como no aparelho. So o core Meshtastic e simulado ([MeshtasticSim.cpp](../../../tests/host/emulator_fakes/MeshtasticSim.cpp)), com as mesmas verificacoes e as mesmas mensagens de erro do adaptador verdadeiro. O painel **Malha simulada** muda o estado:

| Botao | Comando | Simula |
| --- | --- | --- |
| Sem regiao | `MESH noregion` | Estado de fabrica: regiao por definir |
| Regiao + radio | `MESH ready` | EU_868, radio pronto, TX ativa, 3 nos |
| Sem CAP | `MESH nocap` | Regiao definida mas o radio nao responde |
| TX desligada | `MESH txoff` | Radio pronto com a transmissao desativada |
| Receber mensagem | `MESH msg` | Chega uma mensagem de outro no no canal primario |
| Receber mensagem direta | `MESH dm` | RUI envia uma mensagem so para este no |
| Sem GPS | `MESH nogps` | O proprio no perde a posicao: o Radar explica que falta o fix |
| Novo no | `MESH node` | Aparece mais um no (ate 8), quase todos com posicao perto de Lisboa |
| Wi-Fi Meshtastic | `MESH wifi` | Wi-Fi do Meshtastic ativo: Sabemos recusa ligar |
| Core parado | `MESH down` | O core nao arrancou |

Por baixo dos botoes, a pagina mostra a fila de envio simulada: quantas mensagens a app colocou na fila e a ultima. Nada e transmitido. No emulador, mudar a regiao aplica-se logo, sem reinicio. O teclado do PC funciona sobre o ecra: setas, Enter, Backspace, Tab e Ctrl+Backspace (Fn+Backspace).

Para compilar e testar a variante:

```powershell
.\tests\host\Build-Emulator.ps1 -Variant mesh
node .\tests\host\emulator_mesh_test.js
node .\tools\emulador\server.js
```

O teste `emulator_mesh_test.js` tambem corre em `tests\host\run.ps1`. Percorre o fluxo do guia oficial: envio recusado sem regiao, regiao `EU_868` pelo menu, envio para o canal, rececao, destino com TAB, mensagem direta, novo canal com envio nele, resposta direta, nome curto, radar (distancia, rumo, ligacoes), mapa (zoom ajustado, nos, atribuicao, mover, centrar), memoria (apagar mensagens e nos) e os estados sem CAP e sem GPS.

**Skins e CAPs.** O seletor **Skin** muda a caixa (ADV branco ou grafite) e o seletor **CAP encaixado** desenha por cima o Cap LoRa-1262 (Mesh Kit), o Cap CC1101 ([capitulo 23](../23-sub-ghz-cc1101/README.md)) ou nenhum. Como no aparelho, so cabe um CAP de cada vez, e escolher um muda tambem a simulacao: LoRa encaixado e o radio pronto; CC1101 encaixado tira o LoRa e liga o CC1101 simulado. A variante Meshtastic comeca com o Cap LoRa. A caixa fica guardada no browser.

![Skin Cardputer ADV branco](../../imagens/ecras/skin-adv.png)

*Figura 16.15: skin ADV branco, a usada com o firmware Lite.*

![Skin Cardputer ADV grafite](../../imagens/ecras/skin-grafite.png)

*Figura 16.16: skin grafite, mais confortavel em salas escuras.*

![Skin Mesh Kit com CAP LoRa e antena](../../imagens/ecras/skin-meshkit.png)

*Figura 16.17: skin Mesh Kit, com o launcher do firmware completo (Meshtastic na tecla 6). Desenho esquematico, nao e uma fotografia.*

## 7. Espelho do aparelho real com Meshtastic

O ambiente `cardputer-adv-debug` e o firmware completo com o espelho de depuracao do capitulo 20. Serve para ver o ecra da app Meshtastic no PC e enviar teclas a partir do browser:

```powershell
.\scripts\Build-CardputerAdv.ps1 -Environment cardputer-adv-debug -UploadPort COM7
```

O core Meshtastic tem uma consola serie que le a mesma porta USB para receber a configuracao por cabo. Nesta variante essa consola so escreve registos e deixa de ler a entrada; os comandos `@@` e as teclas remotas ficam para o espelho. Por isso a app mobile por cabo USB nao funciona nesta variante: use BLE. Os registos do Meshtastic aparecem no painel do aparelho, misturados com os do OS.

**Memoria.** O espelho guarda uma copia do ecra com cerca de 64 KB. Com o core Meshtastic sobram cerca de 52 KB, e o arranque do Bluetooth (NimBLE) bloqueava. Por isso esta variante arranca com o BLE desligado (aparece `BLE desligado nesta variante de depuracao` nos registos) e o estado mostra **BLE: inativo**. Para configurar a regiao pela app mobile, grave o `cardputer-adv` normal, sem espelho.

**Arranque.** O core procurava sensores tambem na porta Grove (G2/G1, `Wire1`). Sem nada ligado, o arranque ficava parado em `Scan for I2C devices on port 2`. Com o OS integrado essa porta deixa de ser iniciada. O expansor do CAP fica no barramento interno (G8/G9), que continua a ser lido.

Num teste sem CAP, o menu demorou cerca de 23 segundos: duas tentativas de
detetar o SX1262, com TCXO e com XTAL, duraram cerca de 10 segundos cada.
Isto nao prova falha do cartao nem determina o tempo com CAP ligado.

Resultado no aparelho real (Cardputer ADV com Cap LoRa-1262 e antena):

![Estado Meshtastic no aparelho real](../../imagens/ecras/mesh-aparelho-estado.png)

*Figura 16.18: espelho do aparelho real. O SX1262 iniciou (radio pronto), a regiao ainda nao esta definida e o no conhece-se a si proprio.*

![Envio recusado no aparelho real](../../imagens/ecras/mesh-aparelho-recusa.png)

*Figura 16.19: no aparelho, depois de `T`, `Oi`, ENTER e `Y`, o envio e recusado como no emulador: sem regiao nao ha transmissao.*

Com as opcoes da secao 5, a memoria livre passou de 36 KB (maior bloco 27 KB) para 81 KB (maior bloco 71 KB). A RAM estatica desceu de 48,2% para 43,9% e o firmware de 75,2% para 67,3% da particao:

![Memoria no aparelho real](../../imagens/ecras/mesh-aparelho-memoria.png)

*Figura 16.20: pagina Memoria no Cardputer ADV real, com o espelho ligado: 81 KB livres, maior bloco 71 KB, 2 nos (o proprio e um segundo no da malha).*

## 8. App Sub-GHz com o Cap CC1101

O [Cap CC1101](https://docs.m5stack.com/en/cap/Cap_CC1101) e um radio de 300 a 928 MHz. A app **Sub-GHz** (`R` no menu) usa-o como analisador de espectro, so em rececao, com antenas de 868, 433 e 315 MHz. Neste firmware Meshtastic:

- O Cap CC1101 e o Cap LoRa-1262 usam o mesmo CS (G5): com o Cap LoRa a responder, a app recusa ("Cap LoRa ligado: troque pelo CC1101.") e nunca fala com o SX1262.
- A UART do GPS do core usa G15/G13, os pinos GDO0 e RF_SW0 do CC1101: o GPS para enquanto a app esta aberta.
- Cada acesso ao CC1101 usa o trinco `spiLock` do core, partilhado com o microSD.
- No arranque, se o CC1101 responder no G5, o core nao procura o radio LoRa (seria 10 s por tentativa) e segue sem ele.

Troque de CAP sempre com o Cardputer desligado. O [capitulo 23](../23-sub-ghz-cc1101/README.md) explica a app, as contas do radio, as antenas e o Cap CC1101 no emulador.

## 9. Como o codigo se liga

O [controlador do OS](../../../CardputerOS/CardputerOS.cpp) encaminha as teclas e chama `MeshtasticApp::update()` no ciclo principal, mantendo `M5Cardputer.update()` ativo. [Launcher.cpp](../../../CardputerOS/Launcher.cpp) desenha o cartao, [MeshUi.cpp](../../../CardputerOS/MeshUi.cpp) trata a vista e [MeshtasticApp.h](../../../CardputerOS/MeshtasticApp.h) separa-a do [adaptador ao core](../../../CardputerOS/MeshtasticApp.cpp).

Antes de enviar, o adaptador verifica a regiao, o radio, TX e o conteudo da mensagem. A confirmacao nao contorna essas verificacoes. O core e a variante do ADV inicializam o CAP e o respetivo expansor; nao e necessario inventar pinos ou inicializar o radio uma segunda vez. O codigo upstream esta sujeito a [GPL-3.0](../../../LICENSE).

## 10. Validacao e exercicios

Os testes no computador simulam partes do firmware, mas nao validam antena, RF, BLE ou GNSS. No aparelho real ja foram confirmados o arranque, o radio pronto (TCXO a 3,0 V), o expansor do CAP, a regiao EU_868 definida na app, o envio para o canal (`Completed sending`), a rececao de pacotes retransmitidos por outro no, um segundo no na lista de nos, e as paginas Radar, Mapa e Memoria. Dentro de casa o GNSS nao tem fix, por isso o radar e o mapa mostram a explicacao em vez dos nos. Falta testar ao ar livre (posicao, radar e descarga de mosaicos), a configuracao por BLE e as mensagens diretas com confirmacao entre os dois nos.

1. Sem transmitir, confirme o acesso ao launcher e a mensagem de estado sem regiao configurada.
2. Com antena e CAP corretamente montados, confirme a configuracao por BLE e o estado do radio.
3. Teste rececao e, apenas apos configurar a regiao e confirmar as regras locais, uma mensagem curta entre dois nos autorizados.
4. Registe se a mensagem foi realmente recebida; nao confunda fila com entrega.
5. Compare a nossa app com o firmware oficial e identifique uma funcionalidade que ainda nao existe no OS.

Nao altere nem formate o microSD para testar a malha.

[Anterior](../15-microsd-definicoes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../17-instalar-apps-microsd/README.md) | [Inicio](../01-conhecer-cardputer/README.md)
