#include "persistencia.h"

#include <string.h>

namespace siir {

static_assert(sizeof(EstadoOperacao) + 32 <= PERSIST_ESPACO,
              "EstadoOperacao nao cabe no espaco reservado da FRAM");

void estadoInicial(EstadoOperacao& e) {
    memset(&e, 0, sizeof(e));
    e.clima.tmin = 99.0f;
    e.clima.tmax = -99.0f;
    e.clima.hora = -1;
    e.fila.estado = static_cast<uint8_t>(EstadoFila::Vazia);
}

uint32_t crc32(const void* dados, uint32_t n, uint32_t crc) {
    const uint8_t* p = static_cast<const uint8_t*>(dados);
    crc = ~crc;
    for (uint32_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320UL & (0UL - (crc & 1UL)));
    }
    return ~crc;
}

bool Persistencia::lerEspaco(int espaco, Cabecalho& c) {
    if (!mem_) return false;
    if (!mem_->ler(espaco * PERSIST_ESPACO, &c, sizeof(c))) return false;
    return c.magic == PERSIST_MAGIC && c.versao == PERSIST_VERSAO &&
           c.tamanho == sizeof(EstadoOperacao);
}

bool Persistencia::carregar(EstadoOperacao& e) {
    if (!mem_ || mem_->tamanho() < 2 * PERSIST_ESPACO) {
        falhou_ = true;
        return false;
    }
    int melhor = -1;
    uint32_t melhorSeq = 0;
    for (int esp = 0; esp < 2; ++esp) {
        Cabecalho c;
        if (!lerEspaco(esp, c)) continue;
        if (!mem_->ler(esp * PERSIST_ESPACO + sizeof(Cabecalho), &e, sizeof(e))) continue;
        if (crc32(&e, sizeof(e)) != c.crc) continue;
        if (melhor < 0 || c.sequencia > melhorSeq) {
            melhor = esp;
            melhorSeq = c.sequencia;
        }
    }
    if (melhor < 0) return false;
    Cabecalho c;
    lerEspaco(melhor, c);
    mem_->ler(melhor * PERSIST_ESPACO + sizeof(Cabecalho), &e, sizeof(e));
    seq_ = melhorSeq;
    proximo_ = 1 - melhor;
    return true;
}

bool Persistencia::salvar(const EstadoOperacao& e) {
    if (!mem_ || mem_->tamanho() < 2 * PERSIST_ESPACO) {
        falhou_ = true;
        return false;
    }
    Cabecalho c;
    c.magic = PERSIST_MAGIC;
    c.versao = PERSIST_VERSAO;
    c.reservado = 0;
    c.sequencia = seq_ + 1;
    c.tamanho = sizeof(EstadoOperacao);
    c.crc = crc32(&e, sizeof(e));
    const uint32_t base = proximo_ * PERSIST_ESPACO;
    // Dados primeiro, cabeçalho por último: uma gravação interrompida deixa o CRC errado.
    bool ok = mem_->escrever(base + sizeof(Cabecalho), &e, sizeof(e)) &&
              mem_->escrever(base, &c, sizeof(c));
    falhou_ = !ok;
    if (ok) {
        seq_ = c.sequencia;
        proximo_ = 1 - proximo_;
    }
    return ok;
}

}  // namespace siir
