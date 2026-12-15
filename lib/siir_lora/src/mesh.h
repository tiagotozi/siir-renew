// Quadros da interface de comandos do LoRaMESH (Radioenge):
//
//   ID (LSB, MSB) | COMANDO | DADOS (até 232) | CRC (LSB, MSB)
//
// CRC-16 com polinômio 0xA001 (bit a bit, LSB primeiro) e valor inicial 0xC181, sobre tudo
// o que vem antes dele. A serial não tem delimitador: um quadro termina quando a linha fica
// parada por alguns milissegundos (como no Modbus RTU), e o CRC confirma.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace siir {
namespace lora {

static const size_t MESH_MAX_DADOS = 232;
static const size_t MESH_MAX_QUADRO = MESH_MAX_DADOS + 5;

// Comandos do módulo usados pelo SIIR
static const uint8_t MESH_LEITURA_LOCAL = 0xE2;
static const uint8_t MESH_ESCREVE_CONFIG = 0xCA;
static const uint8_t MESH_SENHA = 0xCD;
static const uint8_t MESH_PARAMETROS_RADIO = 0xD6;
static const uint8_t MESH_CLASSE = 0xC1;
// Comando de aplicação (0x02..0x7F são repassados de um rádio para a serial do outro). Fora
// da faixa 0x02..0x0A, que o mestre pode responder sozinho.
static const uint8_t MESH_APLICACAO_SIIR = 0x60;

uint16_t crcMesh(const uint8_t* dados, size_t n);

// Monta um quadro em `saida` (MESH_MAX_QUADRO bytes); devolve o tamanho ou 0 se não couber.
size_t montarQuadroMesh(uint16_t id, uint8_t comando, const uint8_t* dados, size_t n, uint8_t* saida);

struct QuadroMesh {
    uint16_t id = 0;
    uint8_t comando = 0;
    uint8_t dados[MESH_MAX_DADOS];
    size_t n = 0;
};

// Junta os bytes da serial em quadros. Se dois quadros chegarem colados (sem a pausa), tenta
// separar pelo CRC.
class LeitorMesh {
public:
    explicit LeitorMesh(uint32_t pausaMs = 10) : pausaMs_(pausaMs) {}
    void definirPausa(uint32_t ms) { pausaMs_ = ms; }
    void byte(uint8_t b, uint32_t agoraMs);
    // Fecha o quadro quando a linha ficou parada; devolve true com um quadro válido em `q`.
    bool quadro(uint32_t agoraMs, QuadroMesh& q);
    void limpar() { n_ = 0; pendente_ = 0; }
    uint32_t descartados() const { return descartados_; }

private:
    bool separar(QuadroMesh& q);
    uint8_t buf_[2 * MESH_MAX_QUADRO];
    size_t n_ = 0;
    size_t pendente_ = 0;  // segundo quadro de uma dupla colada, à espera de ser entregue
    uint32_t ultimoMs_ = 0;
    uint32_t pausaMs_;
    uint32_t descartados_ = 0;
};

bool decodificarQuadroMesh(const uint8_t* b, size_t n, QuadroMesh& q);

}  // namespace lora
}  // namespace siir
