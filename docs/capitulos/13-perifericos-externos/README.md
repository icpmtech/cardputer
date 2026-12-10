# Capitulo 13 - Perifericos, teclado e conectividade

[Anterior](../12-diagnostico-evolucao/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Inicio](../01-conhecer-cardputer/README.md)

## O que vai aprender

Reconhecer o teclado e os outros componentes integrados do Cardputer ADV, distinguir Wi-Fi, Bluetooth Low Energy e LoRa e preparar a ligacao de um periferico externo sem adivinhar pinos ou tensoes.

![Cardputer ADV com o teclado integrado, perifericos externos e ligacoes sem fios](../../imagens/13-perifericos.svg)

*Figura 13: esquema conceptual; nao representa a pinagem nem a montagem mecanica de um CAP.*

## 1. Integrado nao significa ativado

O Cardputer ADV usa o ESP32-S3. O chip disponibiliza Wi-Fi de 2,4 GHz e Bluetooth 5 Low Energy (BLE). O modelo ADV tambem tem teclado integrado de 56 teclas, ecra horizontal, IMU BMI270, microfone MEMS, bateria, microSD e portas de expansao.

Ter uma capacidade no hardware nao significa que o firmware a use. O firmware deste projeto ainda nao estabelece ligacoes Wi-Fi, nao anuncia nem procura dispositivos BLE e nao comunica por LoRa. A app Sensores consulta a IMU e a tensao da bateria; identifica o microfone, mas nao capta audio.

| Tecnologia ou componente | No ADV | O que permite |
| --- | --- | --- |
| Wi-Fi 2,4 GHz | Integrado no ESP32-S3 | Comunicar com uma rede local ou servico IP |
| Bluetooth 5 LE | Integrado no ESP32-S3 | Comunicacao de baixo consumo com dispositivos BLE |
| Teclado de 56 teclas | Integrado no Cardputer ADV | Entrada local lida pela biblioteca M5Cardputer |
| LoRa 1262 | CAP/modulo externo | Enviar dados curtos a longa distancia, conforme radio, antena e regulamentos |
| GNSS/GPS | Integrado no CAP LoRa-1262 do Mesh Kit | Obter localizacao quando ha sinal de satelite |
| BMI270 | Integrado | Medir aceleracao e velocidade angular em tres eixos |
| Microfone MEMS | Integrado | Entrada de audio, se uma app o inicializar |
| Portas Grove e EXT | Integradas | Ligar sensores, modulos e outros perifericos compatíveis |

O ESP32-S3 suporta **BLE**, nao Bluetooth Classic. LoRa tambem nao e Wi-Fi: LoRa e uma tecnologia de radio para mensagens pequenas; LoRaWAN e um protocolo/rede que pode usar LoRa e requer infraestrutura compativel. Um modulo LoRa externo nao cria, por si so, uma ligacao a Internet.

```mermaid
flowchart LR
    Teclado[Teclado integrado] --> App[App no ESP32-S3]
    App --> WiFi[Wi-Fi 2,4 GHz]
    App --> BLE[Bluetooth LE]
    App --> Portas[Grove ou EXT]
    Portas --> CAP[CAP LoRa externo]
```

**Leitura do diagrama:** o teclado ja pertence ao aparelho; o CAP LoRa precisa de uma ligacao externa validada. Wi-Fi e BLE sao radios integrados, mas continuam por implementar neste firmware.

## 2. Teclado integrado e teclados externos

O teclado do ADV faz parte do equipamento: sao 56 teclas, lidas pelo controlador TCA8418 atraves do barramento I2C. No firmware deste projeto, `M5Cardputer.update()` atualiza a biblioteca e `M5Cardputer.Keyboard` fornece os eventos. W/S ou A/D navegam no launcher; a app Teclado recebe letras, numeros e simbolos, com Tab, Enter e Backspace para editar texto temporario. Fn + Backspace regressa ao launcher. O teclado nao e um periferico que seja preciso ligar ou emparelhar.

Um teclado BLE e outro dispositivo: o ESP32-S3 ter BLE nao implementa automaticamente o perfil HID nem a traducao de teclas. O firmware atual nao aceita teclados BLE externos; isso exigiria uma implementacao host compatível com BLE HID e uma politica para converter teclas externas em eventos da app. Nao presuma que um teclado Bluetooth Classic funcionara.

## 3. Escolher a porta e confirmar a pinagem

O ADV oferece um conector Grove HY2.0-4P e um conector de expansao EXT de 14 pinos. Consulte a documentacao do modulo e o mapa oficial do ADV antes de ligar qualquer coisa.

| Interface no ADV | Sinais indicados pelo fabricante | Uso possivel |
| --- | --- | --- |
| Grove HY2.0-4P | GND, 5V, G2, G1 | Periferico Grove; os pinos de sinal nao sao automaticamente I2C |
| Teclado integrado | I2C SDA G8 / SCL G9 / INT G11 | Controlador TCA8418 do teclado |
| EXT 2.54-14P | I2C SDA G8 / SCL G9 | Perifericos I2C compativeis |
| EXT 2.54-14P | SPI SCK G40, MOSI G14, MISO G39, CS G5 | Modulos SPI, se o seu mapa de sinais coincidir |
| EXT 2.54-14P | UART TX G13 / RX G15 | Modulos serie compativeis |
| EXT 2.54-14P | RESET G3, INT G4, BUSY G6 | Controlo e estado de alguns modulos |

**Atencao:** o microSD interno usa SPI com SCK 40, MISO 39, MOSI 14 e CS 12. O pino CS 12 do cartao nao e o CS 5 apresentado no EXT. G8/G9 tambem servem o barramento I2C interno do teclado e da IMU; G11 e usado como interrupcao do teclado. Antes de partilhar sinais, confirme enderecos, inicializacao e compatibilidade eletrica.

Os sinais GPIO do ESP32-S3 sao de 3,3 V. Um pino de alimentacao marcado 5V nao torna os sinais tolerantes a 5 V. Nao ligue saidas de 5 V diretamente a GPIOs. Desligue a alimentacao antes de cablar e confirme no manual a tensao, corrente, orientacao do conector e protecao necessaria.

## 4. Cardputer Mesh Kit, CAP LoRa 1262 e Meshtastic

O Cardputer Mesh Kit combina o Cardputer ADV com o CAP LoRa-1262. Segundo o [guia oficial do Mesh Kit](https://docs.m5stack.com/en/guide/cardputer_mesh_kit/meshtastic), o CAP inclui tambem um recetor GNSS/GPS. Tanto o radio como o GPS pertencem ao CAP externo, nao ao ADV isolado. Antes de montar ou escrever um driver, confirme a referencia exata, o conector, os pinos usados, a tensao e as bibliotecas suportadas. Nao deduza a pinagem apenas pelo nome "1262".

**Seguranca da antena:** instale a antena adequada antes de ligar ou alimentar o CAP. A M5Stack alerta que transmitir sem antena pode danificar o hardware. Siga o manual do CAP e as regras de radiofrequencia da sua regiao.

O Meshtastic e uma implementacao de comunicacao em malha que pode usar este radio. O firmware oficial para o Mesh Kit oferece vistas de nos, mensagens, sinal, localizacao e configuracao LoRa. A vista de direcao posiciona o no local ao centro e apresenta os outros nos pela direcao relativa ao norte verdadeiro; e uma visualizacao de direcao baseada nos dados dos nos, nao um sensor radar que deteta objetos.

No firmware Meshtastic do fabricante, os controlos incluem:

- G0 curto e Backspace curto: avancar ou recuar entre paginas.
- Enter curto ou G0 longo: abrir o menu contextual; Enter curto ou G0 longo confirma uma opcao.
- Premir uma tecla de letra, numero ou simbolo inicia a escrita de uma mensagem; Enter envia.
- Aa alterna Caps Lock, Backspace apaga texto e Tab escolhe um canal ou destinatario.

Estes controlos descrevem o firmware Meshtastic oficial; nao sao os controlos atualmente implementados no Cardputer OS deste curso. Instalar o firmware Meshtastic substitui o firmware do projeto. O guia da M5Stack recomenda desligar o CAP antes de gravar o Cardputer ADV. Defina a regiao LoRa conforme a legislacao local, nao copie automaticamente a regiao de um exemplo.

No ESP32-S3, o firmware Meshtastic documentado nao permite usar Wi-Fi e Bluetooth ao mesmo tempo: Bluetooth vem ativo por omissao e Wi-Fi desativado. Ativar Wi-Fi desliga a ligacao Bluetooth nesse firmware. Isto e uma limitacao da configuracao Meshtastic indicada pelo fabricante, nao uma limitacao geral do hardware ESP32-S3.

Uma comunicacao LoRa propria, fora do Meshtastic, precisa de duas pontas com parametros compativeis:

1. A app prepara uma mensagem curta.
2. O radio transmite-a num canal e parametros permitidos.
3. O outro radio recebe e valida a mensagem.
4. A app mostra um resultado ou erro, sem bloquear a leitura do teclado.

LoRa nao garante sigilo, entrega nem autenticacao por si so. Mensagens de controlo precisam de um desenho de protocolo adequado; nao envie dados pessoais ou segredos sem protecao apropriada. Use apenas frequencias, potencia, antenas e deveres de identificacao permitidos na regiao. Nao transmita continuamente para testar um simples menu.

Este livro nao fornece um sketch com pinos inventados para o CAP. Primeiro use o mapa de ligacoes e o exemplo do fabricante da unidade concreta; depois adapte o exemplo a uma app curta e teste dois radios autorizados.

## 5. Wi-Fi com cuidado

Wi-Fi e apropriado quando a app precisa de uma rede IP, por exemplo para consultar um servico local. A rede pode nao estar disponivel; a app deve continuar responsiva, indicar o estado e permitir cancelar ou tentar novamente.

Um sketch Arduino separado pode usar `WiFi.h` e o estado `WiFi.status()`. Guarde SSID e palavra-passe num ficheiro local de configuracao que nao seja versionado; nao os escreva no codigo partilhado, nos logs ou em capturas de ecra. Nao use redes sem autorizacao.

Num firmware interativo, evite esperas longas durante a ligacao. Use um estado "a ligar", verifique a ligacao em ciclos curtos e continue a chamar `M5Cardputer.update()` no `loop()`. Trate falha, timeout e perda de rede como estados normais, nao como sucesso.

## 6. Bluetooth Low Energy

BLE e util para trocar dados pequenos com um periferico proximo que tambem suporte BLE. A app deve declarar claramente quando esta a anunciar ou a procurar dispositivos. Nao guarde enderecos nem dados encontrados sem necessidade e consentimento.

O ciclo de aprendizagem pode ser: inicializar BLE, anunciar um servico conhecido, ligar um cliente autorizado, trocar uma mensagem de teste e libertar a ligacao. A API e as bibliotecas dependem do core Arduino instalado; consulte a documentacao da versao usada antes de copiar exemplos. Nao confunda uma ligacao BLE com emparelhamento Bluetooth Classic nem com acesso a Internet.

## 7. Um plano de integracao seguro

Antes de adicionar o modulo ao OS:

1. Registe modelo exato e revisao do Cardputer e do CAP.
2. Leia os esquemas e a pinagem dos dois produtos.
3. Confirme alimentacao, niveis logicos, interface e pinos ja ocupados.
4. Compile e teste um exemplo independente do fabricante.
5. Verifique que `M5Cardputer.update()` continua a ser chamado regularmente.
6. Mostre estados de ligacao e erros; nao substitua uma falha por dados inventados.
7. Teste o retorno por Backspace e a navegacao do teclado.
8. So depois planeie a integracao no firmware principal.

Nao altere ou formate o microSD para testar radios. Nao grave credenciais no repositorio. Antes de transmitir por RF, valide as regras locais e use apenas dispositivos e servicos que tem permissao para testar.

## 8. Exercicios

**Basico:** classifique cada item como integrado ou externo: BMI270, Wi-Fi, BLE, CAP LoRa 1262 e um sensor de temperatura ligado ao Grove.

**Intermedio:** desenhe uma tabela de pinos para o modulo concreto que possui. Marque GND, alimentacao, interface e cada sinal; compare-a com o mapa do EXT e identifique conflitos com microSD, I2C e teclado.

**Projeto:** proponha uma app de estado de rede com tres estados: desligado, a ligar e ligado. Indique o que aparece no ecra, que tecla cancela e como a app regressa ao menu se nao houver rede. A navegacao pelo teclado integrado deve continuar a responder.

**Checkpoint:** explique por que Wi-Fi, BLE e LoRa nao sao sinonimos, por que o ADV nao tem LoRa integrado e por que `M5Cardputer.update()` deve continuar ativo durante uma ligacao.

## Fontes para continuar

- [Cardputer ADV: especificacoes e pinagem](https://docs.m5stack.com/en/core/Cardputer-Adv).
- [Cardputer Mesh Kit com Meshtastic](https://docs.m5stack.com/en/guide/cardputer_mesh_kit/meshtastic).
- [Teclado M5Cardputer](https://docs.m5stack.com/en/arduino/m5cardputer/keyboard).
- [ESP32-S3: Wi-Fi e Bluetooth LE](https://www.espressif.com/en/products/socs/esp32-s3).
- [Arduino para M5Cardputer](https://docs.m5stack.com/en/arduino/m5cardputer/program).

A documentacao do CAP LoRa depende da referencia exata; use o manual e o esquema fornecidos com o seu modulo.

[Anterior](../12-diagnostico-evolucao/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Inicio](../01-conhecer-cardputer/README.md)
