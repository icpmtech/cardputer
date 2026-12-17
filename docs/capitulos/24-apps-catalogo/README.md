# Capitulo 24 - Apps: catalogo online e instalador

[Anterior](../23-sub-ghz-cc1101/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)

## O que vai aprender

Usar o Cardputer como um pequeno "lancador" de firmwares: ver o catalogo de
apps feitas para o Cardputer, descarregar uma para o microSD, grava-la na
flash ao lado do CardputerOS, arranca-la e voltar ao CardputerOS com RST.
Pelo caminho vai perceber como e feito um ficheiro `.bin`, o que e uma
tabela de particoes e porque o bootloader decide quem arranca.

A ideia vem do [Launcher de bmorcelli](https://github.com/bmorcelli/Launcher);
o codigo e o desenho aqui sao proprios do CardputerOS e o catalogo e a
[API publica do M5Burner](https://m5burner-api.m5stack.com/api/firmware), a
mesma que o programa M5Burner usa.

```mermaid
flowchart LR
    API[Catalogo M5Burner<br/>~3 MB JSON] -->|HTTPS, em fluxo| Lista[40 apps mais<br/>descarregadas]
    Lista -->|D| SD[/apps no microSD/]
    PC[Copiar pelo PC] --> SD
    SD -->|Y| OTA1[Particao ota_1]
    OTA1 -->|ENTER| App[App externa]
    App -->|RST ou desligar| OS[CardputerOS em ota_0]
```

*Figura 24.0: do catalogo ao arranque, e o regresso pelo bootloader de recuperacao.*

## 1. Firmware nao e uma app isolada

Um `.bin` para o ESP32-S3 e um programa inteiro: quando arranca, tem o
aparelho todo so para si. Por isso a "app externa" nao corre dentro do
CardputerOS: o CardputerOS **troca de programa** e reinicia.

A flash de 8 MB do Cardputer esta dividida em particoes
(`default_8MB.csv`):

| Particao | Endereco | Tamanho | Para que serve |
| --- | --- | --- | --- |
| nvs | 0x9000 | 20 KB | Definicoes (Preferences) |
| otadata | 0xE000 | 8 KB | Qual das apps arranca |
| app0 (ota_0) | 0x10000 | 3,2 MB | **CardputerOS** |
| app1 (ota_1) | 0x340000 | 3,2 MB | **App externa** |
| spiffs | 0x670000 | 1,5 MB | Dados (no Meshtastic: definicoes do no) |
| coredump | 0x7F0000 | 64 KB | Registo de falhas |

O CardputerOS fica sempre em `ota_0`; a app escolhida vai para `ota_1` e
substitui a anterior.

### Prototipo de modulo do CardputerOS

Os ambientes `cardputer-module-level`, `cardputer-module-battery`,
`cardputer-module-sound` e `cardputer-module-ultrasonic` compilam as apps
de sensores como firmwares separados, sem launcher e sem Meshtastic. Reusam
o codigo comum das quatro apps; nao se deve assumir que todo o codigo das
outras apps de sensores foi removido de cada imagem. Os prototipos ainda nao
estao ligados ao menu nem tem instalador seguro validado; nao os grave
manualmente. Foram preparados para manter o estado OTA pendente e regressar
por rollback ao sair, mas esse percurso ainda precisa de verificacao no aparelho.
Tambem existem entradas experimentais para Sensores, Tempo, GPS, Teclado e variantes Sub-GHz
(`cardputer-module-sensors`, `cardputer-module-tempo`, `cardputer-module-gps`,
`cardputer-module-keyboard`, `cardputer-module-subghz`,
`cardputer-module-rf`, `cardputer-module-listen`, `cardputer-module-fox` e
`cardputer-module-ham`). O GPS independente usa a UART diretamente, sem o
mapa ou os dados de posicao do Meshtastic. O Tempo independente usa a rede
previamente guardada no OS e nao permite configura-la no proprio modulo.
O Tempo usa HTTPS sem verificar o certificado ou a identidade do servidor;
previsoes e avisos podem ser adulterados na rede.
Estes prototipos nao comprovam poupanca de RAM nem resolvem, por si so, falhas HTTPS. O bootloader de
recuperacao experimental descrito abaixo continua inseguro.

## 2. Dois formatos de `.bin`

O catalogo e as releases do GitHub trazem dois tipos de ficheiro:

| Formato | Como se reconhece | O que se grava |
| --- | --- | --- |
| So a app | Comeca por `0xE9` e tem a descricao da app no 1.o segmento | O ficheiro todo |
| Imagem completa ("merged") | `0xE9` (bootloader) em 0x0 e `0xAA 0x50` (tabela de particoes) em 0x8000 | So a app, na particao `factory`/`ota_0` da tabela (quase sempre 0x10000) |

[FirmwareImage.cpp](../../../CardputerOS/FirmwareImage.cpp) le o cabecalho
(24 bytes), confirma o chip (`chip_id` 9 = ESP32-S3), percorre os segmentos
e calcula o tamanho exato da app: segmentos + 1 byte de checksum alinhado a
16 + 32 bytes de SHA-256. Assim nao copia o bootloader nem a tabela de
particoes de outro projeto, que estragariam a flash do Cardputer.

| App (dezembro 2026) | Ficheiro | App la dentro | Cabe em 3,2 MB? |
| --- | --- | --- | --- |
| Cardputer-Adv User Demo v0.3 | 2,7 MB | 2,5 MB | Sim |
| Bruce 1.17 | 4,4 MB | 4,3 MB | **Nao** |

## 3. O catalogo em fluxo

A lista completa do M5Burner tem cerca de 3 MB e 2700 firmwares para todos
os aparelhos M5Stack; so ~720 sao da categoria `cardputer`. O ESP32-S3 sem
PSRAM nao tem memoria para guardar 3 MB, por isso
[AppCatalog.cpp](../../../CardputerOS/AppCatalog.cpp) le o JSON **byte a
byte** enquanto chega:

- conta a profundidade (`[` `{` abrem, `]` `}` fecham) e sabe se esta num
  objeto ou numa lista;
- na profundidade 2 (cada firmware) guarda `name`, `author`, `category` e
  `download`;
- na profundidade 4 (cada versao) guarda `version`, `file` e `published`, e
  fica com a ultima versao publicada;
- no fim de cada firmware, se for `cardputer`, entra numa tabela de 40
  ordenada por descargas.

Memoria usada: ~5 KB para as 40 entradas e um bloco de 4 KB para a rede.
A lista fica guardada em `/apps/catalogo.tsv` para abrir sem rede; `A`
atualiza. Os ficheiros descarregam de
`https://m5burner-cdn.m5stack.com/firmware/<ficheiro>`; a API e o CDN usam
a raiz "DigiCert Global Root G2", a mesma da app Mercado.

## 4. A app

No menu, **A Apps** (segunda pagina). O ecra inicial tem tres entradas:

![Inicio da app Apps](../../imagens/ecras/apps-inicio.png)

*Figura 24.1: catalogo, apps no microSD e a app externa instalada.*

![Catalogo](../../imagens/ecras/apps-catalogo.png)

*Figura 24.2: catalogo por numero de descargas (setas, ENTER ver, A atualizar).*

![Detalhe](../../imagens/ecras/apps-detalhe.png)

*Figura 24.3: detalhe; D descarrega para `/apps`. Se o ficheiro ja estiver
no microSD, ENTER instala sem descarregar de novo.*

![Confirmar](../../imagens/ecras/apps-confirmar.png)

*Figura 24.4: antes de gravar: nome e versao lidos da propria imagem e o
tamanho da app contra o espaco da particao. Y grava, N cancela.*

![Instalada](../../imagens/ecras/apps-instalada.png)

*Figura 24.5: gravada e validada (`esp_ota_end` confere o SHA-256). ENTER arranca.*

![Nao cabe](../../imagens/ecras/apps-nao-cabe.png)

*Figura 24.6: o Bruce precisa de 4394 KB; a particao tem 3264 KB. Nada e gravado.*

![Apps no microSD](../../imagens/ecras/apps-microsd.png)

*Figura 24.7: `.bin` em `/apps`, copiados pelo PC ou descarregados.*

| Tecla | Onde | Faz |
| --- | --- | --- |
| setas / ENTER | todas | mover / abrir |
| A | catalogo | descarregar de novo a lista |
| D | detalhe | descarregar para `/apps` e abrir o instalador |
| Y / N | instalador | gravar / cancelar |
| ENTER | instalada | arrancar a app externa |
| BACKSPACE | todas | voltar (cancela uma descarga) |

### microSD: criar e apagar pastas

O explorador (**microSD**) ganhou duas teclas: **N** cria uma pasta (letras,
numeros, `-` e `_`, ate 24) e **D** apaga um ficheiro ou uma pasta **vazia**,
depois de Y. ENTER num `.bin` abre o instalador; **I** mostra a app externa
instalada.

## 5. Modo instalador no firmware Meshtastic

Com a malha a correr sobram cerca de 60 KB de memoria; o Wi-Fi precisa de
~55 KB e o HTTPS de mais ~40 KB. Em vez de falhar a meio, a app pede um
arranque especial:

![Modo instalador](../../imagens/ecras/apps-modo-instalador.png)

*Figura 24.8: Y reinicia sem Meshtastic e abre a app Apps.*

O pedido fica numa variavel `RTC_NOINIT_ATTR`, uma zona de RAM que
sobrevive a um reinicio por software. No arranque, `AppStore::takeInstallerBoot()`
le-a e apaga-a, e o CardputerOS salta `MeshtasticApp::begin()`. Sair da app
(BACKSPACE no inicio) reinicia de novo, ja com Meshtastic. Instalar um
`.bin` que ja esta no microSD nao precisa de rede, por isso funciona sem
reiniciar.

## 6. Voltar ao CardputerOS: o bootloader de recuperacao

Quem arranca depois de um reinicio e o **bootloader** (em 0x0), que le
`otadata`. O bootloader do Arduino tem *rollback*, mas as apps Arduino
marcam-se validas logo no arranque; sem mais nada, a app externa ficava a
arrancar para sempre.

O projeto [bootloader/](../../../bootloader) junta um gancho ao bootloader
do ESP-IDF 4.4:

```c
void bootloader_after_init(void) {
    if (esp_rom_get_reset_reason(0) == RESET_REASON_CPU0_SW) return;
    // ligar, RST, watchdog: arranca sempre ota_0 (CardputerOS)
    ...bootloader_utility_load_boot_image(&state, 0);
}
```

Um reinicio **por software** (o `ESP.restart()` do instalador) segue o
`otadata` e arranca a app externa. Qualquer outro (ligar, RST, falha)
arranca o CardputerOS. O instalador so grava se o bootloader em 0x0 tiver o
SHA-256 esperado
([RecoveryFingerprint.generated.h](../../../CardputerOS/RecoveryFingerprint.generated.h));
`scripts/Build-CardputerAdv.ps1 -UploadPort COMx -RecoveryBootloader` grava-o
depois do firmware.

### Aviso: o bootloader de recuperacao esta desligado

No aparelho, este bootloader mostrou um defeito grave: com ele em 0x0, o
firmware **deixa de esperar pelo fim das gravacoes na flash**. O registo
mostrava:

```text
E esp_littlefs: Corrupted dir pair at {0x0, 0x1}
E esp_littlefs: Failed to format filesystem
```

e as definicoes do Meshtastic nunca ficavam guardadas. Como se chegou a
causa, passo a passo (um bom exemplo de depuracao):

1. **Ler a flash por fora.** `esptool read_flash 0x670000 0x3000` mostrou um
   superbloco LittleFS valido, escrito pelo proprio firmware.
2. **Montar a imagem no PC** com `littlefs-python`: montou sem erros. Os
   dados estavam bem; era o firmware que os lia mal.
3. **Trocar so o bootloader.** Com o bootloader normal do Arduino em 0x0, o
   mesmo firmware montou o LittleFS a primeira. Com o de recuperacao voltou
   a falhar, tanto por RST como por `ESP.restart()`.
4. **Medir.** Escrever 512 bytes e ler logo a seguir devolvia `ff ff ff ff`,
   e apagar 1,5 MB "terminava" em 0,6 s (o chip demora segundos). O
   controlador da flash dava as operacoes por acabadas antes de o chip
   acabar.

Por isso `-RecoveryBootloader` e opcional e vem desligado, e o instalador
recusa gravar sem ele ("Falta o bootloader de recuperacao."). O catalogo, as
descargas para o microSD e a verificacao das imagens continuam a funcionar.
Corrigir este bootloader (por exemplo, compila-lo com as mesmas opcoes do
bootloader do Arduino) fica como exercicio avancado.

## 7. Cuidados

- **Dados partilhados.** A particao `spiffs` e a mesma para todas as apps.
  O Meshtastic guarda nela as definicoes do no; uma app que a formate (o
  Bruce traz LittleFS e formata o que nao consegue montar) apaga essas
  definicoes. Apps em ESP-IDF sem sistema de ficheiros, como o User Demo,
  nao lhe tocam.
- **Tamanho.** So cabem apps ate 3264 KB. O Bruce e outros firmwares
  grandes pedem uma tabela de particoes diferente (por exemplo `ota_0` de
  3 MB e `ota_1` de 4,4 MB), o que obriga a gravar tudo por USB e apaga a
  particao de dados.
- **Confianca.** A validacao confirma que a imagem esta inteira e e para o
  ESP32-S3; nao diz se o programa e seguro. Instale so o que conhece.

## 8. Testar sem aparelho

O emulador (capitulo 20) tem a app nas duas variantes, com respostas
"enlatadas": um catalogo curto, imagens completas geradas (o Bruce com o
tamanho real, para mostrar a recusa) e o OTA simulado. O botao/comando
`wifi on` liga uma rede simulada; sem ele a app mostra "Sem Wi-Fi" ao fim
de 20 s.

## 9. Como o codigo se liga

| Ficheiro | Papel |
| --- | --- |
| [FirmwareImage.cpp](../../../CardputerOS/FirmwareImage.cpp) | Ler `.bin`: so app ou completo, chip, tamanho exato |
| [AppCatalog.cpp](../../../CardputerOS/AppCatalog.cpp) | Leitor JSON em fluxo do catalogo M5Burner |
| [AppStore.cpp](../../../CardputerOS/AppStore.cpp) | A app: vistas, Wi-Fi, HTTPS, descargas, modo instalador |
| [FirmwareInstall.cpp](../../../CardputerOS/FirmwareInstall.cpp) | Gravar em `ota_1` (`esp_ota_*`) e arrancar |
| [Storage.cpp](../../../CardputerOS/Storage.cpp) | Explorador: N pasta, D apagar, ENTER num `.bin` |
| [bootloader/](../../../bootloader) | Bootloader de recuperacao |

## 10. Validacao

`tests/host/run.ps1` corre:

- [appstore_test.cpp](../../../tests/host/appstore_test.cpp): imagens so app,
  completas, chip errado, truncadas, descricao invalida; catalogo lido em
  pedacos de 1, 7 e 4096 bytes, filtro de categoria, versao publicada,
  ordenacao e nomes de ficheiro;
- [firmware_install_test.cpp](../../../tests/host/firmware_install_test.cpp):
  sem bootloader de recuperacao, particoes erradas, ficheiro invalido, app
  grande demais, erros de leitura/gravacao/validacao e arranque;
- [installer_navigation_test.cpp](../../../tests/host/installer_navigation_test.cpp):
  criar pasta, apagar (pasta vazia e recusa de pasta com conteudo), tecla A.

## 11. Exercicios

**Basico:** no emulador, abra o catalogo, tente instalar o Bruce e leia a
mensagem. Quantos KB faltam?

**Intermedio:** some a mao o tamanho da app de uma imagem: cabecalho,
segmentos, checksum e hash. Confira com o que a app mostra.

**Projeto:** acrescente ao detalhe a data da versao (`published_at`) e um
teste em `appstore_test.cpp`.

**Checkpoint:** explique porque um reinicio por software arranca a app
externa e o botao RST arranca o CardputerOS.

## Fontes para continuar

- [Launcher (bmorcelli)](https://github.com/bmorcelli/Launcher).
- [Formato de imagem da app (ESP-IDF)](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/app_image_format.html).
- [Tabelas de particoes](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/partition-tables.html)
  e [OTA](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/ota.html).
- [Capitulo 17: instalar do microSD](../17-instalar-apps-microsd/README.md).

[Anterior](../23-sub-ghz-cc1101/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)
