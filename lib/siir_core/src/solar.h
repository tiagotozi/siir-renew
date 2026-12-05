// Radiação extraterrestre (Ra), igual ao siir (RedeNeural_Lucas/calcula_ra.py).
#pragma once

namespace siir {

// Dia do ano como o siir calcula: int((mes - 1) * 30.4 + dia).
// É uma aproximação, mantida de propósito porque a rede neural foi usada com ela.
int diaJulianoSiir(int dia, int mes);

// Ra em MJ/m²/dia. Latitude em graus decimais (sul negativo).
double radiacaoExtraterrestre(int dia, int mes, double latitudeGraus);

}  // namespace siir
