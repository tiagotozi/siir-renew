#include "balanco.h"

#include <cmath>

namespace siir {

double capacidadeTotalAgua(const ParametrosSolo& s) {
    return ((s.capacidadeCampo - s.pontoMurcha) / 10.0) * s.densidade * s.profundidadeRaiz;
}

double capacidadeRealAgua(const ParametrosSolo& s) {
    return capacidadeTotalAgua(s) * s.fatorF;
}

double intensidadeAplicacao(double q, double n, double ee, double ep) {
    const double area = ee * ep;
    if (area <= 0.0) return 0.0;
    return (q * n) / area;  // (L/h) / m² = mm/h
}

double coeficienteLocalizacao(double pam) {
    if (pam <= 0.0) return 0.0;
    double kl = 0.1 * std::sqrt(pam);
    return kl > 1.0 ? 1.0 : kl;
}

BalancoHidrico::BalancoHidrico(const ParametrosSetor& p, double laaInicial)
    : p_(p), cta_(capacidadeTotalAgua(p.solo)), cra_(capacidadeRealAgua(p.solo)) {
    laa_ = (laaInicial < 0.0) ? cta_ : (laaInicial > cta_ ? cta_ : laaInicial);
}

ResultadoDia BalancoHidrico::fecharDia(double eto, double kc, double kl, double chuva) {
    ResultadoDia r;

    // Ks logarítmico, calculado com a lâmina do início do dia (como no siir).
    r.ks = (cta_ > 0.0) ? std::log(laa_ + 1.0) / std::log(cta_ + 1.0) : 0.0;
    r.etc = eto * kc * r.ks * kl;
    r.chuvaEfetiva = (chuva >= p_.chuvaMinimaMm) ? chuva : 0.0;

    double laa = laa_ - r.etc + r.chuvaEfetiva;
    if (laa > cta_) laa = cta_;
    if (laa < 0.0) laa = 0.0;
    laa_ = laa;
    diasDesdeIrrigacao_ += 1;

    r.laa = laa_;
    r.irn = cta_ - laa_;

    if (p_.modo == ModoManejo::Gatilho) {
        r.irrigar = laa_ < (cta_ - cra_);
    } else {
        const int n = p_.intervaloTurnoDias < 1 ? 1 : p_.intervaloTurnoDias;
        r.irrigar = diasDesdeIrrigacao_ >= n && r.irn > 0.0;
    }

    r.itn = (p_.eficiencia > 0.0) ? r.irn / p_.eficiencia : 0.0;
    r.tempoCalculadoMin = (p_.intensidadeMmH > 0.0) ? r.itn / p_.intensidadeMmH * 60.0 : 0.0;

    if (r.irrigar) {
        r.tempoMin = r.tempoCalculadoMin;
        if (p_.tempoMaximoMin > 0.0 && r.tempoMin > p_.tempoMaximoMin) {
            r.tempoMin = p_.tempoMaximoMin;
            r.limitadoPeloMaximo = true;
        }
    }
    return r;
}

double BalancoHidrico::creditarIrrigacao(double minutos) {
    if (minutos <= 0.0) return 0.0;
    double liquida = minutos / 60.0 * p_.intensidadeMmH * p_.eficiencia;
    const double espaco = cta_ - laa_;
    if (liquida > espaco) liquida = espaco;
    laa_ += liquida;
    if (laa_ > cta_) laa_ = cta_;
    diasDesdeIrrigacao_ = 0;
    return liquida;
}

void BalancoHidrico::restaurar(double laaMm, int dias) {
    laa_ = laaMm < 0.0 ? 0.0 : (laaMm > cta_ ? cta_ : laaMm);
    diasDesdeIrrigacao_ = dias < 0 ? 0 : dias;
}

void BalancoHidrico::reiniciarSoloCheio() {
    laa_ = cta_;
    diasDesdeIrrigacao_ = 0;
}

}  // namespace siir
