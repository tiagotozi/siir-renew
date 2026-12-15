// Versão do firmware. Mude aqui a cada versão publicada: tools/empacotar_versao.py e a
// publicação no GitHub conferem que o número do arquivo bate com este.
#pragma once

#include "placa.h"

#define SIIR_VERSAO "0.5.0"

// Tipo de placa gravado no firmware: a atualização recusa arquivo de outra placa (outros
// pinos e outra lógica de saídas: um firmware trocado poderia ligar a saída errada).
#if PLACA_PROPRIA
#define SIIR_PLACA "campo"
#else
#define SIIR_PLACA "bancada"
#endif
