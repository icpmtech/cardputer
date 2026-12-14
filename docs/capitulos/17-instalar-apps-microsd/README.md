# Capitulo 17 - Aplicacoes do microSD no Lite experimental

[Anterior](../16-mesh-kit/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../18-mercado-financeiro/README.md)

## Objetivo

Conhecer a instalacao experimental de firmware de aplicacao a partir do
microSD e compreender os limites de compatibilidade e recuperacao.

![Cartao microSD e duas areas da flash](../../imagens/17-instalar-apps-microsd.svg)

**Atualizado:** o instalador evoluiu para a app **Apps** do
[capitulo 24](../24-apps-catalogo/README.md): aceita tambem imagens completas
(extrai a app), tem catalogo online, existe no firmware Meshtastic e foi
testado no Cardputer ADV. Este capitulo fica como introducao ao conceito.

## Firmware nao e uma app isolada

Um `.bin` ESP32-S3 contem firmware nativo. Ao executa-lo, o dispositivo
reinicia e esse firmware assume o controlo; nao e um processo isolado dentro
do Lite. Um ficheiro de aplicacao deve ser compilado para o Cardputer ADV.
Uma imagem completa de flash, um ficheiro para outra placa ou uma aplicacao
que dependa de particoes de dados diferentes pode nao funcionar.

O instalador experimental aceita apenas imagens de aplicacao, nao imagens
combinadas com bootloader ou tabela de particoes. Apenas uma aplicacao externa
fica na segunda particao; instalar outra substitui-a. O limite e 3 342 336
bytes. Copie os ficheiros para um microSD FAT32 usando o computador.

## Fluxo previsto

1. Abra **microSD**, navegue ate ao `.bin` e prima Enter.
2. Leia o aviso; Y confirma a substituicao da aplicacao externa, N cancela.
3. Aguarde a validacao e prima Enter para iniciar a aplicacao.
4. O objetivo do bootloader experimental e regressar ao Lite ao premir RST.
5. No explorador, I permite iniciar novamente a aplicacao instalada.

```mermaid
flowchart LR
    SD[ microSD: app BIN ] --> Check[Verificar imagem e recuperacao]
    Check -->|Confirmar| Flash[Gravar segunda particao]
    Flash --> Validate[Validar imagem ESP]
    Validate -->|Enter| App[Reiniciar na aplicacao]
    App -->|RST| Lite[Regressar ao Lite]
```

O mecanismo exige uma imagem Lite com bootloader de recuperacao especifico;
nao e suficiente atualizar apenas a aplicacao. O instalador verifica o
bootloader e a tabela de particoes antes de escrever. A validacao da imagem
nao comprova que o programa e seguro nem que foi feito para o ADV.

## Seguranca e recuperacao

Faca copia da flash e dos dados antes de testar. Aplicacoes externas podem
alterar a flash interna, as definicoes ou o microSD, e nao estao isoladas.
Um firmware incompativel ou malicioso pode danificar o bootloader ou as
particoes; a recuperacao por RST nao e garantida nesses casos. Guarde um
computador e cabo de dados para recuperacao USB.

O primeiro teste deve usar uma aplicacao conhecida, verificar o ecra, premir
RST e confirmar que o Lite regressa. Teste tambem cartao ausente, ficheiro
invalido, ficheiro demasiado grande e cancelamento. Nao remova o cartao nem
desligue a alimentacao durante a gravacao.

Inspiracao: [Launcher de bmorcelli](https://github.com/bmorcelli/Launcher)
e [documentacao do bootloader ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/bootloader.html).

[Anterior](../16-mesh-kit/README.md) | [Seguinte](../18-mercado-financeiro/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)
