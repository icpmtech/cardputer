# Cardputer OS

Firmware experimental para o **M5Stack Cardputer ADV**: um ambiente OS com menu de aplicacoes, leitor de livros offline e monitor dos sensores integrados. Usa Arduino/FreeRTOS no ESP32-S3; nao e um kernel proprio nem tem processos isolados ou instalacao de apps externas.

## Aplicacoes do OS

- **Biblioteca:** lista e le ficheiros TXT do microSD, com navegacao por paginas.
- **Sensores:** aceleracao X/Y/Z em `g`, velocidade angular X/Y/Z em graus por segundo (`dps`), bateria em mV com percentagem estimada e identificacao do microfone MEMS integrado (sem captura de audio).
- **Sobre:** identifica o firmware e a versao 0.2.
- **Teclado:** testa entrada temporaria de caracteres; nao grava no microSD.

O launcher usa um visual desktop compacto: quatro cartoes arredondados numa grelha 2 x 2, selecao azul e barra inferior, desenhados para o ecra 240 x 135. A navegacao continua disponivel pelo teclado integrado.

Na app Sensores, a interface usa o ecra na horizontal. A IMU e consultada a cada 200 ms e a bateria a cada segundo, sem esperas longas no ciclo principal. Backspace volta ao menu e interrompe essas consultas da app. Nao precisa de microSD para usar Sensores.

O ESP32-S3 tambem oferece Wi-Fi 2,4 GHz e Bluetooth Low Energy (BLE), mas este firmware ainda nao os usa. LoRa exige o CAP externo; o Cardputer Mesh Kit combina o ADV com o CAP LoRa-1262 e GNSS/GPS. Consulte o novo [capitulo sobre perifericos e conectividade](docs/capitulos/13-perifericos-externos/README.md) antes de ligar um modulo ou instalar Meshtastic.

A IMU de seis eixos do ADV e o BMI270. Uma amostra so e apresentada quando acelerometro e giroscopio foram atualizados e os valores sao finitos. A ausencia da IMU ou de uma amostra valida e indicada no ecra, sem apresentar zeros inventados ou a ultima amostra como se fosse nova.

O nivel da bateria e uma estimativa da biblioteca baseada na tensao, nao uma medicao exata de autonomia. Uma leitura invalida e sinalizada. Com o interruptor em OFF e alimentacao USB, a bateria pode estar desligada do circuito e a leitura nao representar o seu estado; use ON para a observar. O hardware nao disponibiliza corrente nem estado de carga por esta API. O microfone MEMS integrado e identificado na app, mas nao e ativado nem amostrado. Nao sao apresentados bussola, temperatura ambiente ou outros sensores inexistentes; sensores externos exigem hardware ligado as portas de expansao.

## Livro: aprender Cardputer

Curso para iniciantes, do hardware ao desenvolvimento de apps para o nosso OS. Cada capitulo tem a sua pasta com um **README**, objetivos, explicacoes, exercicios, um diagrama Mermaid e uma ilustracao SVG original guardada no projeto.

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

Comece no [capitulo 1](docs/capitulos/01-conhecer-cardputer/README.md) e use os links Anterior/Seguinte. O [guia do livro](docs/LIVRO.md) explica a organizacao. Os exemplos didaticos nao alteram automaticamente o firmware; gravar um exemplo substitui o programa instalado.

## Instalar

1. Instale o [Arduino IDE](https://www.arduino.cc/en/software/) e o [pacote de placas M5Stack](https://docs.m5stack.com/en/arduino/arduino_board), versao 3.2.3 ou superior.
2. No gestor de bibliotecas, instale **M5Cardputer** 1.1.1 ou superior e as dependencias pedidas. Para estas funcionalidades use M5Unified >= 0.2.10 e M5GFX >= 0.3.0.
3. Abra `CardputerOS/CardputerOS.ino`, selecione a placa **M5Cardputer** e a porta USB do dispositivo.
4. Compile e carregue o firmware. Isto substitui o firmware existente; guarde-o antes, se necessario. Se a porta nao aparecer, siga o [modo de download oficial](https://docs.m5stack.com/en/core/Cardputer-Adv).
5. Formate um microSD em FAT32, crie na raiz a pasta `books` e copie para ela ficheiros `.txt`. Por exemplo, copie `exemplos/boas-vindas.txt`. Insira o cartao e abra **Biblioteca**.

### Compilar com PlatformIO no VS Code

Abra a pasta do projeto no VS Code com a extensao PlatformIO IDE instalada. Aguarde a instalacao do PlatformIO Core e, na barra inferior, escolha **Build** (visto). A primeira compilacao descarrega a plataforma e as bibliotecas. O Build nao grava o dispositivo; a opcao **Upload** substitui o firmware existente.

### Gravar por cabo no Chrome

Requer Chrome de computador com Web Serial e Node.js para servir a pagina local:

1. Compile o firmware com **Build** ou `platformio run -e cardputer-adv`.
2. No PowerShell, na raiz do projeto, execute `.\scripts\Prepare-WebFlash.ps1`. Se necessario, indique `-PlatformIO "caminho\para\platformio.exe"`. O script usa os binarios da ultima compilacao, nao recompila.
3. Execute `node .\web\serve.mjs` e abra **http://localhost:8090** no Chrome. Pare o servidor com Ctrl+C quando terminar.
4. No ADV, coloque o interruptor em OFF, mantenha G0 premido, ligue o cabo USB-C de dados e solte G0.
5. Leia e confirme o aviso na pagina, clique em **Conectar por USB**, escolha a porta do Cardputer e confirme **Install** no dialogo. Feche primeiro outros monitores serie.

Isto substitui o firmware anterior; a opcao de apagar tambem remove dados da flash interna. O microSD nao e formatado. A gravacao so comeca apos as confirmacoes no navegador. Nao desligue o cabo durante a gravacao; no fim reinicie e coloque o interruptor em ON.

A pagina usa [ESP Web Tools](https://esphome.github.io/esp-web-tools/) 10.5.2, carregado do unpkg (requer Internet). Sirva sempre por localhost ou HTTPS, nao abra o HTML diretamente. O manifesto aceita ESP32-S3, mas nao distingue o ADV de outras placas com o mesmo chip: escolha apenas o seu Cardputer ADV.

O script gera `web/firmware.bin`, uma imagem completa para flash de 8 MB configurada em DIO/80 MHz: bootloader em `0x0000`, particoes em `0x8000`, boot_app0 em `0xe000` e aplicacao em `0x10000`. Estes parametros correspondem ao ambiente `cardputer-adv`; se alterar a placa ou as particoes, atualize tambem o empacotamento. O ficheiro gerado nao e versionado e deve ser recriado depois de cada compilacao.

## Controlos

| Tecla | Acao |
| --- | --- |
| W / S / A / D | Mover a selecao no launcher (vertical / horizontal) |
| 1 / 2 / 3 / 4 | Abrir diretamente Biblioteca, Sensores, Sobre ou Teclado no launcher |
| W / S | Mover na lista da biblioteca |
| Enter | Abrir a opcao ou o livro |
| A / D | Pagina anterior / seguinte no leitor |
| Backspace | Voltar, incluindo sair da app Sensores |
| R | Atualizar o cartao na biblioteca |
| Teclas imprimiveis em Teclado | Escrever caracteres temporarios |
| Tab / Enter / Backspace em Teclado | Recuo / nova linha / apagar |
| Fn + Backspace em Teclado | Voltar ao launcher |

O leitor mostra os primeiros 40 ficheiros TXT diretamente em `/books`, na ordem do cartao. O texto e apresentado com largura fixa; caracteres nao ASCII sao substituidos por `?`, pelo que se recomendam ficheiros ASCII sem acentos. Quebras de linha Windows e Unix sao aceites. Cada livro permite navegar ate 2048 paginas por abertura; a posicao nao e guardada. Nomes longos sao abreviados no ecra, mas o ficheiro completo e aberto. Cartoes removidos durante a leitura podem causar erros; volte e atualize a biblioteca.

## Projeto

- [Aprender Cardputer: do primeiro programa ao nosso OS](docs/LIVRO.md): curso para iniciantes, com eletronica basica, C++, ecra, teclado e um exemplo completo de OS com app Contador.
- [Skill para assistentes de IA](.github/skills/cardputer-adv/SKILL.md).
- [Exemplo de livro](exemplos/boas-vindas.txt).
- [Codigo do firmware](CardputerOS/CardputerOS.cpp).

## Validar

Compile com `platformio run -e cardputer-adv`. Os testes no computador usam um compilador C++17 `g++` no PATH: execute `.\tests\host\run.ps1` no PowerShell. Pode indicar outro caminho para g++ com `-Cxx`. Os testes simulam o hardware e cobrem navegacao, intervalos de leitura, falhas dos sensores e regressao do leitor; nao substituem um teste no ADV.

No dispositivo, abra Sensores sem cartao, confirme variacao dos eixos ao inclinar e rodar suavemente, observe a bateria com o interruptor em ON e use Backspace para regressar. Confirme tambem que Biblioteca e Sobre continuam acessiveis. Depois de recompilar, execute novamente o empacotador para atualizar a imagem de gravacao no Chrome.

## Referencias

- [Cardputer ADV: especificacoes e pinagem](https://docs.m5stack.com/en/core/Cardputer-Adv).
- [Teclado Arduino](https://docs.m5stack.com/en/arduino/m5cardputer/keyboard).
- [microSD Arduino](https://docs.m5stack.com/en/arduino/m5cardputer/sdcard).
- [IMU do ADV](https://docs.m5stack.com/en/arduino/m5cardputer/imu).
- [Bateria e limitacoes de leitura](https://docs.m5stack.com/en/arduino/m5cardputer/battery).
