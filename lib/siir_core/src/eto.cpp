#include "eto.h"

#include <cmath>

#include "eto_nn_weights.h"
#include "solar.h"

namespace siir {

double etoRedeNeural(double tmax, double tmin, double urMedia, double ra) {
    // Padronização com as médias e variâncias usadas no treino.
    double entrada[5] = {
        -1.0,  // bias: os pesos foram obtidos com esta constante em -1
        (tmax - 30.2432) / std::sqrt(21.3788),
        (tmin - 19.4784) / std::sqrt(19.8623),
        (urMedia - 73.7135) / std::sqrt(195.1282),
        (ra - 34.8822) / std::sqrt(29.0553),
    };

    double h1[51];
    h1[0] = -1.0;
    for (int i = 0; i < 50; ++i) {
        double s = 0.0;
        for (int j = 0; j < 5; ++j) s += nn::W0[i][j] * entrada[j];
        h1[i + 1] = std::tanh(s);
    }

    double h2[51];
    h2[0] = -1.0;
    for (int i = 0; i < 50; ++i) {
        double s = 0.0;
        for (int j = 0; j < 51; ++j) s += nn::W1[i][j] * h1[j];
        h2[i + 1] = std::tanh(s);
    }

    double saida = 0.0;
    for (int j = 0; j < 51; ++j) saida += nn::W2[0][j] * h2[j];

    // Volta para a escala original (mm/dia).
    return saida * 1.4589 + 4.0031;
}

double etoHargreaves(double tmax, double tmin, double ra) {
    double amplitude = tmax - tmin;
    if (amplitude < 0.0) amplitude = 0.0;
    const double tmed = (tmax + tmin) / 2.0;
    return 0.0023 * 0.408 * ra * (tmed + 17.8) * std::sqrt(amplitude);
}

EtoResultado calcularEto(const ClimaDia& c, double latitude, double mediaMensal) {
    EtoResultado r;
    const bool tempOk = c.temTemperatura && c.tmax >= c.tmin && c.tmin > -10.0 && c.tmax < 50.0;
    const bool urOk = c.temUr && c.urMedia >= 0.0 && c.urMedia <= 100.0;

    if (tempOk) {
        const double ra = radiacaoExtraterrestre(c.dia, c.mes, latitude);
        if (urOk) {
            r.valor = etoRedeNeural(c.tmax, c.tmin, c.urMedia, ra);
            r.metodo = MetodoEto::RedeNeural;
        } else {
            r.valor = etoHargreaves(c.tmax, c.tmin, ra);
            r.metodo = MetodoEto::Hargreaves;
        }
    } else if (mediaMensal >= 0.0) {
        r.valor = mediaMensal;
        r.metodo = MetodoEto::MediaMensal;
    } else {
        r.valor = 0.0;
        r.metodo = MetodoEto::Indisponivel;
    }

    if (r.valor < 0.0) r.valor = 0.0;
    return r;
}

}  // namespace siir
