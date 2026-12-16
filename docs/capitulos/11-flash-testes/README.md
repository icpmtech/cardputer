# Capitulo 11 - Compilar, gravar por USB e testar

[Anterior](../10-microsd-livros/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: diagnostico](../12-diagnostico-evolucao/README.md)

## O que vai aprender

Distinguir compilacao, empacotamento, gravacao e teste. O instalador no Chrome destina-se ao firmware principal, nao aos sketches independentes dos exercicios.

Consulte a disponibilidade da imagem experimental no [instalador online](https://livro.sabemos.app/flash/). O projeto ainda nao foi testado em hardware fisico. Os passos seguintes explicam como compilar e servir a sua propria imagem.

![Fluxo de gravacao com binarios, imagem completa, Chrome e Cardputer](../../imagens/11-flash-usb.svg)

*Figura 11: a imagem completa e enviada pelo navegador para o dispositivo escolhido.*

## 1. Quatro etapas distintas

| Etapa | Entrada | Resultado |
| --- | --- | --- |
| Compilar | Codigo, bibliotecas e configuracao | Binarios |
| Empacotar | Binarios e parametros de flash | Imagem completa para a web |
| Gravar | Imagem e dispositivo selecionado | Nova flash no equipamento |
| Testar | Equipamento a executar | Comportamentos observados |

Uma imagem gerada com sucesso pode ainda conter um programa com um erro logico. Um upload concluido pode ainda precisar de verificacao no ecra.

## 2. Compilar o projeto principal

No terminal do PlatformIO, na raiz:

```powershell
platformio run -e cardputer-adv
```

Espere pelo resultado final. Os binarios ficam em `.pio\build\cardputer-adv`. Se a compilacao falhar, nao continue como se tivesse criado a nova versao: podem existir ficheiros antigos nessa pasta.

No Windows, se a compilacao falhar com `CreateProcess: No such file or
directory` por causa de caminhos longos, use
`.\scripts\Build-CardputerAdv.ps1`. O script usa temporariamente um
caminho curto para os pacotes ja instalados e remove-o no fim.

Para recompilar a variante de diagnostico no Windows, use
`.\scripts\Build-CardputerAdvDebug.ps1`. O PlatformIO reutiliza os objetos em
`.pio\build-audio-check\cardputer-adv-debug`; nao limpe a pasta nem execute
outro build nela ao mesmo tempo. Alterar flags ou dependencias pode obrigar a
recompilar mais ficheiros. Os caminhos de inclusao comprimidos sao reutilizados
durante o build. O script nao grava o dispositivo.

Para compilar o OS sem Meshtastic, use `platformio run -e cardputer-os`. Os seus binarios ficam em `.pio\build\cardputer-os`; esta versao nao inclui malha LoRa.

Ao arrancar, o ecra mostra **sabemos.app** e "A iniciar..." durante a
inicializacao. O menu ou a aplicacao de arranque substitui essa imagem quando
estiver pronta; nao ha uma espera artificial para o logotipo.

Para os exemplos Arduino do livro, use o respetivo sketch no Arduino IDE. O empacotador deste projeto usa caminhos e parametros especificos do Cardputer OS.

## 3. Gerar a imagem web

No PowerShell:

```powershell
.\scripts\Prepare-WebFlash.ps1
```

Se o Core nao estiver no PATH, indique o seu executavel:

```powershell
.\scripts\Prepare-WebFlash.ps1 -PlatformIO "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
```

O [script](../../../scripts/Prepare-WebFlash.ps1) consulta a instalacao do PlatformIO e combina os segmentos:

| Segmento | Offset |
| --- | --- |
| Bootloader | `0x0000` |
| Tabela de particoes | `0x8000` |
| `boot_app0` | `0xe000` |
| Aplicacao | `0x10000` |

O resultado e `docs\flash\firmware.bin`, com parametros DIO, 80 MHz e flash de 8 MB, correspondentes ao ambiente atual. O ficheiro nao precisa de ter 8 MB de comprimento; esse parametro descreve a flash configurada.

O script **nao recompila**. Execute-o depois de cada nova compilacao que queira distribuir.

Para a variante sem Meshtastic, depois de compilar com sucesso execute `.\scripts\Prepare-WebFlash.ps1 -Environment cardputer-os`. O resultado e `docs\flash\firmware-os.bin`, separado da imagem completa. Na pagina, escolha **OS sem Meshtastic**.

## 4. Servir a pagina local

Com Node.js instalado, execute:

```powershell
node .\web\serve.mjs
```

Abra **http://localhost:8090** no Chrome de computador. Nao abra o HTML diretamente. Web Serial precisa de um contexto permitido, como localhost ou HTTPS.

A pagina carrega ESP Web Tools 10.5.2 do unpkg, pelo que requer Internet. O firmware e servido localmente pelo [servidor do projeto](../../../web/serve.mjs).

Se 8090 estiver ocupada, identifique o servico antes de agir. Nao termine processos desconhecidos ou de outros utilizadores. Para parar o nosso servidor, use Ctrl+C no terminal onde o iniciou.

## 5. Preparar o ADV

Antes de substituir o firmware, guarde uma copia de seguranca do que for importante. Ter apenas este codigo-fonte nao recupera automaticamente o firmware anterior.

Siga o modo de download oficial:

1. Coloque o interruptor em OFF.
2. Mantenha G0 premido.
3. Ligue o cabo USB-C de dados ao computador.
4. Solte G0 depois de ligar.

Feche monitores serie que possam estar a usar a porta. A porta COM pode mudar; nao dependa de um numero observado numa ligacao anterior.

## 6. Confirmar no navegador

```mermaid
flowchart TD
    Pagina[Abrir pagina em localhost:8090] --> Pronto{Firmware e Web Serial disponiveis?}
    Pronto -->|Nao| Erro[Ler mensagem e corrigir]
    Pronto -->|Sim| Aviso[Confirmar aviso]
    Aviso --> Porta[Conectar e selecionar porta]
    Porta --> Install[Escolher Install e confirmar]
    Install --> Gravar[Gravar sem desligar o cabo]
    Gravar --> Testar[Reiniciar e testar no ADV]
```

O aviso da pagina desbloqueia a ligacao USB; a instalacao ainda exige as confirmacoes do dialogo.

O manifesto seleciona ESP32-S3, mas nao distingue o ADV de todas as outras placas com esse chip. Escolha apenas o seu Cardputer ADV.

**A instalacao substitui o firmware atual.** Se selecionar a opcao de apagar o dispositivo, tambem remove dados da flash interna. O microSD nao e formatado por esse processo.

Nao desligue o cabo durante a gravacao. Quando terminar, reinicie e coloque o interruptor em ON.

## 7. Testes no hardware

Execute e registe:

- [ ] Menu e app Sensores apresentados na horizontal.
- [ ] As setas selecionam e Enter abre.
- [ ] Backspace permite regressar.
- [ ] Sobre apresenta o ecra esperado.
- [ ] Sensores abre sem microSD e mostra aceleracao e giroscopio.
- [ ] Sensores identifica o microfone MEMS sem o ativar.
- [ ] Os valores variam ao inclinar ou rodar suavemente o ADV.
- [ ] A bateria apresenta mV e nivel estimado com o interruptor em ON, ou aviso de indisponibilidade.
- [ ] Backspace sai de Sensores e permite abrir outra app.
- [ ] Sem cartao, existe mensagem explicita.
- [ ] Sem `books`, existe mensagem explicita.
- [ ] Com `books` vazia, informa ausencia de TXT.
- [ ] Livro vazio nao provoca reinicio.
- [ ] Livro com varias paginas permite avancar e recuar.
- [ ] R permite tentar novamente com um cartao valido.

Nao marque testes que nao executou. "Compilou" nao e sinonimo de "testado no dispositivo".

## 8. Exercicio e conclusao

Escolha uma mudanca pequena de texto, compile, empacote e compare a nova interface depois de gravar, se tiver autorizado essa substituicao. Registe separadamente o resultado de cada etapa.

**Checkpoint:** porque copiar apenas o binario da aplicacao nao equivale a preparar uma instalacao completa? Porque o arranque tambem depende do bootloader, da tabela de particoes e dos outros segmentos apropriados.

[Modo de download oficial](https://docs.m5stack.com/en/core/Cardputer-Adv) e [ESP Web Tools](https://esphome.github.io/esp-web-tools/).

[Anterior](../10-microsd-livros/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte: diagnostico](../12-diagnostico-evolucao/README.md)
