#include "MeshUi.h"
#include "Navigation.h"
#include "Ui.h"
#include "MeshtasticApp.h"
#include <cstdio>

namespace CardputerOS {
namespace MeshUi {
using namespace Ui;
namespace {

constexpr size_t MESHTASTIC_TEXT_CAPACITY = 80;
enum class MeshtasticUiMode { Overview, Compose, Confirm };
MeshtasticUiMode meshtasticUiMode = MeshtasticUiMode::Overview;
char meshtasticText[MESHTASTIC_TEXT_CAPACITY + 1] = {};
size_t meshtasticTextLength = 0;
char meshtasticNotice[72] = {};
uint32_t meshtasticNoticeUntil = 0;
size_t meshtasticSelectedNode = 0;
uint32_t lastMeshtasticDraw = 0;
}
void drawMeshtastic() {
  if (meshtasticUiMode == MeshtasticUiMode::Compose) {
    frame("NOVA MENSAGEM", "ENTER confirmar  FN+BACKSPACE sair");
    auto& display = M5Cardputer.Display;
    display.setCursor(3, 26);
    display.print("Canal primario (0), difusao");
    display.setCursor(3, 44);
    display.print(meshtasticText);
    display.setCursor(3, 104);
    display.printf("%u/%u caracteres",
                   static_cast<unsigned>(meshtasticTextLength),
                   static_cast<unsigned>(MESHTASTIC_TEXT_CAPACITY));
    return;
  }
  if (meshtasticUiMode == MeshtasticUiMode::Confirm) {
    frame("CONFIRMAR ENVIO", "Y envia  N cancela");
    M5Cardputer.Display.setCursor(3, 28);
    M5Cardputer.Display.print(meshtasticText);
    return;
  }

  frame("MESHTASTIC", "setas nos T mensagem BACK menu");
  auto& display = M5Cardputer.Display;
  if (meshtasticNotice[0] &&
      static_cast<int32_t>(millis() - meshtasticNoticeUntil) >= 0) {
    meshtasticNotice[0] = '\0';
  }
  MeshtasticApp::Status status = {};
  if (!MeshtasticApp::getStatus(status)) {
    display.setCursor(3, 28);
    display.print("Core Meshtastic indisponivel.");
    display.setCursor(3, 44);
    display.print("Reinicie e verifique o CAP.");
    return;
  }
  if (status.nodeCount == 0) {
    meshtasticSelectedNode = 0;
  } else if (meshtasticSelectedNode >= status.nodeCount) {
    meshtasticSelectedNode = status.nodeCount - 1;
  }

  display.setCursor(3, 20);
  display.printf("Regiao: %s  BLE: %s%s", status.region,
                 status.bluetoothEnabled ? "ativo" : "inativo",
                 status.bluetoothRestartRequired ? " (reinicie)" : "");
  display.setCursor(3, 31);
  display.printf("Radio: %s  TX: %s  Nos: %u",
                 status.radioReady ? "pronto" : "indisponivel",
                 status.txEnabled ? "ativa" : "inativa",
                 static_cast<unsigned>(status.nodeCount));

  if (!status.regionSet) {
    display.setCursor(3, 44);
    display.print("Defina a regiao na app Meshtastic");
    display.setCursor(3, 54);
    display.print("por BLE antes de transmitir.");
    display.setCursor(3, 65);
    display.print("Instale a antena antes de ligar.");
  } else if (!status.radioReady) {
    display.setCursor(3, 44);
    display.print("CAP LoRa indisponivel; confira");
    display.setCursor(3, 54);
    display.print("a ligacao e a antena.");
  } else {
    MeshtasticApp::Message message = {};
    display.setCursor(3, 44);
    display.print("Ultima mensagem:");
    if (MeshtasticApp::getLatestMessage(message)) {
      display.setCursor(3, 54);
      display.printf("%s: %.34s", message.senderName, message.text);
    } else {
      display.setCursor(3, 54);
      display.print("Sem mensagens recebidas.");
    }

    display.setCursor(3, 68);
    display.print("Nos conhecidos:");
    // Com um aviso na linha 107 cabem so 2 nos sem se sobreporem.
    const size_t rows = meshtasticNotice[0] ? 2 : 3;
    const size_t first = meshtasticSelectedNode >= rows
                           ? meshtasticSelectedNode - (rows - 1)
                           : 0;
    for (size_t row = 0; row < rows && first + row < status.nodeCount; ++row) {
      MeshtasticApp::Node node = {};
      if (!MeshtasticApp::getNode(first + row, node)) continue;
      display.setCursor(3, 79 + static_cast<int>(row) * 10);
      display.printf("%c %-5s %4.1f dB",
                     first + row == meshtasticSelectedNode ? '>' : ' ',
                     node.shortName, node.snr);
    }
  }

  if (meshtasticNotice[0]) {
    display.setCursor(3, 107);
    display.print(meshtasticNotice);
  }
}

void handleMeshtasticKey(char key) {
  if (meshtasticUiMode == MeshtasticUiMode::Compose) {
    if (key >= 32 && key <= 126 &&
        meshtasticTextLength < MESHTASTIC_TEXT_CAPACITY) {
      meshtasticText[meshtasticTextLength++] = key;
      meshtasticText[meshtasticTextLength] = '\0';
      drawMeshtastic();
    }
    return;
  }

  if (key >= 'A' && key <= 'Z') key += 'a' - 'A';

  if (meshtasticUiMode == MeshtasticUiMode::Confirm) {
    if (key == 'n') {
      meshtasticUiMode = MeshtasticUiMode::Compose;
      drawMeshtastic();
    } else if (key == 'y') {
      char error[sizeof(meshtasticNotice)] = {};
      const bool queued =
        MeshtasticApp::sendBroadcast(meshtasticText, error, sizeof(error));
      std::snprintf(meshtasticNotice, sizeof(meshtasticNotice), "%s", error);
      if (queued) {
        meshtasticTextLength = 0;
        meshtasticText[0] = '\0';
      }
      meshtasticNoticeUntil = millis() + 3000;
      meshtasticUiMode = MeshtasticUiMode::Overview;
      drawMeshtastic();
    }
    return;
  }

  if (key == 't') {
    meshtasticTextLength = 0;
    meshtasticText[0] = '\0';
    meshtasticUiMode = MeshtasticUiMode::Compose;
    drawMeshtastic();
  } else if (key == 'r') {
    drawMeshtastic();
  }
}

void handleDirection(Direction direction) {
  if (meshtasticUiMode != MeshtasticUiMode::Overview) return;
  if (direction == Direction::Up && meshtasticSelectedNode > 0) {
    --meshtasticSelectedNode;
    drawMeshtastic();
  } else if (direction == Direction::Down) {
    MeshtasticApp::Status status = {};
    if (MeshtasticApp::getStatus(status) &&
        meshtasticSelectedNode + 1 < status.nodeCount) {
      ++meshtasticSelectedNode;
      drawMeshtastic();
    }
  }
}

void processMeshtasticKeys(const Keyboard_Class::KeysState& keys) {
  if (keys.fn && keys.del) {
    if (meshtasticUiMode != MeshtasticUiMode::Overview) {
      meshtasticUiMode = MeshtasticUiMode::Overview;
      meshtasticTextLength = 0;
      meshtasticText[0] = '\0';
      drawMeshtastic();
    } else {
      close();
      showMenu();
    }
    return;
  }

  if (meshtasticUiMode == MeshtasticUiMode::Compose && keys.del) {
    if (meshtasticTextLength) {
      meshtasticText[--meshtasticTextLength] = '\0';
    }
    drawMeshtastic();
    return;
  }

  if (meshtasticUiMode == MeshtasticUiMode::Compose && keys.enter) {
    meshtasticUiMode = MeshtasticUiMode::Confirm;
    drawMeshtastic();
    return;
  }

  if (keys.del && meshtasticUiMode == MeshtasticUiMode::Overview) {
    close();
    showMenu();
    return;
  }

  for (char key : keys.word) handleMeshtasticKey(key);
}

void open() {
  meshtasticUiMode = MeshtasticUiMode::Overview;
  drawMeshtastic();
}

void close() {
  meshtasticUiMode = MeshtasticUiMode::Overview;
  meshtasticTextLength = 0;
  meshtasticText[0] = '\0';
}

void update() {
  if (currentScreen() == Screen::Meshtastic &&
      meshtasticUiMode == MeshtasticUiMode::Overview &&
      static_cast<uint32_t>(millis() - lastMeshtasticDraw) >= 1000) {
    lastMeshtasticDraw = millis();
    drawMeshtastic();
  }
}
}
}
