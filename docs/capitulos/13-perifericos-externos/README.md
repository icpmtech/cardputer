# Capitulo 13 - Perifericos, teclado e conectividade

[Anterior](../12-diagnostico-evolucao/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Inicio](../01-conhecer-cardputer/README.md)

## O que vai aprender

Reconhecer o teclado e os outros componentes integrados do Cardputer ADV, distinguir Wi-Fi, Bluetooth Low Energy e LoRa e preparar a ligacao de um periferico externo sem adivinhar pinos ou tensoes.

![Cardputer ADV com o teclado integrado, perifericos externos e ligacoes sem fios](../../imagens/13-perifericos.svg)

*Figura 13: esquema conceptual; nao representa a pinagem nem a montagem mecanica de um CAP.*

## 1. Integrado nao significa ativado

O Cardputer ADV usa o ESP32-S3. O chip disponibiliza Wi-Fi de 2,4 GHz e Bluetooth 5 Low Energy (BLE). O modelo ADV tambem tem teclado integrado de 56 teclas, ecra horizontal, IMU BMI270, microfone MEMS, bateria, microSD e portas de expansao.

O firmware deste projeto usa Wi-Fi na app Sabemos e integra o core Meshtastic para o CAP LoRa-1262. O BLE liga a app mobile Meshtastic para configuracao. A app Sensores consulta a IMU e a tensao da bateria; identifica o microfone, mas nao capta audio.

| Tecnologia ou componente | No ADV | O que permite |
| --- | --- | --- |
| Wi-Fi 2,4 GHz | Integrado no ESP32-S3 | A app Sabemos consulta o feed RSS por HTTPS |
| Bluetooth 5 LE | Integrado no ESP32-S3 | A app Meshtastic mobile configura o dispositivo |
| Teclado de 56 teclas | Integrado no Cardputer ADV | Entrada local lida pela biblioteca M5Cardputer |
| LoRa 1262 | CAP/modulo externo | A app Meshtastic apresenta nos e mensagens de malha |
| GNSS/GPS | Integrado no CAP LoRa-1262 do Mesh Kit | Obter localizacao quando ha sinal de satelite |
| BMI270 | Integrado | Medir aceleracao e velocidade angular em tres eixos |
| Microfone MEMS | Integrado | Entrada de audio, se uma app o inicializar |
| Portas Grove e EXT | Integradas | Ligar sensores, modulos e outros perifericos compatíveis |

O ESP32-S3 suporta **BLE**, nao Bluetooth Classic. LoRa tambem nao e Wi-Fi: LoRa e uma tecnologia de radio para mensagens pequenas; LoRaWAN e um protocolo/rede que pode usar LoRa e requer infraestrutura compativel. Um modulo LoRa externo nao cria, por si so, uma ligacao a Internet.

No firmware completo, **BLE Scanner** (`J`) observa passivamente ate 24
enderecos BLE numa janela de 30 segundos; setas mudam de pagina e Backspace
sai. `V` alterna entre lista, radar esquematico e malha temporal RSSI. O radar
usa angulos arbitrarios e distancia nao calibrada; a malha mostra contagens por
bandas de sinal a cada dois segundos, nao posicoes 3D. Antes de iniciar e pedida
confirmacao: o Wi-Fi desliga-se e, se necessario, o aparelho reinicia
temporariamente sem Meshtastic. Ao sair apos iniciar BLE, reinicia e recupera a
preferencia da malha. O espelho debug e pausado. As observacoes nao sao guardadas
nem enviadas; a consola serie recebe apenas a contagem agregada. Nomes podem
faltar, anuncios podem nao aparecer e enderecos
aleatorios podem alterar a contagem. `~m` e uma estimativa nao calibrada de
RSSI baseada em -59 dBm a um metro, nao CSI nem distancia fiavel; nao identifica
ou conta pessoas.

```mermaid
flowchart LR
    Teclado[Teclado integrado] --> App[App no ESP32-S3]
    App --> WiFi[Sabemos via Wi-Fi]
    App --> BLE[Meshtastic via BLE]
    App --> CAP[CAP LoRa-1262]
    CAP --> Radio[LoRa Meshtastic]
```

**Leitura do diagrama:** o teclado ja pertence ao aparelho; Sabemos usa Wi-Fi e Meshtastic usa BLE para configuracao e o radio externo para a malha. Iniciar Sabemos desliga BLE ate ao proximo reinicio, porque o firmware Meshtastic nao mantem os dois ativos em simultaneo.

## 2. Teclado integrado e teclados externos

O teclado do ADV faz parte do equipamento: sao 56 teclas, lidas pelo controlador TCA8418 atraves do barramento I2C. No firmware deste projeto, `M5Cardputer.update()` atualiza a biblioteca e `M5Cardputer.Keyboard` fornece os eventos. As setas navegam no launcher; a app Teclado recebe letras, numeros e simbolos, com Tab, Enter e Backspace para editar texto temporario. Fn + Backspace regressa ao launcher. O teclado nao e um periferico que seja preciso ligar ou emparelhar.

Nos menus e listas, **;** sobe, **.** desce, **,** vai para a
esquerda e **/** para a direita, sem Fn. No leitor mudam de pagina e nas
definicoes ajustam o brilho; na selecao de rede Wi-Fi e no Sabemos movem a
selecao ou o resumo. Estas teclas e os simbolos com Shift nao inserem
pontuacao, exceto na app Teclado.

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

No OS Lite, o microSD usa o controlador SPI3, separado do controlador do ecra;
o CS 5 do CAP e mantido inativo para nao disputar o MISO. Isto nao inicializa
nem transmite pelo radio. Se a montagem falhar, confirme a insercao e teste um
cartao FAT32; nao e necessario apagar ou formatar o cartao para fazer esta
verificacao. A correcao requer teste no dispositivo.

Os sinais GPIO do ESP32-S3 sao de 3,3 V. Um pino de alimentacao marcado 5V nao torna os sinais tolerantes a 5 V. Nao ligue saidas de 5 V diretamente a GPIOs. Desligue a alimentacao antes de cablar e confirme no manual a tensao, corrente, orientacao do conector e protecao necessaria.

## 4. Cardputer Mesh Kit, CAP LoRa 1262 e Meshtastic

O Cardputer Mesh Kit combina o Cardputer ADV com o CAP LoRa-1262. Segundo o [guia oficial do Mesh Kit](https://docs.m5stack.com/en/guide/cardputer_mesh_kit/meshtastic), o CAP inclui tambem um recetor GNSS/GPS. Tanto o radio como o GPS pertencem ao CAP externo, nao ao ADV isolado. A app Meshtastic do projeto integra o core upstream `v2.7.26`, fixado no commit `54e0d8d0ab2ff56b3a9ce967e53f79e49af560fb`, e a variante oficial do Cardputer ADV. Essa inicializacao configura o radio SX1262 e o expansor PI4IOE5V6408 do CAP (endereco I2C `0x43`); nao ligue ou inicialize estes sinais por tentativa.

Na variante Lite experimental, a app **GPS** (`9`) recebe NMEA a 115200 baud
do TX do GPS do CAP no GPIO 15 do ADV, conforme o
[mapa oficial do CAP LoRa-1262](https://docs.m5stack.com/en/cap/Cap_LoRa-1262).
Mostra coordenadas apenas com uma posicao recente; sem dados ou sem fix, indica
o estado em vez de inventar uma posicao. A leitura permanece local, sem gravar
coordenadas. A rececao pode demorar e requer vista para o ceu. Ainda nao ha
mapa OSM, rotas ou teste fisico da app.

**Seguranca da antena:** instale a antena adequada antes de ligar ou alimentar o CAP. A M5Stack alerta que transmitir sem antena pode danificar o hardware. Siga o manual do CAP e as regras de radiofrequencia da sua regiao.

O Meshtastic e uma implementacao de comunicacao em malha que pode usar este radio. O firmware oficial para o Mesh Kit oferece vistas de nos, mensagens, sinal, localizacao e configuracao LoRa. A vista de direcao posiciona o no local ao centro e apresenta os outros nos pela direcao relativa ao norte verdadeiro; e uma visualizacao de direcao baseada nos dados dos nos, nao um sensor radar que deteta objetos.

O firmware integrado preserva o launcher e acrescenta uma app Meshtastic simplificada: mostra estado do radio, nos conhecidos e a ultima mensagem recebida. As setas cima/baixo percorrem os nos; `T` inicia uma mensagem de difusao no canal primario 0; `Enter` pede confirmacao, `Y` coloca a mensagem na fila e `N` regressa a edicao. Backspace volta ao launcher. Esta app nao reproduz todas as paginas do firmware Meshtastic oficial nem permite ainda selecionar destinatarios.

Antes de transmitir, ligue-se pela app Meshtastic mobile via BLE e escolha a regiao LoRa apropriada a sua localizacao e legislacao. O firmware nao assume uma regiao: com a regiao `UNSET`, radio indisponivel ou TX desativada, o envio e bloqueado. Instale a antena antes de alimentar o CAP. A app nao inicia testes RF automaticamente; use apenas frequencias e parametros legais.

No ESP32-S3, a configuracao Meshtastic nao mantem Wi-Fi e Bluetooth ativos ao mesmo tempo. O BLE e usado para configurar a malha; ao iniciar uma ligacao Wi-Fi na app Sabemos, o firmware desativa BLE ate reiniciar. O radio LoRa e a app OS continuam disponiveis. Depois de reiniciar, BLE volta conforme a configuracao persistente.

O CAP e inicializado pelo codigo upstream. Uma comunicacao Meshtastic exige outro no compativel, canal e chave partilhados. LoRa nao garante sigilo, entrega nem autenticacao sem a configuracao adequada; nao envie dados pessoais ou segredos sem protecao.

LoRa nao garante sigilo, entrega nem autenticacao por si so. Mensagens de controlo precisam de um desenho de protocolo adequado; nao envie dados pessoais ou segredos sem protecao apropriada. Use apenas frequencias, potencia, antenas e deveres de identificacao permitidos na regiao. Nao transmita continuamente para testar um simples menu.

O codigo upstream esta coberto pela [GPL-3.0](../../../LICENSE). O firmware integrado ainda precisa de validacao fisica no ADV com o CAP, incluindo rececao, antena, regiao, teclado e coexistencia das apps. Compilar nao comprova uma transmissao RF.

## 5. Wi-Fi e o leitor Sabemos

A app **Sabemos** usa o Wi-Fi do ESP32-S3 para consultar `https://sabemos.app/rss.xml`. A interface e um leitor compacto de noticias: mostra ate oito titulos e permite abrir o resumo, a categoria e a fonte. Nao e um navegador geral, nao executa JavaScript e nao apresenta os artigos integrais. O feed e publicado pelo proprio site e pode mudar ou ficar indisponivel.

Introduza SSID e palavra-passe com o teclado integrado, no proprio aparelho. Na versao normal a palavra-passe aparece mascarada; no Lite experimental comeca visivel e `Tab` permite oculta-la. Nao partilhe o ecra enquanto a palavra-passe estiver visivel. As novas credenciais ficam apenas na RAM e desaparecem ao reiniciar; versoes anteriores podem ter guardado credenciais na flash. A tecla `C` permite reconfigurar a rede. Ao iniciar Wi-Fi, o BLE Meshtastic e desativado ate reiniciar; esta limitacao e indicada na interface. Use apenas uma rede autorizada.

O dispositivo sincroniza a hora pela rede antes de validar o HTTPS. O leitor verifica o certificado do servidor com a raiz de confianca configurada para o Sabemos; nao desativa a verificacao TLS. A consulta decorre numa tarefa separada para que o ciclo principal continue a chamar `M5Cardputer.update()` e a ler o teclado. A interface indica a ligacao, a sincronizacao, a carga e os erros; Backspace cancela a tentativa de ligacao e `R` volta a tentar.

## 6. Bluetooth Low Energy

BLE e usado pelo core Meshtastic para a app mobile configurar regiao, canais e nos. Nao e Bluetooth Classic nem fornece acesso a Internet. Use apenas uma app e um dispositivo autorizados; ao iniciar Wi-Fi para Sabemos, BLE fica desligado ate ao reinicio seguinte.

### Wi-Fi CSI: experiencia de variacao do sinal

O grafico circular e uma ilustracao da variacao global de CSI: nao e um mapa
do espaco nem mostra a direcao, distancia ou identidade de objetos ou pessoas.

A variante Lite experimental acrescenta uma app **Wi-Fi CSI**; a versao Lite
publicada e a versao Meshtastic nao a incluem. O ESP32-S3 pode recolher
informacao de estado do canal (CSI) dos pacotes Wi-Fi recebidos. Alteracoes
no ambiente podem afetar esse canal, mas interferencia, movimento da placa,
mudancas na rede e ruido tambem podem alterar a leitura.

1. Ligue-se a uma rede Wi-Fi **autorizada** pela app Sabemos ou, no Lite
   experimental, em **Definicoes** com `W`. Regresse ao launcher. A app CSI usa
   apenas amostras do ponto de acesso ligado.
2. Abra **Wi-Fi CSI** com `8`. O ecra mostra o SSID ligado, sinal RSSI em dBm
   e canal, sem guardar estes dados. Mantenha a placa e o espaco quietos durante
   pelo menos 10 segundos; sao necessarias pelo menos dez amostras validas e
   uma amostra recente.
3. Depois da calibracao, a app compara a forma normalizada das subportadoras
   com a referencia, usando `|I| + |Q|` como aproximacao da amplitude. Um
   limite heuristico baseado na variacao durante a calibracao assinala uma
   alteracao do sinal. `C` recalibra e Backspace desativa a recolha e volta
   ao menu.

O RSSI e a intensidade recebida do sinal Wi-Fi, em dBm; nao e uma medicao de
distancia nem identifica objetos. Se o nome for longo, `~` indica que foi
abreviado no ecra. A variacao CSI compara amostras com a calibracao e e uma
medida diferente do RSSI.

Se nao houver trafego ou nao chegarem amostras compativeis, a calibracao fica
em espera; gere trafego na rede autorizada. Uma leitura antiga e assinalada
como tal, e uma mudanca de ponto de acesso ou canal reinicia a calibracao.
Se aparecer **Wi-Fi desligado**, volte a ligar em Definicoes; `R` reinicia o CSI
ou tenta iniciar novamente se estiver indisponivel. **Dados indisponiveis** ou
**Aguardar rede** indicam que nao foi possivel consultar a rede ligada; nao
representam um sinal de zero. A app nao guarda os dados no cartao.
**Nao identifica objetos ou pessoas, nao mede distancia nem prova
presenca ou ausencia.** Os falsos alertas e falhas sao possiveis; nao utilize
para seguranca, vigilancia ou decisoes criticas. O metodo e os limiares ainda
nao foram validados no ADV fisico e exigem testes em cada ambiente.

## 7. Um plano de integracao seguro

Antes de adicionar o modulo ao OS:

1. Registe modelo exato e revisao do Cardputer e do CAP.
2. Leia os esquemas e a pinagem dos dois produtos.
3. Confirme alimentacao, niveis logicos, interface e pinos ja ocupados.
4. Compile e teste um exemplo independente do fabricante.
5. Verifique que `M5Cardputer.update()` continua a ser chamado regularmente.
6. Mostre estados de ligacao e erros; nao substitua uma falha por dados inventados.
7. Teste o retorno por Backspace e a navegacao do teclado.
8. Configure a regiao e instale a antena antes de qualquer transmissao autorizada.
9. Compile e teste primeiro a rececao; valide transmissao apenas com outro no autorizado.

Nao altere ou formate o microSD para testar radios. Nao grave credenciais no repositorio. Antes de transmitir por RF, valide as regras locais e use apenas dispositivos e servicos que tem permissao para testar.

## 8. Exercicios

**Basico:** classifique cada item como integrado ou externo: BMI270, Wi-Fi, BLE, CAP LoRa 1262 e um sensor de temperatura ligado ao Grove.

**Intermedio:** desenhe uma tabela de pinos para o modulo concreto que possui. Marque GND, alimentacao, interface e cada sinal; compare-a com o mapa do EXT e identifique conflitos com microSD, I2C e teclado.

**Projeto:** descreva a diferenca entre configurar a malha por BLE e transportar mensagens por LoRa. Explique por que abrir Sabemos desativa BLE ate reiniciar, e como a app impede o envio antes de escolher uma regiao.

**Checkpoint:** explique por que Wi-Fi, BLE e LoRa nao sao sinonimos, por que o ADV nao tem LoRa integrado, e por que a antena e a regiao devem ser verificadas antes de transmitir.

## Fontes para continuar

- [Cardputer ADV: especificacoes e pinagem](https://docs.m5stack.com/en/core/Cardputer-Adv).
- [Cardputer Mesh Kit com Meshtastic](https://docs.m5stack.com/en/guide/cardputer_mesh_kit/meshtastic).
- [Teclado M5Cardputer](https://docs.m5stack.com/en/arduino/m5cardputer/keyboard).
- [ESP32-S3: Wi-Fi e Bluetooth LE](https://www.espressif.com/en/products/socs/esp32-s3).
- [Arduino para M5Cardputer](https://docs.m5stack.com/en/arduino/m5cardputer/program).

A documentacao do CAP LoRa depende da referencia exata; use o manual e o esquema fornecidos com o seu modulo.

[Anterior](../12-diagnostico-evolucao/README.md) | [Seguinte](../14-sabemos/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Inicio](../01-conhecer-cardputer/README.md)
