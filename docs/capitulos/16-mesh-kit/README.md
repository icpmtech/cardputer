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

**Antena:** coloque a antena adequada no CAP antes de o alimentar. Desligue a alimentacao antes de montar ou retirar o modulo. A M5Stack recomenda retirar o CAP durante a gravacao do firmware; volte a monta-lo com a antena instalada antes de ligar o aparelho.

## 2. Que firmware estamos a instalar?

O **Cardputer OS deste projeto** inclui a sua propria app Meshtastic no launcher. Instala-se o firmware completo, nao um pacote de app independente. O projeto nao implementa um instalador de apps externas.

A variante `cardputer-os` nao inclui Meshtastic nem suporte de malha LoRa. Para este capitulo, escolha a versao completa `cardputer-adv`.

O Mesh Kit pode ser fornecido com firmware Meshtastic. Instalar o nosso OS **substitui o firmware existente**; nao instala o launcher por cima dele. Faca uma copia de seguranca do que for importante e confirme que sabe como recuperar o firmware anterior. O firmware oficial e o nosso OS tem interfaces e funcionalidades diferentes.

A nossa app mostra estado do radio, nos conhecidos e a ultima mensagem, e permite compor uma mensagem de difusao no canal primario. Nao reproduz todas as paginas do Meshtastic oficial, nao seleciona destinatarios individuais e nao oferece mapa GNSS. O core integrado e baseado na versao upstream `v2.7.26`; a interface e uma adaptacao deste projeto.

## 3. Compilar e instalar o OS

Consulte a disponibilidade da imagem experimental no [instalador online](https://livro.sabemos.app/flash/); o projeto ainda nao foi testado em hardware fisico. Para compilar a sua propria imagem, siga os passos seguintes.

No computador, abra o projeto no VS Code com PlatformIO e compile o ambiente do ADV. No Windows use o script do projeto:

```powershell
.\scripts\Build-CardputerAdv.ps1
```

Em Linux ou macOS basta `platformio run -e cardputer-adv`. No Windows esse comando falha com `CreateProcess: No such file or directory`: a framework ESP32 traz cerca de 210 pastas de include e, com a pasta do PlatformIO dentro do perfil do utilizador, a linha que o `g++` passa ao compilador interno (`cc1plus`) passa dos 32 767 caracteres que o Windows aceita. O script cria por momentos um atalho curto (junction) para os pacotes e compila atraves dele. A primeira compilacao demora 10 a 15 minutos.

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
| `6` no menu | Abrir Meshtastic (`7` microSD, `8` Definicoes nesta variante) |
| Setas `;` / `.` | Percorrer os nos conhecidos |
| T | Escrever uma mensagem de difusao no canal primario |
| R | Redesenhar o estado |
| Backspace na edicao | Apagar o ultimo caracter |
| Enter na edicao | Abrir a confirmacao |
| Y / N na confirmacao | Colocar na fila / voltar a editar |
| Fn + Backspace | Cancelar a edicao ou regressar ao menu |
| Backspace na vista principal | Voltar ao launcher |

A mensagem tem ate 80 caracteres ASCII. O ecra mostra apenas a ultima mensagem recebida e abrevia o texto apresentado. A confirmacao e obrigatoria, mas **colocar na fila nao comprova entrega**. Um envio falha se a regiao estiver por definir, o radio indisponivel ou TX desativada; o erro e apresentado no ecra durante 3 segundos. Enquanto o aviso esta visivel, a lista mostra 2 nos em vez de 3, para o texto nao se sobrepor; o no selecionado continua sempre visivel. O primeiro no da lista e o proprio Cardputer.

![Meshtastic sem regiao definida](../../imagens/ecras/mesh-sem-regiao.png)

*Figura 16.2: estado de fabrica. Sem regiao, a app pede para a definir por BLE e recusa enviar.*

![Meshtastic com regiao, nos e uma mensagem](../../imagens/ecras/mesh-pronto.png)

*Figura 16.3: regiao EU_868, radio pronto, ultima mensagem recebida e nos conhecidos com o SNR.*

![Escrever uma mensagem](../../imagens/ecras/mesh-escrever.png)

*Figura 16.4: T abre a edicao; o contador mostra os 80 caracteres possiveis.*

![Confirmar o envio](../../imagens/ecras/mesh-confirmar.png)

*Figura 16.5: Y coloca na fila, N volta a edicao.*

![Mensagem colocada na fila](../../imagens/ecras/mesh-fila.png)

*Figura 16.6: o aviso confirma a fila, nao a entrega. A lista encolhe para 2 nos enquanto o aviso esta visivel.*

![CAP LoRa indisponivel](../../imagens/ecras/mesh-sem-cap.png)

*Figura 16.7: regiao definida mas o radio nao respondeu: confira o CAP e a antena.*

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

## 6. Testar sem aparelho: o emulador Mesh Kit

O emulador do capitulo 20 tem agora duas variantes do firmware. Na pagina, em **Firmware simulado e skin**, escolha **Completo cardputer-adv (Meshtastic)**. O servidor reinicia o motor com essa variante: o launcher passa a ter Meshtastic na tecla `6`, como no aparelho.

A app e o `MeshUi.cpp` real. So o core Meshtastic e simulado ([MeshtasticSim.cpp](../../../tests/host/emulator_fakes/MeshtasticSim.cpp)), com as mesmas verificacoes e as mesmas mensagens de erro do adaptador verdadeiro. O painel **Malha simulada** muda o estado:

| Botao | Comando | Simula |
| --- | --- | --- |
| Sem regiao | `MESH noregion` | Estado de fabrica: regiao por definir |
| Regiao + radio | `MESH ready` | EU_868, radio pronto, TX ativa, 3 nos |
| Sem CAP | `MESH nocap` | Regiao definida mas o radio nao responde |
| TX desligada | `MESH txoff` | Radio pronto com a transmissao desativada |
| Receber mensagem | `MESH msg` | Chega uma mensagem de outro no |
| Novo no | `MESH node` | Aparece mais um no (ate 8) |
| Wi-Fi Meshtastic | `MESH wifi` | Wi-Fi do Meshtastic ativo: Sabemos recusa ligar |
| Core parado | `MESH down` | O core nao arrancou |

Por baixo dos botoes, a pagina mostra a fila de envio simulada: quantas mensagens a app colocou na fila e a ultima. Nada e transmitido.

Para compilar e testar a variante:

```powershell
.\tests\host\Build-Emulator.ps1 -Variant mesh
node .\tests\host\emulator_mesh_test.js
node .\tools\emulador\server.js
```

O teste `emulator_mesh_test.js` tambem corre em `tests\host\run.ps1` e percorre o envio recusado sem regiao, os nos, a mensagem recebida, a fila e o estado sem CAP.

**Skins.** O seletor **Skin** muda o aspeto do aparelho: ADV branco, ADV grafite ou Mesh Kit, com o CAP LoRa-1262 e a antena desenhados por cima. Escolher a variante Meshtastic seleciona a skin Mesh Kit; voltar a Lite repoe o ADV. A skin e so visual e fica guardada no browser.

![Skin Cardputer ADV branco](../../imagens/ecras/skin-adv.png)

*Figura 16.8: skin ADV branco, a usada com o firmware Lite.*

![Skin Cardputer ADV grafite](../../imagens/ecras/skin-grafite.png)

*Figura 16.9: skin grafite, mais confortavel em salas escuras.*

![Skin Mesh Kit com CAP LoRa e antena](../../imagens/ecras/skin-meshkit.png)

*Figura 16.10: skin Mesh Kit, com o launcher do firmware completo (Meshtastic na tecla 6). Desenho esquematico, nao e uma fotografia.*

## 7. Espelho do aparelho real com Meshtastic

O ambiente `cardputer-adv-debug` e o firmware completo com o espelho de depuracao do capitulo 20. Serve para ver o ecra da app Meshtastic no PC e enviar teclas a partir do browser:

```powershell
.\scripts\Build-CardputerAdv.ps1 -Environment cardputer-adv-debug -UploadPort COM7
```

O core Meshtastic tem uma consola serie que le a mesma porta USB para receber a configuracao por cabo. Nesta variante essa consola so escreve registos e deixa de ler a entrada; os comandos `@@` e as teclas remotas ficam para o espelho. Por isso a app mobile por cabo USB nao funciona nesta variante: use BLE. Os registos do Meshtastic aparecem no painel do aparelho, misturados com os do OS.

## 8. Como o codigo se liga

O [controlador do OS](../../../CardputerOS/CardputerOS.cpp) encaminha as teclas e chama `MeshtasticApp::update()` no ciclo principal, mantendo `M5Cardputer.update()` ativo. [Launcher.cpp](../../../CardputerOS/Launcher.cpp) desenha o cartao, [MeshUi.cpp](../../../CardputerOS/MeshUi.cpp) trata a vista e [MeshtasticApp.h](../../../CardputerOS/MeshtasticApp.h) separa-a do [adaptador ao core](../../../CardputerOS/MeshtasticApp.cpp).

Antes de enviar, o adaptador verifica a regiao, o radio, TX e o conteudo da mensagem. A confirmacao nao contorna essas verificacoes. O core e a variante do ADV inicializam o CAP e o respetivo expansor; nao e necessario inventar pinos ou inicializar o radio uma segunda vez. O codigo upstream esta sujeito a [GPL-3.0](../../../LICENSE).

## 9. Validacao e exercicios

Os testes no computador simulam partes do firmware, mas nao validam antena, RF, BLE ou GNSS. Esta integracao ainda requer teste no Cardputer ADV com CAP real.

1. Sem transmitir, confirme o acesso ao launcher e a mensagem de estado sem regiao configurada.
2. Com antena e CAP corretamente montados, confirme a configuracao por BLE e o estado do radio.
3. Teste rececao e, apenas apos configurar a regiao e confirmar as regras locais, uma mensagem curta entre dois nos autorizados.
4. Registe se a mensagem foi realmente recebida; nao confunda fila com entrega.
5. Compare a nossa app com o firmware oficial e identifique uma funcionalidade que ainda nao existe no OS.

Nao altere nem formate o microSD para testar a malha.

[Anterior](../15-microsd-definicoes/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../17-instalar-apps-microsd/README.md) | [Inicio](../01-conhecer-cardputer/README.md)
