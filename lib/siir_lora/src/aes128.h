// AES-128, só a cifragem de um bloco (é o que o modo CCM usa nos dois sentidos).
// Implementação portátil, conferida com o vetor do FIPS-197 nos testes.
#pragma once

#include <stdint.h>

namespace siir {
namespace lora {

class Aes128 {
public:
    Aes128() {}
    explicit Aes128(const uint8_t chave[16]) { definirChave(chave); }
    void definirChave(const uint8_t chave[16]);
    void cifrar(const uint8_t entrada[16], uint8_t saida[16]) const;

private:
    uint8_t rk_[176] = {0};  // 11 chaves de rodada
};

}  // namespace lora
}  // namespace siir
