#pragma once

// Espelho de depuracao do Cardputer OS (so na variante cardputer-os-debug,
// com CARDPUTER_DEBUG_MIRROR). Mantem uma copia em RAM de tudo o que e
// desenhado no ecra (o LCD do Cardputer nao permite ler pixeis de volta) e
// fala com tools/emulador pela porta serie USB:
//
// Aparelho -> PC (linhas comecadas por "@@"; o resto e registo normal):
//   @@BOOT {json}        motivo do ultimo reinicio, ecra antes do reinicio
//   @@INFO {json}        resposta a @@HELLO (dimensoes, versao)
//   @@HB {json}          batimento a cada segundo: memoria, ciclo, ecra
//   @@EV <tipo> <dados>  eventos (mudanca de ecra, tecla, comando)
//   @@FB <seq> <w> <h> <linhas>   inicio de uma imagem (so linhas alteradas)
//   @@FR <seq> <y> <R|P> <base64> uma linha de pixeis RGB565 (R=RLE, P=bruto)
//   @@FE <seq>           fim da imagem
//
// PC -> aparelho:
//   @@HELLO | @@PING | @@BYE          abre, mantem e fecha a sessao
//   @@MIRROR 0|1 | @@FRAME            liga/desliga o espelho, pede imagem inteira
//   @@REBOOT                          reinicia o aparelho (ESP.restart)
//   @@KEY <c> | @@SPECIAL <nome>      teclas remotas (ENTER, DEL, TAB, FN_DEL,
//                                     UP, DOWN, LEFT, RIGHT)
//
// O envio de imagens e batimentos so acontece com uma sessao ativa (um
// comando nos ultimos 5 s), para a escrita na porta serie nunca atrasar a
// interface quando nenhum PC esta a ouvir.
#include <M5Cardputer.h>

// Marcas de progresso em memoria RTC (sobrevivem a reinicios, mas nao a um
// corte de energia): se o aparelho encravar sem saida serie, o PC le-as com
// "esptool read_mem" depois de o pôr no bootloader.
extern "C" {
extern volatile uint32_t cpos_stage;
extern volatile uint32_t cpos_loops;
extern volatile uint32_t cpos_mirror_stage;
}

namespace CardputerOS {
namespace DebugMirror {
void begin();
void pauseForWifi();
void pauseForBle();
void pauseForTempo();
void update();
void notifyKeys(const Keyboard_Class::KeysState& keys, bool pressed);
}
}
