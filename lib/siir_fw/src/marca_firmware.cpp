#include "marca_firmware.h"

namespace siir {

namespace {

const char PREFIXO[] = SIIR_MARCA_PREFIXO;
const uint8_t N_PREFIXO = sizeof(PREFIXO) - 1;

bool letraDePlaca(uint8_t c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

bool letraDeVersao(uint8_t c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' ||
           c == '-' || c == '+';
}

}  // namespace

void LeitorMarca::reiniciar() {
    casados_ = 0;
    campo_ = 0;
    n_ = 0;
    achou_ = false;
    placa_[0] = '\0';
    versao_[0] = '\0';
}

bool LeitorMarca::alimentar(const uint8_t* dados, size_t n) {
    for (size_t i = 0; i < n && !achou_; ++i) ler(dados[i]);
    return achou_;
}

void LeitorMarca::ler(uint8_t c) {
    if (campo_ == 0) {
        // O prefixo não repete a primeira letra: num desencontro basta ver se a letra
        // atual começa um prefixo novo.
        if (c == static_cast<uint8_t>(PREFIXO[casados_])) {
            if (++casados_ == N_PREFIXO) {
                campo_ = 1;
                n_ = 0;
            }
        } else {
            casados_ = (c == static_cast<uint8_t>(PREFIXO[0])) ? 1 : 0;
        }
        return;
    }
    char* destino = campo_ == 1 ? placa_ : versao_;
    if (c == '|' && n_ > 0) {
        destino[n_] = '\0';
        if (campo_ == 1) {
            campo_ = 2;
            n_ = 0;
        } else {
            achou_ = true;
        }
        return;
    }
    const bool valida = campo_ == 1 ? letraDePlaca(c) : letraDeVersao(c);
    if (!valida || n_ >= MAX_CAMPO - 1) {
        // Não era a marca (o próprio prefixo solto no meio do programa, por exemplo):
        // volta a procurar a partir desta letra.
        campo_ = 0;
        casados_ = 0;
        n_ = 0;
        placa_[0] = '\0';
        versao_[0] = '\0';
        ler(c);
        return;
    }
    destino[n_++] = static_cast<char>(c);
}

}  // namespace siir
