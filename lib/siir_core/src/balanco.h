// Balanço hídrico de um setor, baseado em manejo_irrigacao.py do siir.
//
// Diferenças em relação ao siir (especificação funcional v0):
//  - Kc e coeficiente de localização (Kl) entram por dia, em vez de Kc fixo em 1;
//  - a intensidade de aplicação é calculada pelo setor, em mm/h;
//  - o solo NÃO é enchido automaticamente quando o dia pede irrigação: quem
//    controla a irrigação chama creditarIrrigacao() com o tempo realmente aplicado;
//  - modo turno fixo, além do gatilho por CRA;
//  - chuva abaixo da chuva mínima efetiva não entra no balanço.
#pragma once

namespace siir {

struct ParametrosSolo {
    double capacidadeCampo = 0.0;    // CC, % em peso
    double pontoMurcha = 0.0;        // PMP, % em peso
    double densidade = 0.0;          // ds, g/cm³
    double profundidadeRaiz = 0.0;   // z, cm
    double fatorF = 0.5;             // f, fração da CTA que pode ser consumida
};

// Capacidade total de água (CTA), em mm.
double capacidadeTotalAgua(const ParametrosSolo& s);
// Capacidade real de água (CRA = CTA * f), em mm.
double capacidadeRealAgua(const ParametrosSolo& s);

// Intensidade de aplicação em mm/h a partir da vazão do emissor (L/h),
// emissores por planta e espaçamentos entre linhas e entre plantas (m).
double intensidadeAplicacao(double vazaoEmissorLh, double emissoresPorPlanta,
                            double espacamentoLinhasM, double espacamentoPlantasM);

// Coeficiente de localização pela porcentagem de área molhada (Keller e Karmeli):
// Kl = 0,1 * sqrt(PAM), limitado a 1. A validar com a UFV (pendência D6).
double coeficienteLocalizacao(double porcentagemAreaMolhada);

enum class ModoManejo { Gatilho, TurnoFixo };

struct ParametrosSetor {
    ParametrosSolo solo;
    double eficiencia = 0.9;            // Ei, 0 a 1
    double intensidadeMmH = 1.0;        // Ia, mm/h
    double tempoMaximoMin = 0.0;        // 0 = sem limite
    ModoManejo modo = ModoManejo::Gatilho;
    int intervaloTurnoDias = 1;         // só no turno fixo
    double chuvaMinimaMm = 0.0;         // abaixo disso a chuva é ignorada
};

struct ResultadoDia {
    double ks = 0.0;               // coeficiente de umidade do solo
    double etc = 0.0;              // mm
    double chuvaEfetiva = 0.0;     // mm
    double laa = 0.0;              // lâmina atual depois do dia, mm
    double irn = 0.0;              // irrigação real necessária, mm
    double itn = 0.0;              // irrigação total necessária (bruta), mm
    double tempoCalculadoMin = 0.0;  // tempo para repor a ITN, sem limite
    double tempoMin = 0.0;           // tempo a aplicar (0 se não irriga)
    bool irrigar = false;
    bool limitadoPeloMaximo = false; // o excedente é descartado (D9)
};

class BalancoHidrico {
public:
    // laaInicialMm < 0 começa com o solo cheio (LAA = CTA).
    explicit BalancoHidrico(const ParametrosSetor& p, double laaInicialMm = -1.0);

    // Fecha o dia: desconta ETc, soma a chuva efetiva e decide a irrigação.
    ResultadoDia fecharDia(double eto, double kc, double kl, double chuvaMm);

    // Credita a água aplicada. Use o tempo realmente irrigado (cortes por
    // máximo, chuva, falha ou queda de energia creditam só o que foi feito).
    // Retorna a lâmina líquida creditada, em mm.
    double creditarIrrigacao(double minutosAplicados);

    double laa() const { return laa_; }
    double cta() const { return cta_; }
    double cra() const { return cra_; }
    int diasDesdeIrrigacao() const { return diasDesdeIrrigacao_; }

    // Restauração do estado salvo na FRAM.
    void restaurar(double laaMm, int diasDesdeIrrigacao);
    // Instalação ou parada longa: solo cheio (D12).
    void reiniciarSoloCheio();

    const ParametrosSetor& parametros() const { return p_; }

private:
    ParametrosSetor p_;
    double cta_;
    double cra_;
    double laa_;
    int diasDesdeIrrigacao_ = 0;
};

}  // namespace siir
