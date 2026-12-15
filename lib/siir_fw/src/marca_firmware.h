// Marca de identificação gravada em todo firmware:  SIIR-FW|<placa>|<versão>|
//
// A atualização (Wi-Fi ou página) procura a marca no arquivo .bin enquanto ele chega e só
// ativa o arquivo se a placa for a mesma deste controlador: um firmware de outra placa tem
// outros pinos e outra lógica de saídas e poderia ligar bombas ou válvulas erradas.
// A mesma leitura mostra a versão guardada na outra área de programa (versão anterior).
#pragma once

#include <stddef.h>
#include <stdint.h>

#define SIIR_MARCA_PREFIXO "SIIR-FW|"

namespace siir {

class LeitorMarca {
public:
    static const size_t MAX_CAMPO = 16;  // placa e versão: até 15 caracteres

    LeitorMarca() { reiniciar(); }
    void reiniciar();
    // Lê mais um pedaço do arquivo (a marca pode chegar partida entre dois pedaços).
    // Devolve true quando a marca já foi encontrada; depois disso ignora o resto.
    bool alimentar(const uint8_t* dados, size_t n);
    bool achou() const { return achou_; }
    const char* placa() const { return placa_; }
    const char* versao() const { return versao_; }

private:
    void ler(uint8_t c);
    uint8_t casados_;  // letras do prefixo já encontradas
    uint8_t campo_;    // 0: procurando o prefixo, 1: lendo a placa, 2: lendo a versão
    uint8_t n_;
    bool achou_;
    char placa_[MAX_CAMPO];
    char versao_[MAX_CAMPO];
};

}  // namespace siir
