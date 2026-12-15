#include "lzss.h"

#include <string.h>

namespace siir {
namespace lora {

namespace {

const int MIN_REP = 3;
const int MAX_REP = 34;
const uint16_t VAZIO = 0xFFFF;
const int MAX_PASSOS = 48;  // candidatos examinados por posição (rapidez × compressão)

inline int hash3(const uint8_t* p) { return ((p[0] << 4) ^ (p[1] << 2) ^ p[2] ^ (p[0] >> 3)) & 4095; }

}  // namespace

size_t CompressorLzss::comprimir(const uint8_t* e, size_t n, uint8_t* s, size_t max) {
    if (n > 0xFFFE || max < 3) return 0;
    for (int i = 0; i < HASH; ++i) cabeca_[i] = VAZIO;
    s[0] = static_cast<uint8_t>(n);
    s[1] = static_cast<uint8_t>(n >> 8);
    size_t o = 2;
    size_t posMarca = 0;
    int nItens = 8;
    auto inserir = [&](size_t p) {
        if (p + 2 >= n) return;
        const int h = hash3(&e[p]);
        anterior_[p & (JANELA - 1)] = cabeca_[h];
        cabeca_[h] = static_cast<uint16_t>(p);
    };
    size_t i = 0;
    while (i < n) {
        if (nItens == 8) {
            if (o >= max) return 0;
            posMarca = o++;
            s[posMarca] = 0;
            nItens = 0;
        }
        int melhor = 0;
        size_t dist = 0;
        if (i + MIN_REP <= n) {
            uint16_t c = cabeca_[hash3(&e[i])];
            int passos = 0;
            const size_t limite = (n - i < static_cast<size_t>(MAX_REP)) ? n - i : MAX_REP;
            while (c != VAZIO && i - c <= static_cast<size_t>(JANELA) && passos++ < MAX_PASSOS) {
                size_t k = 0;
                while (k < limite && e[c + k] == e[i + k]) ++k;
                if (static_cast<int>(k) > melhor) {
                    melhor = static_cast<int>(k);
                    dist = i - c;
                    if (k == limite) break;
                }
                const uint16_t prox = anterior_[c & (JANELA - 1)];
                if (prox == VAZIO || prox >= c) break;  // a corrente voltou para trás da janela
                c = prox;
            }
        }
        if (melhor >= MIN_REP) {
            if (o + 2 > max) return 0;
            const uint16_t d = static_cast<uint16_t>(dist - 1);
            s[o++] = static_cast<uint8_t>(d & 0xFF);
            s[o++] = static_cast<uint8_t>(((d >> 8) << 5) | (melhor - MIN_REP));
            for (int k = 0; k < melhor; ++k) inserir(i + k);
            i += melhor;
        } else {
            if (o + 1 > max) return 0;
            s[posMarca] |= static_cast<uint8_t>(1 << nItens);
            s[o++] = e[i];
            inserir(i);
            ++i;
        }
        ++nItens;
    }
    return o;
}

size_t descomprimirLzss(const uint8_t* e, size_t n, uint8_t* s, size_t max) {
    if (n < 2) return 0;
    const size_t total = static_cast<size_t>(e[0] | (e[1] << 8));
    if (total > max) return 0;
    size_t i = 2, o = 0;
    while (o < total) {
        if (i >= n) return 0;
        const uint8_t marcas = e[i++];
        for (int b = 0; b < 8 && o < total; ++b) {
            if (marcas & (1 << b)) {
                if (i >= n) return 0;
                s[o++] = e[i++];
            } else {
                if (i + 2 > n) return 0;
                const size_t d = static_cast<size_t>(e[i] | ((e[i + 1] >> 5) << 8)) + 1;
                const size_t k = static_cast<size_t>(e[i + 1] & 0x1F) + MIN_REP;
                i += 2;
                if (d > o || o + k > total) return 0;
                for (size_t j = 0; j < k; ++j, ++o) s[o] = s[o - d];
            }
        }
    }
    return i == n ? total : 0;
}

}  // namespace lora
}  // namespace siir
