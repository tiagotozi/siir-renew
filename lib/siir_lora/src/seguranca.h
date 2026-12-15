// Quadro seguro do SIIR, dentro dos dados de um comando de aplicação do LoRaMESH:
//
//   tipo (1) | rede (2) | origem (2) | destino (2) | contador (4) | texto cifrado | etiqueta (8)
//
// O cabeçalho vai às claras e é autenticado junto com o texto (AES-128-CCM). O nonce é
// rede | origem | destino | contador | tipo | 00 00: cada remetente usa cada contador uma vez só,
// e o receptor recusa contador repetido ou antigo (janela anti-repetição). Um quadro gravado e
// reenviado depois, ou endereçado a outro controlador, é recusado.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "aes128.h"
#include "ccm.h"

namespace siir {
namespace lora {

static const size_t TAM_CABECALHO = 11;
static const size_t TAM_SOBRECARGA = TAM_CABECALHO + CCM_TAG;  // 19 bytes por quadro
static const uint8_t VERSAO_QUADRO = 1;

enum class TipoQuadro : uint8_t {
    Sinal = 1,      // resumo do controlador, sem confirmação
    Fragmento = 2,  // pedaço de uma mensagem confiável
    Confirma = 3,   // confirmação dos fragmentos recebidos
};

struct Cabecalho {
    TipoQuadro tipo = TipoQuadro::Sinal;
    uint16_t rede = 0;
    uint16_t origem = 0;
    uint16_t destino = 0;
    uint32_t contador = 0;
};

// Fecha um quadro em `saida`; devolve o tamanho (ou 0 se não couber em `max`).
size_t selarQuadro(const Aes128& aes, const Cabecalho& c, const uint8_t* texto, size_t n, uint8_t* saida,
                   size_t max);

// Lê só o cabeçalho (às claras), para achar a chave/janela do remetente antes de abrir.
bool lerCabecalho(const uint8_t* q, size_t n, Cabecalho& c);

// Confere e abre um quadro; `texto` precisa de n - TAM_SOBRECARGA bytes.
bool abrirQuadro(const Aes128& aes, const uint8_t* q, size_t n, Cabecalho& c, uint8_t* texto, size_t& nTexto);

// Janela anti-repetição de um remetente: aceita contador novo, ou até 32 atrasados ainda não
// vistos (a malha pode trocar a ordem). Só chame depois de a etiqueta conferir.
class JanelaRepeticao {
public:
    // Depois de reiniciar não se sabe o que já foi visto: só valem contadores maiores.
    void reiniciar(uint32_t ultimo) {
        ultimo_ = ultimo;
        mapa_ = 0xFFFFFFFFu;
        iniciada_ = ultimo != 0;
    }
    bool aceitar(uint32_t contador);
    uint32_t ultimo() const { return ultimo_; }
    bool iniciada() const { return iniciada_; }

private:
    uint32_t ultimo_ = 0;
    uint32_t mapa_ = 0;  // bit i: contador (ultimo - 1 - i) já visto
    bool iniciada_ = false;
};

}  // namespace lora
}  // namespace siir
