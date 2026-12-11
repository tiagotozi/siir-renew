// Acúmulo dos dados de clima do dia, minuto a minuto.
#pragma once

#include "estado.h"
#include "eto.h"
#include "hal.h"

namespace siir {

// Zera o acumulador para um novo dia, preservando a janela de chuva da última hora.
void novoDiaClima(AcumuladorClima& a, uint32_t data);

// Uma amostra por minuto. Usa a temperatura principal; sem ela, a reserva.
void amostrarClima(AcumuladorClima& a, const LeituraClima& l);

// Soma chuva (mm) ao dia, à hora corrente e ao minuto corrente da janela de 1 h.
void somarChuva(AcumuladorClima& a, double mm);

// Avança a janela de chuva de 1 h em um minuto.
void avancarMinutoChuva(AcumuladorClima& a);

double chuvaUltimaHora(const AcumuladorClima& a);

// Dados do dia para o cálculo de ETo. Exige pelo menos 60 amostras válidas
// (uma hora) para considerar a temperatura ou a UR do dia.
ClimaDia climaDoDia(const AcumuladorClima& a);

// Média de ETo de um mês, usada quando não há temperatura (H3).
void atualizarMediaMensal(EstadoOperacao& e, int mes, double eto);
double mediaMensal(const EstadoOperacao& e, int mes);  // -1 se não houver

}  // namespace siir
