// AES-128-CCM (RFC 3610) com nonce de 13 bytes (L = 2) e etiqueta de 8 bytes (M = 8).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "aes128.h"

namespace siir {
namespace lora {

static const size_t CCM_NONCE = 13;
static const size_t CCM_TAG = 8;

// Cifra `n` bytes de `texto` em `cifra` (pode ser o mesmo buffer) e calcula a etiqueta que
// autentica o texto e os `nAad` bytes de dados associados (enviados às claras).
void ccmCifrar(const Aes128& aes, const uint8_t nonce[CCM_NONCE], const uint8_t* aad, size_t nAad,
               const uint8_t* texto, size_t n, uint8_t* cifra, uint8_t tag[CCM_TAG]);

// Confere a etiqueta antes de entregar o texto: devolve false (e não escreve nada útil em
// `texto`) se o quadro foi alterado, é de outra chave ou de outro nonce.
bool ccmDecifrar(const Aes128& aes, const uint8_t nonce[CCM_NONCE], const uint8_t* aad, size_t nAad,
                 const uint8_t* cifra, size_t n, const uint8_t tag[CCM_TAG], uint8_t* texto);

}  // namespace lora
}  // namespace siir
