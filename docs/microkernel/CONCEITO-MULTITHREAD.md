Written for: quem implementa o Sabemos OS (firmware do Cardputer ADV) e precisa de decidir como as apps correm em paralelo.

# Conceito de multithread para o Sabemos OS

Estado: **fases 0 e 1 implementadas e validadas; fase 2 por começar.** Ver a secção 9 para o que está feito, com a evidência de cada item. Atualizado após validação contra o código e os testes.

## 1. Objetivo

Cada app passa a correr com isolamento: estado, memória e falhas separados das outras. Em concreto:

- uma app que bloqueia (rede lenta, cálculo longo, leitura de SD) não congela o ecrã nem o teclado;
- uma app que falha não derruba o resto do sistema;
- a memória de cada processo é contada e libertada quando a app fecha (ver `docs/microkernel/PLANO.md`).

## 2. Estado atual (factos verificados no código)

- O ciclo principal (`loop()`) continua a ser a tarefa de UI. Desenha o ecrã, lê o teclado, despacha as teclas para a app ativa e atualiza o Wi-Fi.
- O ecrã (`M5.Display`) só é usado pela tarefa de UI.
- Tarefas FreeRTOS criadas por `xTaskCreate` em 6 ficheiros de `CardputerOS/`: `BleScanner`, `Market`, `NetService`, `Pesquisa`, `Sabemos`, `Tempo`. Pilhas de 4 KB a 12 KB. `WifiCsi` não cria tarefa.
- `NetService.cpp` é o único que usa filas (pedido e resposta) entre a app e uma tarefa de serviço. É o padrão a generalizar na fase 2.
- O micro-kernel (`CardputerOS/MicroKernel.h`) tem processos por ecrã (`processForScreen`, `CardputerOS.cpp:94`), incluindo `ham_loc` e `ham_calc`. Conta só alocações explícitas: a interceção global de `malloc` está desligada no ambiente `cardputer-adv-debug` (`platformio.ini`), por causa de um pânico. Por isso `@@PROC` mostra `bytes=0` para todos os processos. O plano do micro-kernel diz que a fase 2 está validada; isto não bate com a configuração e continua por reconciliar.
- Memória estática no último build: 213 044 de 327 680 bytes (65,0 %). Pilhas e filas vêm do heap, não da RAM estática, por isso precisam de medição própria (`@@MEM`).
- Barramento I2C (teclado TCA8418, IMU BMI270, gestão de energia): desde a fase 1 todo o acesso fora do ciclo principal usa `AppTask::BusGuard` (ver secção 9).

## 3. Princípios

1. **Uma tarefa dona do hardware de ecrã e teclado.** Só a tarefa de UI (o atual `loop()`) desenha e lê teclas. Nenhuma outra tarefa chama `M5.Display`.
2. **Comunicação só por filas.** Mensagens de tamanho fixo, copiadas por valor. Nenhuma tarefa lê estado mutável de outra.
3. **Hardware partilhado por um serviço.** O barramento SPI e a SD têm um único dono (tarefa de serviço ou mutex), nunca acesso direto a partir de apps.
4. **Uma tarefa por app ativa, não por ecrã existente.** Menus e definições são só UI e não precisam de tarefa. Só as apps com trabalho contínuo ou bloqueante ganham tarefa.
5. **Cada tarefa tem orçamento.** Pilha, memória de heap e tempo de CPU declarados. Sem orçamento, não arranca.
6. **Falha isolada.** Uma tarefa que trava ou excede o orçamento é terminada e a UI mostra uma mensagem. O sistema continua.

## 4. Modelo de tarefas

| Tarefa | Núcleo | Prioridade | Função | Estado |
|---|---|---|---|---|
| `ui` | 1 (atual `loop()`) | 3 | Ecrã, teclado, roteamento de ecrãs, despacho de mensagens | existe |
| `svc-net` | 0 | 2 | Pedidos HTTPS e Wi-Fi (evolui de `NetService`) | por fazer (fase 2) |
| `svc-sd` | 0 | 2 | Único dono do acesso à SD | por fazer (fase 2) |
| `svc-gps` | 0 | 2 | Leitura UART do GPS (entrega frases NMEA) | só no caminho sem Meshtastic |
| `svc-radio` | 0 | 2 | CC1101 (SubGHz) e captura OOK | por fazer (fase 4) |
| `svc-ble` | 0 | 2 | BLE (já tem tarefa de inicialização) | por fazer (fase 4) |
| `svc-audio` | 0 | 2 | Speaker, sons Meshtastic e fala (`Speech`) | por fazer (fase 2) |
| `app-<nome>` | 0 | 1 | Apps com trabalho contínuo ou bloqueante | ver secção 9 |

Notas:
- Localizador e Calculadora RF correm numa tarefa própria (`ham-loc`, `ham-calc`), apesar de o cálculo ser curto. Foi a decisão de piloto: o isolamento vale também para apps simples, e o custo de RAM foi medido.
- Os núcleos seguem a convenção do ESP32-S3: a UI e o Wi-Fi têm tratamento próprio do stack. Confirmar antes de fixar núcleos (decisão 2).

## 5. Mensagens

Filas por app ativa, com tamanho fixo (`AppTask::Mailbox`, 8 mensagens):

- **Comandos** (UI → app): `Message { kind, arg, value }`, por exemplo limpar contagens, repor pico, nova leitura.
- **Estado** (app → UI): publicado com `AppTask::SharedValue<T>` (cópia por valor, secção crítica no aparelho). A UI lê a cópia no seu ciclo e desenha.
- **Pedido com resposta** (UI → app): `AppTask::Runner` envia a mensagem e espera o ack `0xAC` com timeout. Usado pelas apps de cálculo.
- **Desenho** (app → UI): a app não desenha. Ainda não usado; previsto para as apps com ecrã mais complexo.
- **Resultados de serviço** (serviço → app): por fazer (fase 2), com identificador de pedido.

Regras: mensagens copiadas por valor; buffers grandes (imagens, feeds) passam por um pool de blocos com dono explícito, nunca por ponteiro partilhado sem dono.

## 6. Ciclo de vida

- **Abrir:** `open(screen)` arranca a tarefa da app (`start`), com pilha de 4 KB, e regista o processo no micro-kernel.
- **Em uso:** a UI envia comandos e lê o último estado publicado. Os ecrãs redesenham no seu próprio ritmo (100 a 200 ms).
- **Fechar:** `close()` pede paragem (`stop(300)`) e espera no máximo 300 ms. Se não terminar, a UI mostra um aviso e não mata a tarefa (a morte forçada fica para a fase 2).
- **Falha:** por implementar. Hoje uma tarefa presa só se nota no ecrã (sem dados) e no log (`CPOS_LOGW`).

## 7. Memória e orçamentos

Valores medidos no aparelho com `@@MEM` (sessão com mirror ativo):

| Item | Orçamento inicial | Medido |
|---|---|---|
| Pilha de `ui` | a medir | não medido |
| Pilha de serviços | 4 KB a 8 KB cada | não aplicado (fase 2) |
| Pilha de apps | 4 KB a 12 KB | 4 KB por app (`nivel-imu`, `ultrassom`, `ham-loc`, `ham-calc`, `snd-mic`, `gps-uart`); 3 KB `bateria` |
| Filas | 8 mensagens por fila | 2 filas por tarefa, sem medição própria |
| Mínimo livre de heap | 40 KB, com alarme no log se descer | ver secção 10 |

Regra: no máximo 1 app com tarefa própria em simultâneo, mais os serviços que estiverem ativos. Na prática, as apps de sensores fecham a tarefa ao sair; a tarefa da bateria fica ativa depois de aberta, por decisão (histórico de 1 hora).

## 8. Riscos

- **Desenho fora da UI:** qualquer chamada direta ao ecrã a partir de uma app quebra a imagem. Mitigação: revisão de código e um teste que falha se `M5.Display` for chamado fora da UI (em modo de depuração). Ainda não existe o teste.
- **Barramento SPI partilhado:** o SD tem o seu próprio `SPIClass(FSPI)` nos pinos 40/39/14, que são os mesmos do rádio LoRa do CAP. Verificado no aparelho em 2026: com o CAP ligado, o chip LoRa respondia no MISO e corrompia a montagem do SD. Correção aplicada no arranque (CS do LoRa, GPIO 5, em alto antes da montagem): MISO passou de 48 para 128 de 128 bits e o cartão monta. **Continua em aberto:** o SD não toma o `spiLock` do core, por isso um acesso do SD durante uma transação do rádio em execução pode voltar a falhar. Só o mutex (fase 2) resolve isto de forma geral.
- **Barramento I2C:** o mutex `BusGuard` cobre o teclado, o IMU, a bateria e o GPS no ciclo principal. Não foi testado sob carga.
- **Interceção de `malloc`:** desligada. Sem ela, o `@@PROC` não mede memória por processo. Ver decisão 1.
- **RAM:** cada tarefa e fila consome heap. Medir antes de cada fase; parar se o mínimo livre cair abaixo do orçamento.
- **Emulador:** o emulador é um processo Windows. Para testar a lógica de tarefas usa threads e mutex do host (`CPOS_HOST_BUILD`). Os testes de desenho e de hardware continuam no aparelho.

## 9. Fases e estado

0. **Infraestrutura — feita.** `CardputerOS/AppTask.h`: `Task`, `Mailbox`, `SharedValue`, `Runner`, `BusMutex` e `BusGuard`. Testes no host: `tests/host/app_task_test.cpp` (3 blocos), `tests/host/ham_task_test.cpp` (4 linhas `ok`), `tests/host/sensor_apps_test.cpp` e `tests/host/gps_nmea_test.cpp`. Todos passam.
1. **Piloto — feito (validado no aparelho).**
   - Localizador e Calculadora RF em tarefas próprias. Validado: Localizador IM98→IM58 696 km, rumo 272° W; Calculadora 145000 kHz → 0,98/0,49/0,93 m; 100 mW → 20,0 dBm.
   - Som (microfone) em tarefa própria `snd-mic`. Validado: -47 a -42 dBFS em direto, pico e histórico a atualizar.
   - Nível (`nivel-imu`), Bateria (`bateria`, arranca na primeira abertura) e Ultrassom (`ultrassom`) em tarefas próprias. Validado no aparelho: inclinação ao vivo, 100 % e 4274 mV, contagem de leituras. **Ultrassom não validado com sensor**: o Grove não estava ligado ao G2.
   - Barramento I2C com `BusGuard` no ciclo principal, no `Sensors` e na bateria do Meshtastic.
   - GPS (`gps-uart`): tarefa só no caminho sem Meshtastic (`CARDPUTER_OS_NO_MESH`). No aparelho, que corre com Meshtastic, a app GPS lê a posição do core e a tarefa não é usada. Validado no emulador e no teste de host (frases NMEA com e sem fix). Não validado com um CAP em movimento ao ar livre.
2. **Serviços — por começar.** `svc-sd`, `svc-audio` e `svc-net` (evoluindo de `NetService`). O `svc-sd` é o que resolve a partilha do SPI com o rádio (secção 8).
3. **Apps com rede — por começar.** Sabemos, Mercado, Tempo, Pesquisa, sobre `svc-net`.
4. **Apps com hardware — por começar.** SubGHz, BLE, CSI. Cada uma só depois do serviço correspondente validado.
5. **Apps só de UI — sem trabalho.** Menus, definições e ecrãs simples continuam na tarefa `ui`.

Fora do plano, feito nesta fase: página **Pacotes** na app Meshtastic (`MeshUi.cpp`, `MeshtasticApp.cpp`). Um módulo do core regista os últimos 12 pacotes LoRa, de qualquer porto. Validado no aparelho: a página abre e mostra "Ainda sem pacotes LoRa." (sem outros nós à vista). Por validar: a receção de pacotes reais.

Em cada fase: compilar, gravar só a app em 0x20000, testar no aparelho e registar o resultado aqui. Não avançar sem o teste da fase anterior.

## 10. Critérios de aceitação (medidos)

- **Teclado responde em menos de 100 ms enquanto uma app faz um pedido HTTPS lento:** não testado. Depende da fase 2 (`svc-net`).
- **30 minutos de uso contínuo alternando apps, sem pânico nem reinício:** não testado.
- **Mínimo de heap livre acima de 40 KB:** **não cumprido.** Medido `minimo=27400` (`@@MEM`) depois de uma sessão com Nível, Bateria e Ultrassom; o arranque com mirror dá `minimo=36384`. Causa provável: o mirror (~32 KB) e as pilhas das tarefas. Por resolver.
- **`@@PROC` mostra uma linha por app e serviço, com bytes, pico e orçamento:** **parcial.** Uma linha por processo sim; bytes, pico e orçamento a zero, porque a interceção de `malloc` está desligada (decisão 1).

## 11. Decisões em aberto

1. **Interceção de `malloc`:** o plano diz validada, o `platformio.ini` tem-na desligada. Decidir se se reativa (com o risco do pânico por `free` de ponteiros fora do kernel) ou se a contagem por processo fica só para alocações explícitas.
2. **Distribuição de núcleos no ESP32-S3 com o Wi-Fi ativo:** por confirmar.
3. **Aprovação das fases 0 e 1:** dada na prática pelo pedido de avançar com as apps; registar como aprovadas.
4. **Camada de threads no emulador:** feita para a lógica de tarefas (`CPOS_HOST_BUILD`). Os testes de fila correm no host, não no emulador de ecrã.
5. **Mutex do SPI para o SD:** a fase 2 deve incluir o `spiLock` do core em todas as operações do SD, ou um serviço único do SD. Escolher antes de começar.
