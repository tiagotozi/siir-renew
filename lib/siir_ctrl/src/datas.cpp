#include "datas.h"

namespace siir {

int32_t diasDesdeEpoch(int ano, int mes, int dia) {
    ano -= mes <= 2 ? 1 : 0;
    const int32_t era = (ano >= 0 ? ano : ano - 399) / 400;
    const uint32_t yoe = static_cast<uint32_t>(ano - era * 400);
    const uint32_t doy = (153 * (mes + (mes > 2 ? -3 : 9)) + 2) / 5 + dia - 1;
    const uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int32_t>(doe) - 719468;
}

void dataDeDias(int32_t z, int& ano, int& mes, int& dia) {
    z += 719468;
    const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    const uint32_t doe = static_cast<uint32_t>(z - era * 146097);
    const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int32_t y = static_cast<int32_t>(yoe) + era * 400;
    const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const uint32_t mp = (5 * doy + 2) / 153;
    dia = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    mes = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    ano = static_cast<int>(y + (mes <= 2 ? 1 : 0));
}

uint32_t paraEpoch(const DataHora& d) {
    const int32_t dias = diasDesdeEpoch(d.ano, d.mes, d.dia);
    return static_cast<uint32_t>(dias) * 86400UL + d.hora * 3600UL + d.minuto * 60UL + d.segundo;
}

DataHora deEpoch(uint32_t epoch) {
    DataHora d;
    const int32_t dias = static_cast<int32_t>(epoch / 86400UL);
    uint32_t resto = epoch % 86400UL;
    dataDeDias(dias, d.ano, d.mes, d.dia);
    d.hora = static_cast<int>(resto / 3600);
    resto %= 3600;
    d.minuto = static_cast<int>(resto / 60);
    d.segundo = static_cast<int>(resto % 60);
    return d;
}

uint32_t dataCompacta(int ano, int mes, int dia) {
    return static_cast<uint32_t>(ano) * 10000UL + static_cast<uint32_t>(mes) * 100UL +
           static_cast<uint32_t>(dia);
}

uint32_t dataCompactaDeEpoch(uint32_t epoch) {
    DataHora d = deEpoch(epoch);
    return dataCompacta(d.ano, d.mes, d.dia);
}

void dataDeCompacta(uint32_t v, int& ano, int& mes, int& dia) {
    ano = static_cast<int>(v / 10000UL);
    mes = static_cast<int>((v / 100UL) % 100UL);
    dia = static_cast<int>(v % 100UL);
}

int32_t diferencaDias(uint32_t a, uint32_t b) {
    int aa, am, ad, ba, bm, bd;
    dataDeCompacta(a, aa, am, ad);
    dataDeCompacta(b, ba, bm, bd);
    return diasDesdeEpoch(ba, bm, bd) - diasDesdeEpoch(aa, am, ad);
}

uint32_t somarDias(uint32_t v, int32_t n) {
    int a, m, d;
    dataDeCompacta(v, a, m, d);
    dataDeDias(diasDesdeEpoch(a, m, d) + n, a, m, d);
    return dataCompacta(a, m, d);
}

}  // namespace siir
