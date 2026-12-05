#include "kc.h"

namespace siir {

double kcCafe(const TabelaKc& t, int idadeMeses, int mes) {
    if (mes < 1) mes = 1;
    if (mes > 12) mes = 12;
    int faixa = TabelaKc::FAIXAS - 1;
    for (int i = 0; i < TabelaKc::FAIXAS; ++i) {
        if (idadeMeses <= t.idadeMaxMeses[i]) {
            faixa = i;
            break;
        }
    }
    return t.valores[faixa][mes - 1];
}

int idadeEmMeses(int anoPlantio, int mesPlantio, int ano, int mes) {
    int meses = (ano - anoPlantio) * 12 + (mes - mesPlantio);
    return meses < 0 ? 0 : meses;
}

}  // namespace siir
