#include "clima_acum.h"

#include "datas.h"

namespace siir {

static const int AMOSTRAS_MINIMAS = 60;
static const int MAX_N_MEDIA = 60;  // a média mensal pesa no máximo 60 dias

void novoDiaClima(AcumuladorClima& a, uint32_t data) {
    a.data = data;
    a.nTemp = 0;
    a.nUr = 0;
    a.tmin = 99.0f;
    a.tmax = -99.0f;
    a.somaUr = 0.0f;
    a.chuvaMm = 0.0f;
}

void amostrarClima(AcumuladorClima& a, const LeituraClima& l) {
    bool temTemp = false;
    double t = 0.0;
    bool reserva = false;
    if (l.tempOk) {
        temTemp = true;
        t = l.temp;
    } else if (l.tempReservaOk) {
        temTemp = true;
        t = l.tempReserva;
        reserva = true;
    }

    if (temTemp) {
        if (a.nTemp == 0 || t < a.tmin) a.tmin = static_cast<float>(t);
        if (a.nTemp == 0 || t > a.tmax) a.tmax = static_cast<float>(t);
        if (a.nTemp < 0xFFFF) ++a.nTemp;
        a.minutosSemTemp = 0;
        a.horaSomaTemp += static_cast<float>(t);
        ++a.horaNTemp;
        if (reserva) a.horaUsouReserva = 1;
    } else if (a.minutosSemTemp < 0xFFFF) {
        ++a.minutosSemTemp;
    }

    if (l.urOk && l.ur >= 0.0 && l.ur <= 100.0) {
        a.somaUr += static_cast<float>(l.ur);
        if (a.nUr < 0xFFFF) ++a.nUr;
        a.minutosSemUr = 0;
        a.horaSomaUr += static_cast<float>(l.ur);
        ++a.horaNUr;
    } else if (a.minutosSemUr < 0xFFFF) {
        ++a.minutosSemUr;
    }
}

void somarChuva(AcumuladorClima& a, double mm) {
    if (mm <= 0.0) return;
    a.chuvaMm += static_cast<float>(mm);
    a.horaChuva += static_cast<float>(mm);
    a.chuvaMinuto[a.idxMinuto % 60] += static_cast<float>(mm);
}

void avancarMinutoChuva(AcumuladorClima& a) {
    a.idxMinuto = static_cast<uint8_t>((a.idxMinuto + 1) % 60);
    a.chuvaMinuto[a.idxMinuto] = 0.0f;
}

double chuvaUltimaHora(const AcumuladorClima& a) {
    double s = 0.0;
    for (int i = 0; i < 60; ++i) s += a.chuvaMinuto[i];
    return s;
}

ClimaDia climaDoDia(const AcumuladorClima& a) {
    ClimaDia c;
    int ano, mes, dia;
    dataDeCompacta(a.data, ano, mes, dia);
    c.dia = dia;
    c.mes = mes;
    c.temTemperatura = a.nTemp >= AMOSTRAS_MINIMAS;
    c.tmin = a.tmin;
    c.tmax = a.tmax;
    c.temUr = a.nUr >= AMOSTRAS_MINIMAS;
    c.urMedia = a.nUr > 0 ? a.somaUr / a.nUr : 0.0;
    return c;
}

void atualizarMediaMensal(EstadoOperacao& e, int mes, double eto) {
    if (mes < 1 || mes > 12) return;
    const int i = mes - 1;
    const int n = e.etoNMes[i];
    e.etoMediaMes[i] = static_cast<float>((e.etoMediaMes[i] * n + eto) / (n + 1));
    if (n < MAX_N_MEDIA) e.etoNMes[i] = static_cast<uint16_t>(n + 1);
}

double mediaMensal(const EstadoOperacao& e, int mes) {
    if (mes < 1 || mes > 12) return -1.0;
    return e.etoNMes[mes - 1] > 0 ? e.etoMediaMes[mes - 1] : -1.0;
}

}  // namespace siir
