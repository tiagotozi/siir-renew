#include "mesh.h"

#include <string.h>

namespace siir {
namespace lora {

uint16_t crcMesh(const uint8_t* dados, size_t n) {
    uint16_t crc = 0xC181;
    for (size_t i = 0; i < n; ++i) {
        crc ^= dados[i];
        for (int j = 0; j < 8; ++j) crc = (crc & 1) ? static_cast<uint16_t>((crc >> 1) ^ 0xA001) : static_cast<uint16_t>(crc >> 1);
    }
    return crc;
}

size_t montarQuadroMesh(uint16_t id, uint8_t comando, const uint8_t* dados, size_t n, uint8_t* saida) {
    if (n > MESH_MAX_DADOS) return 0;
    saida[0] = static_cast<uint8_t>(id & 0xFF);
    saida[1] = static_cast<uint8_t>(id >> 8);
    saida[2] = comando;
    if (n) memcpy(&saida[3], dados, n);
    const uint16_t crc = crcMesh(saida, n + 3);
    saida[n + 3] = static_cast<uint8_t>(crc & 0xFF);
    saida[n + 4] = static_cast<uint8_t>(crc >> 8);
    return n + 5;
}

bool decodificarQuadroMesh(const uint8_t* b, size_t n, QuadroMesh& q) {
    if (n < 5 || n > MESH_MAX_QUADRO) return false;
    const uint16_t crc = static_cast<uint16_t>(b[n - 2] | (b[n - 1] << 8));
    if (crcMesh(b, n - 2) != crc) return false;
    q.id = static_cast<uint16_t>(b[0] | (b[1] << 8));
    q.comando = b[2];
    q.n = n - 5;
    if (q.n) memcpy(q.dados, &b[3], q.n);
    return true;
}

void LeitorMesh::byte(uint8_t b, uint32_t agoraMs) {
    if (pendente_) return;  // ainda há um quadro separado para entregar
    if (n_ && agoraMs - ultimoMs_ >= pausaMs_) {
        // pausa sem ninguém ter recolhido o anterior: começa de novo
        n_ = 0;
        ++descartados_;
    }
    if (n_ < sizeof(buf_)) buf_[n_++] = b;
    ultimoMs_ = agoraMs;
}

bool LeitorMesh::separar(QuadroMesh& q) {
    // Dois quadros colados: procura o ponto em que as duas partes têm CRC certo.
    for (size_t corte = 5; corte + 5 <= n_; ++corte) {
        QuadroMesh segundo;
        if (decodificarQuadroMesh(buf_, corte, q) && decodificarQuadroMesh(&buf_[corte], n_ - corte, segundo)) {
            memmove(buf_, &buf_[corte], n_ - corte);
            n_ -= corte;
            pendente_ = n_;
            return true;
        }
    }
    return false;
}

bool LeitorMesh::quadro(uint32_t agoraMs, QuadroMesh& q) {
    if (pendente_) {
        const bool ok = decodificarQuadroMesh(buf_, pendente_, q);
        n_ = 0;
        pendente_ = 0;
        return ok;
    }
    if (n_ == 0 || agoraMs - ultimoMs_ < pausaMs_) return false;
    bool ok = decodificarQuadroMesh(buf_, n_, q);
    if (!ok && n_ >= 10) {
        ok = separar(q);
        if (ok) return true;
    }
    if (!ok) ++descartados_;
    n_ = 0;
    return ok;
}

}  // namespace lora
}  // namespace siir
