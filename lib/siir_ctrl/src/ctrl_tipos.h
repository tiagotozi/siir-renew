// Constantes e tipos comuns da lógica de controle.
// Tudo aqui é independente de hardware e compila em C++11 (ESP32 e PC).
#pragma once

#include <stdint.h>

namespace siir {

// Limites da v0 (especificação, seções "Escopo" e "Saídas").
static const int MAX_SETORES = 24;
static const int MAX_TANQUES = 3;
static const int MAX_APLICACOES = 48;
static const int MAX_ITENS_FILA = 32;   // 24 setores + irrigações manuais
static const int MAX_SAIDAS = 48;       // placa base (33) + expansão

// Saídas PADRÃO das funções auxiliares (índice 0 = S1). Todas são configuráveis no
// cadastro (ConfigGeral); com uma só placa de relés, use por exemplo S9..S16.
static const int SAIDA_BOMBA = 24;          // S25
static const int SAIDA_INJETORA = 25;       // S26
static const int SAIDA_TANQUE_0 = 26;       // S27..S29
static const int SAIDA_AGITADOR_0 = 29;     // S30..S32
static const int SAIDA_RETROLAVAGEM = 32;   // S33

// Conjunto de saídas ligadas (bit n = saída n).
typedef uint64_t Saidas;

inline bool saidaLigada(Saidas s, int n) { return (s >> n) & 1ULL; }
inline void ligarSaida(Saidas& s, int n) {
    if (n >= 0 && n < MAX_SAIDAS) s |= (1ULL << n);
}
inline void desligarSaida(Saidas& s, int n) {
    if (n >= 0 && n < MAX_SAIDAS) s &= ~(1ULL << n);
}

}  // namespace siir
