// Mensagens confiáveis entre a ponte e um controlador (o enlace corta e remonta):
//
//   PEDIDO    1 | id | método ('G' ou 'P') | caminho \0 | corpo JSON
//   RESPOSTA  2 | id | código HTTP (2 bytes) | corpo JSON
//   EVENTO    3 | JSON  (alarme que acabou de aparecer)
//
// O pedido carrega a mesma API da página do controlador (/api/estado, /api/comando...), então
// a página funciona igual pela ponte e pela internet.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace siir {
namespace lora {

enum : uint8_t { MSG_PEDIDO = 1, MSG_RESPOSTA = 2, MSG_EVENTO = 3 };

struct Pedido {
    uint8_t id = 0;
    char metodo = 'G';
    const char* caminho = "";
    const uint8_t* corpo = nullptr;
    size_t nCorpo = 0;
};

struct Resposta {
    uint8_t id = 0;
    uint16_t codigo = 0;
    const uint8_t* corpo = nullptr;
    size_t nCorpo = 0;
};

size_t montarPedido(uint8_t id, char metodo, const char* caminho, const uint8_t* corpo, size_t n, uint8_t* saida,
                    size_t max);
// Os ponteiros de `p` apontam para dentro de `m` (não copie `m` antes de usar).
bool lerPedido(const uint8_t* m, size_t n, Pedido& p);

size_t montarResposta(uint8_t id, uint16_t codigo, const uint8_t* corpo, size_t n, uint8_t* saida, size_t max);
bool lerResposta(const uint8_t* m, size_t n, Resposta& r);

}  // namespace lora
}  // namespace siir
