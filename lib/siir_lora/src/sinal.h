// "Sinal de vida" do controlador para a ponte: resumo curto e binário, que cabe num quadro de
// qualquer perfil e sai sem confirmação a cada poucos minutos (e logo que algo muda).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace siir {
namespace lora {

static const uint8_t SINAL_RELOGIO_OK = 0x01;
static const uint8_t SINAL_MEMORIA_OK = 0x02;
static const uint8_t SINAL_EMERGENCIA = 0x04;
static const uint8_t SINAL_MODO_MANUAL = 0x08;
static const uint8_t SINAL_BOMBA = 0x10;
static const uint8_t SINAL_SAIDAS_OK = 0x20;
static const uint8_t SINAL_REMOTO_VER = 0x40;       // o controlador aceita consultas pela internet
static const uint8_t SINAL_REMOTO_COMANDO = 0x80;   // e comandos

struct Sinal {
    uint8_t versao[3] = {0, 0, 0};   // firmware do controlador
    uint8_t estadoFila = 0;          // EstadoFila
    uint8_t setor = 0xFF;            // setor em andamento (0xFF: nenhum)
    uint8_t fase = 0;                // FaseItem
    uint16_t restanteMin = 0;        // até o fim da fila
    uint8_t pressaoDeciBar = 0xFF;   // 0xFF: sem leitura
    uint32_t alarmes = 0;            // bit i: alarme de código i ativo
    uint32_t versaoCadastro = 0;     // muda quando o cadastro muda (a ponte refaz o cache)
    uint32_t epoch = 0;              // hora local do controlador
    uint8_t marcas = 0;              // SINAL_*
    char nome[33] = "";              // nome da propriedade (cortado se não couber)
};

size_t codificarSinal(const Sinal& s, uint8_t* b, size_t max);
bool decodificarSinal(const uint8_t* b, size_t n, Sinal& s);

}  // namespace lora
}  // namespace siir
