// Coeficiente de cultura (Kc) do café por idade da lavoura e mês.
//
// PROVISÓRIO: a tabela de Kc do conilon ainda não foi definida (pendência D5).
// Enquanto isso, o padrão é Kc = 1,0 em todas as faixas e meses, que é o que o
// siir usa hoje. Quando a tabela validada chegar, basta preencher os valores.
#pragma once

namespace siir {

struct TabelaKc {
    static constexpr int FAIXAS = 4;
    // Limite superior de idade (meses) de cada faixa; a última vale para o resto.
    int idadeMaxMeses[FAIXAS] = {12, 24, 36, 1200};
    // valores[faixa][mes - 1]
    double valores[FAIXAS][12] = {
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    };
};

double kcCafe(const TabelaKc& tabela, int idadeMeses, int mes);

// Idade em meses entre a data de plantio e a data atual.
int idadeEmMeses(int anoPlantio, int mesPlantio, int ano, int mes);

}  // namespace siir
