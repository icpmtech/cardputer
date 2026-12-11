# Capitulo 16 - Mesh Kit e a app Meshtastic no Cardputer OS

[Anterior](../15-microsd-definicoes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../17-instalar-apps-microsd/README.md) | [Inicio](../01-conhecer-cardputer/README.md)

## O que vai aprender

Identificar os componentes do Mesh Kit, instalar o Cardputer OS com a app Meshtastic integrada, configurar a regiao e compreender o percurso de uma mensagem.

![Cardputer ADV, CAP LoRa com antena e dois nos de uma malha](../../imagens/16-mesh-kit.svg)

*Figura 16: esquema conceptual, nao e uma fotografia nem uma montagem validada.*

## 1. O equipamento

O Cardputer Mesh Kit combina o Cardputer ADV com o CAP LoRa-1262. O ADV fornece o ESP32-S3, ecra, teclado, Wi-Fi e Bluetooth Low Energy (BLE). O CAP acrescenta um transceptor SX1262 e um recetor de navegacao GNSS. O LoRa nao esta integrado no ADV sem o CAP.

O GNSS pode fornecer localizacao quando tem sinal e esta configurado. A nossa app nao apresenta atualmente um mapa nem uma pagina de localizacao; a existencia do recetor nao garante posicao valida nem que a mesma esteja a ser partilhada. Verifique as opcoes de privacidade antes de divulgar a localizacao.

A fonte para as caracteristicas do kit e a [documentacao oficial Meshtastic do Cardputer](https://meshtastic.org/docs/hardware/devices/m5stack/cardputer/). As instrucoes de montagem e seguranca estao tambem no [guia da M5Stack](https://docs.m5stack.com/en/guide/cardputer_mesh_kit/meshtastic).

**Antena:** coloque a antena adequada no CAP antes de o alimentar. Desligue a alimentacao antes de montar ou retirar o modulo. A M5Stack recomenda retirar o CAP durante a gravacao do firmware; volte a monta-lo com a antena instalada antes de ligar o aparelho.

## 2. Que firmware estamos a instalar?

O **Cardputer OS deste projeto** inclui a sua propria app Meshtastic no launcher. Instala-se o firmware completo, nao um pacote de app independente. O projeto nao implementa um instalador de apps externas.

A variante `cardputer-os` nao inclui Meshtastic nem suporte de malha LoRa. Para este capitulo, escolha a versao completa `cardputer-adv`.

O Mesh Kit pode ser fornecido com firmware Meshtastic. Instalar o nosso OS **substitui o firmware existente**; nao instala o launcher por cima dele. Faca uma copia de seguranca do que for importante e confirme que sabe como recuperar o firmware anterior. O firmware oficial e o nosso OS tem interfaces e funcionalidades diferentes.

A nossa app mostra estado do radio, nos conhecidos e a ultima mensagem, e permite compor uma mensagem de difusao no canal primario. Nao reproduz todas as paginas do Meshtastic oficial, nao seleciona destinatarios individuais e nao oferece mapa GNSS. O core integrado e baseado na versao upstream `v2.7.26`; a interface e uma adaptacao deste projeto.

## 3. Compilar e instalar o OS

Consulte a disponibilidade da imagem experimental no [instalador online](https://livro.sabemos.app/flash/); o projeto ainda nao foi testado em hardware fisico. Para compilar a sua propria imagem, siga os passos seguintes.

No computador, abra o projeto no VS Code com PlatformIO e compile o ambiente do ADV:

```powershell
platformio run -e cardputer-adv
```

Confirme que a compilacao terminou com sucesso. **Se falhar, pare:** um binario antigo pode continuar na pasta de build e nao inclui necessariamente as alteracoes atuais.

Depois de uma compilacao bem-sucedida, prepare a imagem e inicie o instalador local:

```powershell
.\scripts\Prepare-WebFlash.ps1
node .\web\serve.mjs
```

O primeiro comando junta os segmentos da ultima compilacao; nao compila nem garante que um ficheiro antigo corresponda ao codigo atual. O segundo serve a pagina em `http://localhost:8090`. No Chrome de computador, abra esse endereco. A pagina usa Web Serial e precisa de Internet para carregar a biblioteca do instalador.

Com o ADV desligado e o CAP retirado, mantenha G0 premido enquanto liga o cabo USB-C de dados e solte-o apos a ligacao. Feche os monitores serie. Na pagina, leia e aceite o aviso, selecione **Conectar por USB**, escolha a porta correta e confirme **Install**. Nao desligue o cabo durante a gravacao.

O processo substitui o firmware existente; a opcao de apagar o dispositivo tambem remove dados da flash interna. Nao formata o microSD. O manifesto verifica a familia ESP32-S3, mas nao distingue todos os modelos: selecione apenas o Cardputer ADV correto.

Quando terminar, desligue a alimentacao e o cabo, instale a antena no CAP e monte o CAP. So depois ligue o ADV. O [capitulo 11](../11-flash-testes/README.md) explica os detalhes, os offsets e a recuperacao de erros da gravacao.

## 4. Configurar a malha

1. No launcher, prima `6` para abrir **Meshtastic**.
2. Instale a [app mobile oficial Meshtastic](https://meshtastic.org/downloads/) e ligue-a ao seu dispositivo por BLE, seguindo as instrucoes da app.
3. Configure explicitamente a regiao LoRa adequada ao local, ao hardware e a legislacao. O OS nao escolhe uma regiao automaticamente.
4. Verifique no ecra se a regiao esta definida e se o radio e TX aparecem disponiveis antes de tentar enviar.
5. Para comunicar com outro no autorizado, confira regiao, parametros de modem, canal e chave compativeis nos dispositivos.

A documentacao [oficial de configuracao LoRa](https://meshtastic.org/docs/configuration/radio/lora/) explica as opcoes. Nao copie uma regiao, frequencia ou potencia de um exemplo sem confirmar a adequacao. Respeite os limites locais e evite transmissoes desnecessarias.

O BLE serve para a app mobile configurar o equipamento; as mensagens da malha usam o radio LoRa. Abrir uma ligacao Wi-Fi na app Sabemos desativa BLE ate reiniciar o Cardputer. Se o Wi-Fi Meshtastic estiver ativo na configuracao, desative-o antes de usar Sabemos. Nao confunda Wi-Fi, BLE e LoRa.

## 5. Usar a app de malha

| Tecla | Acao |
| --- | --- |
| `6` no menu | Abrir Meshtastic |
| W / S | Percorrer os nos conhecidos |
| T | Escrever uma mensagem de difusao no canal primario |
| Backspace na edicao | Apagar o ultimo caracter |
| Enter na edicao | Abrir a confirmacao |
| Y / N na confirmacao | Colocar na fila / voltar a editar |
| Fn + Backspace | Cancelar a edicao ou regressar ao menu |
| Backspace na vista principal | Voltar ao launcher |

A mensagem tem ate 80 caracteres ASCII. O ecra mostra apenas a ultima mensagem recebida e abrevia o texto apresentado. A confirmacao e obrigatoria, mas **colocar na fila nao comprova entrega**. Um envio falha se a regiao estiver por definir, o radio indisponivel ou TX desativada; o erro e apresentado no ecra.

```mermaid
flowchart LR
    Teclado[Teclado] --> App[App Meshtastic no OS]
    App --> Confirmar[Confirmar mensagem]
    Confirmar --> Verificar[Verificar regiao radio e TX]
    Verificar --> Core[Core Meshtastic]
    Core --> CAP[CAP SX1262 com antena]
    CAP --> Malha[Outro no compativel]
    Mobile[App mobile] -->|BLE configuracao| Core
```

Os nos precisam de configuracao compativel. Uma malha nao garante entrega, privacidade ou autenticacao em todas as configuracoes. Nao publique chaves, credenciais, mensagens sensiveis ou a localizacao de terceiros.

## 6. Como o codigo se liga

O [controlador do OS](../../../CardputerOS/CardputerOS.cpp) encaminha as teclas e chama `MeshtasticApp::update()` no ciclo principal, mantendo `M5Cardputer.update()` ativo. [Launcher.cpp](../../../CardputerOS/Launcher.cpp) desenha o cartao, [MeshUi.cpp](../../../CardputerOS/MeshUi.cpp) trata a vista e [MeshtasticApp.h](../../../CardputerOS/MeshtasticApp.h) separa-a do [adaptador ao core](../../../CardputerOS/MeshtasticApp.cpp).

Antes de enviar, o adaptador verifica a regiao, o radio, TX e o conteudo da mensagem. A confirmacao nao contorna essas verificacoes. O core e a variante do ADV inicializam o CAP e o respetivo expansor; nao e necessario inventar pinos ou inicializar o radio uma segunda vez. O codigo upstream esta sujeito a [GPL-3.0](../../../LICENSE).

## 7. Validacao e exercicios

Os testes no computador simulam partes do firmware, mas nao validam antena, RF, BLE ou GNSS. Esta integracao ainda requer teste no Cardputer ADV com CAP real.

1. Sem transmitir, confirme o acesso ao launcher e a mensagem de estado sem regiao configurada.
2. Com antena e CAP corretamente montados, confirme a configuracao por BLE e o estado do radio.
3. Teste rececao e, apenas apos configurar a regiao e confirmar as regras locais, uma mensagem curta entre dois nos autorizados.
4. Registe se a mensagem foi realmente recebida; nao confunda fila com entrega.
5. Compare a nossa app com o firmware oficial e identifique uma funcionalidade que ainda nao existe no OS.

Nao altere nem formate o microSD para testar a malha.

[Anterior](../15-microsd-definicoes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../17-instalar-apps-microsd/README.md) | [Inicio](../01-conhecer-cardputer/README.md)
