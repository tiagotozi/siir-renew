#include "sinal.h"

#include <string.h>

namespace siir {
namespace lora {

namespace {
const size_t FIXO = 22;

void p32(uint8_t* b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint32_t l32(const uint8_t* b) {
    return static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) | (static_cast<uint32_t>(b[2]) << 16) |
           (static_cast<uint32_t>(b[3]) << 24);
}
}  // namespace

size_t codificarSinal(const Sinal& s, uint8_t* b, size_t max) {
    if (max < FIXO) return 0;
    memcpy(b, s.versao, 3);
    b[3] = s.estadoFila;
    b[4] = s.setor;
    b[5] = s.fase;
    b[6] = static_cast<uint8_t>(s.restanteMin);
    b[7] = static_cast<uint8_t>(s.restanteMin >> 8);
    b[8] = s.pressaoDeciBar;
    p32(&b[9], s.alarmes);
    p32(&b[13], s.versaoCadastro);
    p32(&b[17], s.epoch);
    b[21] = s.marcas;
    size_t n = strnlen(s.nome, sizeof(s.nome) - 1);
    if (n > max - FIXO) n = max - FIXO;
    memcpy(&b[FIXO], s.nome, n);
    return FIXO + n;
}

bool decodificarSinal(const uint8_t* b, size_t n, Sinal& s) {
    if (n < FIXO) return false;
    memcpy(s.versao, b, 3);
    s.estadoFila = b[3];
    s.setor = b[4];
    s.fase = b[5];
    s.restanteMin = static_cast<uint16_t>(b[6] | (b[7] << 8));
    s.pressaoDeciBar = b[8];
    s.alarmes = l32(&b[9]);
    s.versaoCadastro = l32(&b[13]);
    s.epoch = l32(&b[17]);
    s.marcas = b[21];
    size_t k = n - FIXO;
    if (k > sizeof(s.nome) - 1) k = sizeof(s.nome) - 1;
    memcpy(s.nome, &b[FIXO], k);
    s.nome[k] = '\0';
    return true;
}

}  // namespace lora
}  // namespace siir
