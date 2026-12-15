// Perfis de rádio do LoRaMESH usados pelo SIIR (largura de banda, SF, taxa de código 4/5) e
// o ritmo de envio que cada um aguenta. Todos os rádios da rede usam o mesmo perfil.
//
//   0 rápido   500 kHz SF7   21,9 kbps  até ~2 km com visada
//   1 normal   500 kHz SF9    7,0 kbps  padrão
//   2 longo    500 kHz SF11   2,1 kbps
//   3 máximo   125 kHz SF10   1,0 kbps  pacotes menores (141 bytes)
//
// A serial do módulo fica nos 9600 bps de fábrica (a troca de velocidade não compensa o risco
// de perder o módulo numa configuração errada): ela entra no ritmo.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace siir {
namespace lora {

struct PerfilRadio {
    uint8_t bw;      // código do módulo: 0 = 125 kHz, 1 = 250 kHz, 2 = 500 kHz
    uint8_t sf;      // 7..12
    uint8_t cr;      // 1 = 4/5
    uint16_t carga;  // dados por comando de aplicação neste perfil
    const char* nome;
};

static const uint8_t NUM_PERFIS = 4;
static const uint8_t PERFIL_PADRAO = 1;
static const uint32_t BAUD_MODULO = 9600;

const PerfilRadio& perfilRadio(uint8_t indice);
uint32_t tempoNoArMs(const PerfilRadio& p, size_t bytes);
// Intervalo entre dois quadros cheios: serial do módulo + tempo no ar com folga.
uint32_t ritmoEnvioMs(const PerfilRadio& p);
// Quanto esperar pela confirmação depois do último fragmento de uma rajada.
uint32_t esperaConfirmaMs(const PerfilRadio& p);

}  // namespace lora
}  // namespace siir
