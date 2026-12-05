#include "solar.h"

#include <cmath>

namespace siir {

namespace {
constexpr double PI = 3.14159265358979323846;
inline double grausParaRad(double g) { return g * PI / 180.0; }
inline double radParaGraus(double r) { return r * 180.0 / PI; }

double declinacaoSolar(int dj) {
    return 23.45 * std::sin(grausParaRad((360.0 / 365.0) * (284.0 + dj)));
}

double distanciaRelativa(int dj) {
    return 1.0 + 0.033 * std::cos(grausParaRad(dj * 360.0 / 365.0));
}

// Ângulo horário do pôr do sol, em graus.
double anguloPorDoSol(double latitude, int dj) {
    double x = -std::tan(grausParaRad(latitude)) * std::tan(grausParaRad(declinacaoSolar(dj)));
    if (x > 1.0) x = 1.0;    // só fora dos trópicos; no ES nunca acontece
    if (x < -1.0) x = -1.0;
    return radParaGraus(std::acos(x));
}
}  // namespace

int diaJulianoSiir(int dia, int mes) {
    return static_cast<int>(((mes - 1) * 30.4) + dia);
}

double radiacaoExtraterrestre(int dia, int mes, double latitude) {
    const int dj = diaJulianoSiir(dia, mes);
    const double dec = declinacaoSolar(dj);
    const double hn = anguloPorDoSol(latitude, dj);
    return 37.6 * distanciaRelativa(dj) *
           ((PI / 180.0 * hn * std::sin(grausParaRad(latitude)) * std::sin(grausParaRad(dec))) +
            (std::cos(grausParaRad(latitude)) * std::cos(grausParaRad(dec)) *
             std::sin(grausParaRad(hn))));
}

}  // namespace siir
