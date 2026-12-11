// Montagem da fila do dia (especificação, seção "Agenda do dia").
#pragma once

#include "config.h"
#include "estado.h"

namespace siir {

// Garante que o status de cada posição de aplicação corresponde ao id cadastrado
// (se o produtor trocou a aplicação da posição, o progresso recomeça).
void sincronizarStatusAplicacoes(const Config& c, EstadoOperacao& e);

// Posição da aplicação de fertirrigação a fazer hoje no setor, ou SEM_APLICACAO.
// Escolhe a mais antiga ainda não concluída, com data até hoje e dentro do prazo.
uint8_t aplicacaoDoDia(const Config& c, const EstadoOperacao& e, int setor, uint32_t hoje);

// Monta a fila em e.fila a partir do último dia fechado de cada setor e das
// aplicações de fertirrigação. Retorna o número de itens.
//  1. entram setores ativos com tempo > 0 e os que têm fertirrigação hoje;
//  2. com fertirrigação, o tempo é o maior entre a demanda e avanço + injeção + limpeza;
//  3. ordem: fertirrigação agrupada por tanque, depois os demais em ordem numérica.
int montarFila(const Config& c, EstadoOperacao& e, uint32_t hoje, uint32_t agoraEpoch);

// Item novo de "irrigar agora".
ItemFila itemManual(int setor, uint32_t segundos);

}  // namespace siir
