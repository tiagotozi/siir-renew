#include "codigo_rede.h"

#include <string.h>

#include "mesh.h"

namespace siir {
namespace lora {

namespace {

const char ALFABETO[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";  // base32 Crockford
const size_t BYTES = 26;
const uint8_t VERSAO = 1;

int valor(char c) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (c == 'O') c = '0';
    if (c == 'I' || c == 'L') c = '1';
    for (int i = 0; i < 32; ++i)
        if (ALFABETO[i] == c) return i;
    return -1;
}

}  // namespace

size_t gerarCodigoRede(const DadosRede& d, char* s, size_t max) {
    uint8_t b[BYTES];
    b[0] = VERSAO;
    b[1] = static_cast<uint8_t>(d.rede);
    b[2] = static_cast<uint8_t>(d.rede >> 8);
    for (int i = 0; i < 4; ++i) b[3 + i] = static_cast<uint8_t>(d.senhaMesh >> (8 * i));
    b[7] = d.perfil;
    memcpy(&b[8], d.chave, 16);
    const uint16_t crc = crcMesh(b, 24);
    b[24] = static_cast<uint8_t>(crc);
    b[25] = static_cast<uint8_t>(crc >> 8);
    const char* prefixo = "SIIR";
    size_t o = 0;
    if (max < TAM_CODIGO_REDE) return 0;
    for (const char* p = prefixo; *p; ++p) s[o++] = *p;
    uint32_t acc = 0;
    int bits = 0, n = 0;
    for (size_t i = 0; i < BYTES; ++i) {
        acc = (acc << 8) | b[i];
        bits += 8;
        while (bits >= 5) {
            if (n % 6 == 0) s[o++] = '-';
            s[o++] = ALFABETO[(acc >> (bits - 5)) & 31];
            bits -= 5;
            ++n;
        }
    }
    if (bits > 0) {
        if (n % 6 == 0) s[o++] = '-';
        s[o++] = ALFABETO[(acc << (5 - bits)) & 31];
    }
    s[o] = '\0';
    return o;
}

bool lerCodigoRede(const char* t, DadosRede& d) {
    if (!t) return false;
    // pula o prefixo "SIIR" (com ou sem traço)
    while (*t == ' ') ++t;
    if ((t[0] == 'S' || t[0] == 's') && (t[1] == 'I' || t[1] == 'i') && (t[2] == 'I' || t[2] == 'i') &&
        (t[3] == 'R' || t[3] == 'r'))
        t += 4;
    uint8_t b[BYTES];
    size_t nb = 0;
    uint32_t acc = 0;
    int bits = 0;
    for (; *t; ++t) {
        if (*t == '-' || *t == ' ' || *t == '\n' || *t == '\r' || *t == '\t') continue;
        const int v = valor(*t);
        if (v < 0) return false;
        acc = (acc << 5) | static_cast<uint32_t>(v);
        bits += 5;
        if (bits >= 8) {
            if (nb >= BYTES) return false;
            b[nb++] = static_cast<uint8_t>(acc >> (bits - 8));
            bits -= 8;
        }
    }
    if (nb != BYTES || b[0] != VERSAO) return false;
    const uint16_t crc = crcMesh(b, 24);
    if (b[24] != static_cast<uint8_t>(crc) || b[25] != static_cast<uint8_t>(crc >> 8)) return false;
    d.rede = static_cast<uint16_t>(b[1] | (b[2] << 8));
    d.senhaMesh = static_cast<uint32_t>(b[3]) | (static_cast<uint32_t>(b[4]) << 8) |
                  (static_cast<uint32_t>(b[5]) << 16) | (static_cast<uint32_t>(b[6]) << 24);
    d.perfil = b[7];
    memcpy(d.chave, &b[8], 16);
    return d.perfil < 4;
}

}  // namespace lora
}  // namespace siir
