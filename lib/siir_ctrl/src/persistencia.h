// Grava o EstadoOperacao na memória não volátil em dois espaços alternados.
// Cada gravação leva cabeçalho com versão, sequência e CRC32: se a energia cair
// no meio de uma gravação, o outro espaço continua válido.
#pragma once

#include <stdint.h>

#include "estado.h"
#include "hal.h"

namespace siir {

static const uint32_t PERSIST_MAGIC = 0x52494953UL;  // "SIIR"
static const uint16_t PERSIST_VERSAO = 1;            // mude ao alterar EstadoOperacao
static const uint32_t PERSIST_ESPACO = 12288;        // bytes por espaço (2 espaços = 24 KB)

uint32_t crc32(const void* dados, uint32_t n, uint32_t crc = 0);

class Persistencia {
public:
    explicit Persistencia(Memoria* m) : mem_(m) {}

    // Retorna false se nenhum espaço for válido (primeiro uso ou memória falhou).
    bool carregar(EstadoOperacao& e);
    bool salvar(const EstadoOperacao& e);
    uint32_t sequencia() const { return seq_; }
    bool falhou() const { return falhou_; }

private:
    struct Cabecalho {
        uint32_t magic;
        uint16_t versao;
        uint16_t reservado;
        uint32_t sequencia;
        uint32_t tamanho;
        uint32_t crc;
    };

    bool lerEspaco(int espaco, Cabecalho& c);

    Memoria* mem_;
    uint32_t seq_ = 0;
    int proximo_ = 0;
    bool falhou_ = false;
};

}  // namespace siir
