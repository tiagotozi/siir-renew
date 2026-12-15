#include "seguranca.h"

#include <string.h>

namespace siir {
namespace lora {

namespace {

void escreverCabecalho(const Cabecalho& c, uint8_t* b) {
    b[0] = static_cast<uint8_t>((VERSAO_QUADRO << 5) | (static_cast<uint8_t>(c.tipo) & 0x1F));
    b[1] = static_cast<uint8_t>(c.rede);
    b[2] = static_cast<uint8_t>(c.rede >> 8);
    b[3] = static_cast<uint8_t>(c.origem);
    b[4] = static_cast<uint8_t>(c.origem >> 8);
    b[5] = static_cast<uint8_t>(c.destino);
    b[6] = static_cast<uint8_t>(c.destino >> 8);
    b[7] = static_cast<uint8_t>(c.contador);
    b[8] = static_cast<uint8_t>(c.contador >> 8);
    b[9] = static_cast<uint8_t>(c.contador >> 16);
    b[10] = static_cast<uint8_t>(c.contador >> 24);
}

void montarNonce(const uint8_t cab[TAM_CABECALHO], uint8_t nonce[CCM_NONCE]) {
    memcpy(nonce, &cab[1], 10);  // rede, origem, destino, contador
    nonce[10] = cab[0];
    nonce[11] = 0;
    nonce[12] = 0;
}

}  // namespace

size_t selarQuadro(const Aes128& aes, const Cabecalho& c, const uint8_t* texto, size_t n, uint8_t* saida,
                   size_t max) {
    if (n + TAM_SOBRECARGA > max) return 0;
    escreverCabecalho(c, saida);
    uint8_t nonce[CCM_NONCE];
    montarNonce(saida, nonce);
    ccmCifrar(aes, nonce, saida, TAM_CABECALHO, texto, n, &saida[TAM_CABECALHO], &saida[TAM_CABECALHO + n]);
    return n + TAM_SOBRECARGA;
}

bool lerCabecalho(const uint8_t* q, size_t n, Cabecalho& c) {
    if (n < TAM_SOBRECARGA) return false;
    if ((q[0] >> 5) != VERSAO_QUADRO) return false;
    const uint8_t t = q[0] & 0x1F;
    if (t < 1 || t > 3) return false;
    c.tipo = static_cast<TipoQuadro>(t);
    c.rede = static_cast<uint16_t>(q[1] | (q[2] << 8));
    c.origem = static_cast<uint16_t>(q[3] | (q[4] << 8));
    c.destino = static_cast<uint16_t>(q[5] | (q[6] << 8));
    c.contador = static_cast<uint32_t>(q[7]) | (static_cast<uint32_t>(q[8]) << 8) |
                 (static_cast<uint32_t>(q[9]) << 16) | (static_cast<uint32_t>(q[10]) << 24);
    return true;
}

bool abrirQuadro(const Aes128& aes, const uint8_t* q, size_t n, Cabecalho& c, uint8_t* texto, size_t& nTexto) {
    if (!lerCabecalho(q, n, c)) return false;
    nTexto = n - TAM_SOBRECARGA;
    uint8_t nonce[CCM_NONCE];
    montarNonce(q, nonce);
    return ccmDecifrar(aes, nonce, q, TAM_CABECALHO, &q[TAM_CABECALHO], nTexto, &q[TAM_CABECALHO + nTexto], texto);
}

bool JanelaRepeticao::aceitar(uint32_t contador) {
    if (!iniciada_ || contador > ultimo_) {
        const uint32_t salto = iniciada_ ? contador - ultimo_ : 33;
        if (salto > 32) {
            mapa_ = 0;
        } else if (salto == 32) {
            mapa_ = 1u << 31;  // só o antigo "último" continua na janela
        } else {
            // o antigo "último" entra na janela como visto
            mapa_ = (mapa_ << salto) | (1u << (salto - 1));
        }
        ultimo_ = contador;
        iniciada_ = true;
        return true;
    }
    if (contador == ultimo_) return false;
    const uint32_t atraso = ultimo_ - contador;  // 1 = o anterior ao último
    if (atraso > 32) return false;
    const uint32_t bit = 1u << (atraso - 1);
    if (mapa_ & bit) return false;
    mapa_ |= bit;
    return true;
}

}  // namespace lora
}  // namespace siir
