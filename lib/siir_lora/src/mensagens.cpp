#include "mensagens.h"

#include <string.h>

namespace siir {
namespace lora {

size_t montarPedido(uint8_t id, char metodo, const char* caminho, const uint8_t* corpo, size_t n, uint8_t* s,
                    size_t max) {
    const size_t nc = strlen(caminho);
    if (nc > 120 || 4 + nc + n > max) return 0;
    s[0] = MSG_PEDIDO;
    s[1] = id;
    s[2] = static_cast<uint8_t>(metodo);
    memcpy(&s[3], caminho, nc);
    s[3 + nc] = 0;
    if (n) memcpy(&s[4 + nc], corpo, n);
    return 4 + nc + n;
}

bool lerPedido(const uint8_t* m, size_t n, Pedido& p) {
    if (n < 5 || m[0] != MSG_PEDIDO || (m[2] != 'G' && m[2] != 'P')) return false;
    const void* fim = memchr(&m[3], 0, n - 3);
    if (!fim) return false;
    const size_t nc = static_cast<size_t>(static_cast<const uint8_t*>(fim) - &m[3]);
    if (nc == 0 || m[3] != '/') return false;
    p.id = m[1];
    p.metodo = static_cast<char>(m[2]);
    p.caminho = reinterpret_cast<const char*>(&m[3]);
    p.corpo = &m[4 + nc];
    p.nCorpo = n - 4 - nc;
    return true;
}

size_t montarResposta(uint8_t id, uint16_t codigo, const uint8_t* corpo, size_t n, uint8_t* s, size_t max) {
    if (4 + n > max) return 0;
    s[0] = MSG_RESPOSTA;
    s[1] = id;
    s[2] = static_cast<uint8_t>(codigo);
    s[3] = static_cast<uint8_t>(codigo >> 8);
    if (n) memcpy(&s[4], corpo, n);
    return 4 + n;
}

bool lerResposta(const uint8_t* m, size_t n, Resposta& r) {
    if (n < 4 || m[0] != MSG_RESPOSTA) return false;
    r.id = m[1];
    r.codigo = static_cast<uint16_t>(m[2] | (m[3] << 8));
    r.corpo = &m[4];
    r.nCorpo = n - 4;
    return true;
}

}  // namespace lora
}  // namespace siir
