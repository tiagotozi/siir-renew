// Datas e horas locais. O relógio (DS3231) guarda a hora local do produtor;
// "epoch local" = segundos desde 1970-01-01 00:00 na hora local (sem fuso).
#pragma once

#include <stdint.h>

namespace siir {

struct DataHora {
    int ano = 1970;
    int mes = 1;
    int dia = 1;
    int hora = 0;
    int minuto = 0;
    int segundo = 0;
};

// Dias desde 1970-01-01 para uma data do calendário (algoritmo de H. Hinnant).
int32_t diasDesdeEpoch(int ano, int mes, int dia);
void dataDeDias(int32_t dias, int& ano, int& mes, int& dia);

uint32_t paraEpoch(const DataHora& d);
DataHora deEpoch(uint32_t epoch);

// Data compacta AAAAMMDD (ex.: 20261211). 0 = sem data.
uint32_t dataCompacta(int ano, int mes, int dia);
uint32_t dataCompactaDeEpoch(uint32_t epoch);
void dataDeCompacta(uint32_t aaaammdd, int& ano, int& mes, int& dia);
// Diferença em dias (b - a) entre duas datas compactas.
int32_t diferencaDias(uint32_t a, uint32_t b);
// Soma n dias a uma data compacta.
uint32_t somarDias(uint32_t aaaammdd, int32_t n);

// Primeiro epoch considerado válido (2024-01-01). Antes disso o relógio perdeu a hora.
static const uint32_t EPOCH_MINIMO_VALIDO = 1704067200UL;

}  // namespace siir
