#include "perfil.h"

#include <math.h>

namespace siir {
namespace lora {

namespace {

const PerfilRadio PERFIS[NUM_PERFIS] = {
    {2, 7, 1, 232, "rapido"},
    {2, 9, 1, 232, "normal"},
    {2, 11, 1, 232, "longo"},
    {0, 10, 1, 136, "maximo"},
};

const size_t CABECALHO_MALHA = 10;  // estimativa do cabeçalho interno do LoRaMESH
const uint32_t PREAMBULO = 8;

}  // namespace

const PerfilRadio& perfilRadio(uint8_t indice) { return PERFIS[indice < NUM_PERFIS ? indice : PERFIL_PADRAO]; }

uint32_t tempoNoArMs(const PerfilRadio& p, size_t bytes) {
    const double bwHz = p.bw == 2 ? 500000.0 : (p.bw == 1 ? 250000.0 : 125000.0);
    const double tSimb = static_cast<double>(1u << p.sf) / bwHz;  // segundos
    const int de = tSimb > 0.016 ? 1 : 0;                          // otimização de taxa baixa
    const double pl = static_cast<double>(bytes + CABECALHO_MALHA);
    const double num = 8.0 * pl - 4.0 * p.sf + 28.0 + 16.0;
    double simbolos = ceil(num / (4.0 * (p.sf - 2 * de))) * (p.cr + 4);
    if (simbolos < 0) simbolos = 0;
    const double total = (PREAMBULO + 4.25 + 8.0 + simbolos) * tSimb;
    return static_cast<uint32_t>(ceil(total * 1000.0));
}

uint32_t ritmoEnvioMs(const PerfilRadio& p) {
    const uint32_t serial = static_cast<uint32_t>((p.carga + 5) * 10000UL / BAUD_MODULO) + 1;
    return serial + tempoNoArMs(p, p.carga) * 5 / 4 + 50;
}

uint32_t esperaConfirmaMs(const PerfilRadio& p) { return 2 * ritmoEnvioMs(p) + 1500; }

}  // namespace lora
}  // namespace siir
