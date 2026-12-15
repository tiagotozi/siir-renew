#include "ccm.h"

#include <string.h>

namespace siir {
namespace lora {

namespace {

// CBC-MAC do bloco B0, dos dados associados e do texto (RFC 3610, seção 2.2).
void calcularMac(const Aes128& aes, const uint8_t nonce[CCM_NONCE], const uint8_t* aad, size_t nAad,
                 const uint8_t* texto, size_t n, uint8_t mac[16]) {
    uint8_t b[16];
    b[0] = static_cast<uint8_t>((nAad ? 0x40 : 0x00) | (((CCM_TAG - 2) / 2) << 3) | (2 - 1));
    memcpy(&b[1], nonce, CCM_NONCE);
    b[14] = static_cast<uint8_t>(n >> 8);
    b[15] = static_cast<uint8_t>(n);
    aes.cifrar(b, mac);
    if (nAad) {
        // comprimento em 2 bytes (dados associados curtos) seguido dos dados, em blocos
        uint8_t bloco[16] = {0};
        bloco[0] = static_cast<uint8_t>(nAad >> 8);
        bloco[1] = static_cast<uint8_t>(nAad);
        size_t pos = 2, i = 0;
        while (i < nAad) {
            bloco[pos++] = aad[i++];
            if (pos == 16 || i == nAad) {
                for (int k = 0; k < 16; ++k) mac[k] ^= bloco[k];
                aes.cifrar(mac, mac);
                memset(bloco, 0, sizeof(bloco));
                pos = 0;
            }
        }
    }
    for (size_t i = 0; i < n; i += 16) {
        const size_t k = (n - i < 16) ? n - i : 16;
        for (size_t j = 0; j < k; ++j) mac[j] ^= texto[i + j];
        aes.cifrar(mac, mac);
    }
}

// Fluxo do modo contador: A_i = flags | nonce | i.
void blocoContador(const Aes128& aes, const uint8_t nonce[CCM_NONCE], uint16_t i, uint8_t s[16]) {
    uint8_t a[16];
    a[0] = 2 - 1;
    memcpy(&a[1], nonce, CCM_NONCE);
    a[14] = static_cast<uint8_t>(i >> 8);
    a[15] = static_cast<uint8_t>(i);
    aes.cifrar(a, s);
}

void aplicarContador(const Aes128& aes, const uint8_t nonce[CCM_NONCE], const uint8_t* entrada, size_t n,
                     uint8_t* saida) {
    uint8_t s[16];
    for (size_t i = 0; i < n; i += 16) {
        blocoContador(aes, nonce, static_cast<uint16_t>(i / 16 + 1), s);
        const size_t k = (n - i < 16) ? n - i : 16;
        for (size_t j = 0; j < k; ++j) saida[i + j] = static_cast<uint8_t>(entrada[i + j] ^ s[j]);
    }
}

}  // namespace

void ccmCifrar(const Aes128& aes, const uint8_t nonce[CCM_NONCE], const uint8_t* aad, size_t nAad,
               const uint8_t* texto, size_t n, uint8_t* cifra, uint8_t tag[CCM_TAG]) {
    uint8_t mac[16];
    calcularMac(aes, nonce, aad, nAad, texto, n, mac);
    uint8_t s0[16];
    blocoContador(aes, nonce, 0, s0);
    for (size_t j = 0; j < CCM_TAG; ++j) tag[j] = static_cast<uint8_t>(mac[j] ^ s0[j]);
    aplicarContador(aes, nonce, texto, n, cifra);
}

bool ccmDecifrar(const Aes128& aes, const uint8_t nonce[CCM_NONCE], const uint8_t* aad, size_t nAad,
                 const uint8_t* cifra, size_t n, const uint8_t tag[CCM_TAG], uint8_t* texto) {
    aplicarContador(aes, nonce, cifra, n, texto);
    uint8_t mac[16];
    calcularMac(aes, nonce, aad, nAad, texto, n, mac);
    uint8_t s0[16];
    blocoContador(aes, nonce, 0, s0);
    uint8_t dif = 0;  // comparação em tempo constante
    for (size_t j = 0; j < CCM_TAG; ++j) dif |= static_cast<uint8_t>((mac[j] ^ s0[j]) ^ tag[j]);
    if (dif != 0) {
        memset(texto, 0, n);
        return false;
    }
    return true;
}

}  // namespace lora
}  // namespace siir
