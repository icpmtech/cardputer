Written for: quem implementa o micro-kernel e a gestao de memoria do Sabemos OS.

# Plano do micro-kernel: pontos a realizar

Estado a 18 dez 2026. Marcar com [x] quando validado no aparelho (nao so compilado).

## Fase 1: contabilidade e orcamento

- [x] Modulo `MicroKernel` (cabecalho de 8 bytes com dono e tamanho, pico, orcamento).
- [x] Comando `@@PROC` no espelho de depuracao.
- [x] Corpo do feed da Sabemos alocado pelo kernel, com orcamento de 40 KB.
- [x] Build compilada sem erros (18 dez 2026, 1138 ficheiros, imagem 8e63d71).
- [x] Gravar a build em 0x10000 (verificado por hash) e arranque limpo sem panico.
- [ ] Confirmar `@@PROC` no aparelho (falta rota `proc` no simulador; a app Processos mostra os mesmos dados).
- [x] App Processos (tecla `k`) validada no ecra: heap, maior bloco, Wi-Fi e uma linha por processo.
- [x] Tecla Backspace na app Processos volta ao menu (corrigido no despacho de teclas, 18 dez 2026).
- [x] Libertacao automatica do Wi-Fi 3 s depois de sair da Sabemos (registo: 00:45:07).
- [ ] `W` com o Wi-Fi ligado: nao e necessario para a app Processos (o gestor ja liberta sozinho); validar so se o `W` for mantido.
- [ ] Pico da Sabemos visivel na app Processos apos o feed (confirmar no ecra do aparelho).

## Fase 1b: medicao da build de producao

- [x] Acrescentar uma linha de memoria (heap livre, maior bloco, minimo) ao registo (funcao `logMemory`, validada na build de depuracao: `mem: abrir Sabemos: heap 31 KB, maior 12 KB, minimo 26 KB`).
- [x] Confirmar que essa linha chega ao PC (validado pela ponte, na build de depuracao).
- [ ] Gravar a build de producao (decisao do utilizador: tira o espelho ate voltar a gravar a de depuracao).
- [ ] Medir Menu, Sabemos e Tempo e registar os valores aqui.

## Fase 2: interceção global da alocacao (todas as apps) — VALIDADA pelo utilizador

- [x] Ligar `malloc`, `calloc`, `realloc` e `free` ao kernel com `--wrap` do linker (ELF confirmado: `__wrap_malloc`).
- [x] Atribuir cada bloco a app ativa (definida em `setScreen`). Validado: a app Processos mostra `os` com 12 318 B em uso.
- [ ] Manter as alocacoes internas do ESP-IDF e `heap_caps` fora da contabilidade.
- [x] Flag `CARDPUTER_MK_INTERCEPT` (so no ambiente de depuracao; desligar = remover a flag e os `--wrap`).
- [x] Arranque limpo com a interceção (sem panico). Heap no arranque: 137 KB (era 143 KB: custo do cabecalho de 8 bytes por bloco).
- [x] Validar a Sabemos com feed (validado pelo utilizador, 18 dez 2026; build do ambiente cardputer-adv-intercept com `_malloc_r` etc.).
- [ ] Medir o custo de desempenho (ciclo principal) com e sem a interceção.

### Fase 2: revertida (18 dez 2026)

A interceção do heap provocou pânico (`multi_heap_free: head != NULL`) quando a Sabemos abria: 
`free` recebeu ponteiros de rotinas internas (newlib/ESP-IDF) que não passam pelo `malloc` interceptado, e o 
teste de cabeçalho (magic 0xA5 + dono) deu falso positivo. Flag e `--wrap` removidos do ambiente de depuração.
Para retomar, é preciso interceptar também `_malloc_r`/`_free_r`/`_realloc_r`/`_calloc_r` ou usar um registo
de blocos (tabela) em vez de cabeçalho. Ver nota do plano.

## Fase 3: servicos independentes

- [ ] Wi-Fi, HTTP e SD como tarefas FreeRTOS proprias, com filas de mensagens para as apps.
- [ ] Cada servico com orcamento proprio no kernel.
- [ ] Sabemos e Tempo passam a pedir dados ao servico HTTP, em vez de o executarem.

## Fase 4: libertacao automatica

- [ ] Ao terminar uma app, o kernel liberta os blocos que lhe pertencem.
- [ ] A app Processos permite parar uma app e libertar a sua memoria sem reiniciar.
- [ ] Validar: abrir e fechar a Sabemos 20 vezes sem subida de memoria.

## Infraestrutura do proxy (validada)

- [x] Proxy LAN e tunel `cardputer-proxy` em `calatolo.sabemos.app` (so `/sabemos/feed` e `/tempo/`).
- [x] Aparelho usa o endereco publico em HTTP (porta 80, sem redirecionamento): Sabemos recebeu 200 com 15,7 KB.
- [x] Arranque automatico no logon (pasta Iniciar, `cardputer-proxy.bat`).
- [ ] Validar Tempo, Mercado e Pesquisa no aparelho com o endereco publico.

## Fora do ambito destes pontos (decisoes do utilizador)

- [ ] Apps como modulos independentes (OTA_1): depende da decisao sobre particoes.
- [ ] Restaurar o NVS e o LittleFS a partir do backup de 20:57 (so com autorizacao explicita).
