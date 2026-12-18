#pragma once
#include <cstddef>
#include <cstdint>

// Servico de rede (fase 3 do micro-kernel): uma tarefa FreeRTOS propria faz os
// pedidos HTTP das apps. As apps enviam um pedido (URL + id) para uma fila e
// recebem a resposta (codigo + corpo) noutra. O corpo e alocado pelo kernel no
// processo Proc::Net, com orcamento proprio.
//
// Limitacoes da rodada 1: so http:// (o proxy publico trata do HTTPS).
namespace CardputerOS {
namespace NetService {

struct Response {
  uint32_t id;        // o id do pedido
  int status;         // codigo HTTP; negativo = erro de ligacao/memoria
  char* body;         // propriedade do chamador: libertar com release()
  size_t length;      // bytes do corpo
};

// Cria a tarefa e as filas (chamar uma vez no arranque).
bool init();

// Envia um pedido. false se a fila estiver cheia ou o servico nao existir.
bool request(const char* url, uint32_t id);

// Le uma resposta pronta, sem bloquear. false se nao houver nenhuma.
bool poll(Response& out);

// Liberta o corpo de uma resposta (aceita nullptr).
void release(Response& response);

}  // namespace NetService
}  // namespace CardputerOS
