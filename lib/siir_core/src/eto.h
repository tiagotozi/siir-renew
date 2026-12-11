// Evapotranspiração de referência (ETo), em mm/dia.
#pragma once

namespace siir {

// Rede neural do siir (Lucas / UFV). Entradas: Tmax e Tmin em °C, UR média em %,
// Ra em MJ/m²/dia. Reproduz RedeNeural_Lucas/neural_network_eto.py.
double etoRedeNeural(double tmax, double tmin, double urMedia, double ra);

// Hargreaves-Samani (FAO-56, eq. 52), só com temperatura. Ra em MJ/m²/dia.
double etoHargreaves(double tmax, double tmin, double ra);

enum class MetodoEto { RedeNeural, Hargreaves, MediaMensal, Indisponivel, Referencia };

// Dados de clima fechados de um dia.
struct ClimaDia {
    int dia = 1;
    int mes = 1;
    bool temTemperatura = false;
    double tmin = 0.0;
    double tmax = 0.0;
    bool temUr = false;
    double urMedia = 0.0;
};

struct EtoResultado {
    double valor = 0.0;   // mm/dia, nunca negativo
    MetodoEto metodo = MetodoEto::Indisponivel;
};

// Escolhe o método conforme os sensores (especificação, seção "Cálculo da demanda"):
// rede neural com temperatura e UR válidas; Hargreaves sem UR; média do mês sem
// temperatura válida (mediaMensal < 0 = sem média gravada).
EtoResultado calcularEto(const ClimaDia& clima, double latitudeGraus, double mediaMensal);

}  // namespace siir
