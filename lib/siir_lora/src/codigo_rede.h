// Código de pareamento da rede LoRa: tudo o que um controlador precisa para entrar na rede da
// ponte, num texto para copiar e colar (letras e números, sem 0/O e 1/I/L ambíguos):
//
//   SIIR-XXXXXX-XXXXXX-...  (base32 Crockford de: versão, rede, senha do LoRaMESH, perfil,
//                            chave AES-128 e CRC)
//
// Quem tem o código entra na rede: trate como senha.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace siir {
namespace lora {

struct DadosRede {
    uint16_t rede = 0;        // identifica a rede SIIR dentro do quadro
    uint32_t senhaMesh = 0;   // senha do LoRaMESH (também escolhe o canal)
    uint8_t perfil = 1;       // perfil de rádio (perfil.h)
    uint8_t chave[16] = {0};  // chave AES-128 dos quadros
};

static const size_t TAM_CODIGO_REDE = 56;  // com prefixo, traços e terminador

size_t gerarCodigoRede(const DadosRede& d, char* saida, size_t max);
// Aceita minúsculas, espaços e traços; confere o CRC.
bool lerCodigoRede(const char* texto, DadosRede& d);

}  // namespace lora
}  // namespace siir
