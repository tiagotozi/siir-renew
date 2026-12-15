// Compressão LZSS simples para as mensagens JSON que passam pelo rádio (3 a 4 vezes menores:
// as chaves se repetem). Janela de 2 KB, trechos repetidos de 3 a 34 bytes.
//
//   tamanho original (2 bytes) | grupos de 8 itens: byte de marcas + itens
//   marca 1 = byte literal; marca 0 = repetição em 2 bytes (distância 11 bits, tamanho 5 bits)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace siir {
namespace lora {

class CompressorLzss {
public:
    // Devolve o tamanho comprimido, ou 0 se não couber em `max` (aí mande sem comprimir).
    size_t comprimir(const uint8_t* entrada, size_t n, uint8_t* saida, size_t max);

private:
    static const int JANELA = 2048;
    static const int HASH = 4096;
    uint16_t cabeca_[HASH];
    uint16_t anterior_[JANELA];
};

// Devolve o tamanho original, ou 0 se os dados estiverem inconsistentes ou não couberem.
size_t descomprimirLzss(const uint8_t* entrada, size_t n, uint8_t* saida, size_t max);

}  // namespace lora
}  // namespace siir
