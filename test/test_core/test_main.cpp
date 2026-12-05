// Testes do núcleo de cálculo (lib/siir_core).
//
// No PC:     pio test -e native
// No ESP32:  pio test -e esp32dev   (placa ligada na USB)
//
// A maior parte compara a portagem em C++ com o siir em Python, dia a dia, usando
// test/test_core/reference_data.h (gerado por tools/gen_reference.py).
#include <unity.h>

#include <cmath>

#include "reference_data.h"
#include "siir_core.h"

using namespace siir;

void setUp() {}
void tearDown() {}

namespace {

ParametrosSetor setorReferencia() {
    ParametrosSetor p;
    p.solo.capacidadeCampo = ref::SOLO_CC;
    p.solo.pontoMurcha = ref::SOLO_PMP;
    p.solo.densidade = ref::SOLO_DS;
    p.solo.profundidadeRaiz = ref::SOLO_Z;
    p.solo.fatorF = ref::SOLO_F;
    p.eficiencia = ref::EI;
    p.intensidadeMmH = ref::IA_MM_H;
    p.tempoMaximoMin = 0.0;  // o siir não tem limite
    p.modo = ModoManejo::Gatilho;
    p.chuvaMinimaMm = 0.0;   // o siir soma toda a chuva
    return p;
}

// Setor simples para os testes de regra: CTA = 60 mm, CRA = 30 mm,
// Ia = 6 mm/h, Ei = 1 (1 min aplica 0,1 mm).
ParametrosSetor setorSimples() {
    ParametrosSetor p;
    p.solo.capacidadeCampo = 30.0;
    p.solo.pontoMurcha = 15.0;
    p.solo.densidade = 1.0;
    p.solo.profundidadeRaiz = 40.0;
    p.solo.fatorF = 0.5;
    p.eficiencia = 1.0;
    p.intensidadeMmH = 6.0;
    return p;
}

}  // namespace

// ---------------------------------------------------------------- referência

void test_ra_igual_ao_siir() {
    for (int i = 0; i < ref::N_DIAS; ++i) {
        const ref::Dia& d = ref::DIAS[i];
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, d.ra, radiacaoExtraterrestre(d.dia, d.mes, ref::LATITUDE));
    }
}

void test_eto_rede_neural_igual_ao_siir() {
    for (int i = 0; i < ref::N_DIAS; ++i) {
        const ref::Dia& d = ref::DIAS[i];
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, d.etoRedeNeural, etoRedeNeural(d.tmax, d.tmin, d.ur, d.ra));
    }
}

void test_eto_hargreaves() {
    for (int i = 0; i < ref::N_DIAS; ++i) {
        const ref::Dia& d = ref::DIAS[i];
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, d.etoHargreaves, etoHargreaves(d.tmax, d.tmin, d.ra));
    }
}

// Cinco anos de balanço dia a dia, no modo equivalente ao siir: gatilho por CRA,
// Kl = 1, sem limite de tempo, toda a chuva conta e a irrigação aplica o tempo todo.
void test_balanco_igual_ao_siir_cinco_anos() {
    BalancoHidrico b(setorReferencia());
    int irrigacoes = 0;
    for (int i = 0; i < ref::N_DIAS; ++i) {
        const ref::Dia& d = ref::DIAS[i];
        ResultadoDia r = b.fecharDia(d.etoRedeNeural, d.kc, 1.0, d.chuva);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, d.ks, r.ks);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, d.etc, r.etc);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, d.laa, r.laa);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, d.irn, r.irn);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, d.itn, r.itn);
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, d.tempoMin, r.tempoCalculadoMin);
        TEST_ASSERT_EQUAL(d.irrigar, r.irrigar);
        if (r.irrigar) {
            ++irrigacoes;
            b.creditarIrrigacao(r.tempoMin);
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, b.cta(), b.laa());
        }
    }
    TEST_ASSERT_TRUE(irrigacoes > 0);
}

// ---------------------------------------------------------------- funções auxiliares

void test_cta_cra() {
    ParametrosSolo s = setorSimples().solo;
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 60.0, capacidadeTotalAgua(s));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 30.0, capacidadeRealAgua(s));
}

void test_intensidade_aplicacao() {
    // 2,3 L/h x 2 emissores em 3,5 m x 1,0 m = 1,3143 mm/h
    TEST_ASSERT_DOUBLE_WITHIN(1e-4, 1.3143, intensidadeAplicacao(2.3, 2, 3.5, 1.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.0, intensidadeAplicacao(2.3, 2, 0.0, 1.0));
}

void test_coeficiente_localizacao() {
    TEST_ASSERT_DOUBLE_WITHIN(1e-4, 0.6325, coeficienteLocalizacao(40));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 1.0, coeficienteLocalizacao(100));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 1.0, coeficienteLocalizacao(150));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.0, coeficienteLocalizacao(0));
}

void test_kc_tabela() {
    TabelaKc t;
    t.valores[0][5] = 0.7;  // faixa até 12 meses, junho
    t.valores[3][5] = 1.2;  // lavoura adulta, junho
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.7, kcCafe(t, 6, 6));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 1.2, kcCafe(t, 60, 6));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 1.0, kcCafe(t, 60, 7));
    TEST_ASSERT_EQUAL_INT(30, idadeEmMeses(2024, 6, 2026, 12));
    TEST_ASSERT_EQUAL_INT(0, idadeEmMeses(2027, 1, 2026, 12));
}

// ---------------------------------------------------------------- escolha do método de ETo

void test_eto_escolhe_metodo_pelos_sensores() {
    ClimaDia c;
    c.dia = 15;
    c.mes = 9;
    c.temTemperatura = true;
    c.tmin = 18.0;
    c.tmax = 31.0;
    c.temUr = true;
    c.urMedia = 65.0;

    EtoResultado r = calcularEto(c, -19.4, 4.0);
    TEST_ASSERT_TRUE(r.metodo == MetodoEto::RedeNeural);

    c.temUr = false;  // sensor de UR falhou (D3)
    r = calcularEto(c, -19.4, 4.0);
    TEST_ASSERT_TRUE(r.metodo == MetodoEto::Hargreaves);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, etoHargreaves(31.0, 18.0, radiacaoExtraterrestre(15, 9, -19.4)), r.valor);

    c.temUr = true;
    c.urMedia = 140.0;  // leitura absurda também conta como falha
    TEST_ASSERT_TRUE(calcularEto(c, -19.4, 4.0).metodo == MetodoEto::Hargreaves);

    c.temTemperatura = false;  // sem temperatura válida (H3)
    r = calcularEto(c, -19.4, 4.0);
    TEST_ASSERT_TRUE(r.metodo == MetodoEto::MediaMensal);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 4.0, r.valor);

    r = calcularEto(c, -19.4, -1.0);  // sem média gravada
    TEST_ASSERT_TRUE(r.metodo == MetodoEto::Indisponivel);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.0, r.valor);
}

// ---------------------------------------------------------------- regras novas da v0

void test_tempo_maximo_descarta_excedente() {
    ParametrosSetor p = setorSimples();
    p.tempoMaximoMin = 60.0;  // 60 min = 6 mm
    BalancoHidrico b(p, 20.0);  // abaixo de CTA - CRA = 30
    ResultadoDia r = b.fecharDia(0.0, 1.0, 1.0, 0.0);
    TEST_ASSERT_TRUE(r.irrigar);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 400.0, r.tempoCalculadoMin);  // 40 mm / 6 mm/h
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 60.0, r.tempoMin);
    TEST_ASSERT_TRUE(r.limitadoPeloMaximo);
    b.creditarIrrigacao(r.tempoMin);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 26.0, b.laa());  // o excedente não vira crédito
}

void test_credito_parcial() {
    BalancoHidrico b(setorSimples(), 20.0);
    ResultadoDia r = b.fecharDia(0.0, 1.0, 1.0, 0.0);
    TEST_ASSERT_TRUE(r.irrigar);
    double creditado = b.creditarIrrigacao(r.tempoMin / 2.0);  // irrigação cortada no meio
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 20.0, creditado);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 40.0, b.laa());
}

void test_credito_nao_passa_da_cta() {
    BalancoHidrico b(setorSimples(), 50.0);
    double creditado = b.creditarIrrigacao(1000.0);  // irrigação extra para fertirrigar
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 10.0, creditado);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 60.0, b.laa());
}

void test_chuva_minima_efetiva() {
    ParametrosSetor p = setorSimples();
    p.chuvaMinimaMm = 3.0;
    BalancoHidrico b(p, 40.0);
    ResultadoDia r = b.fecharDia(0.0, 1.0, 1.0, 2.0);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.0, r.chuvaEfetiva);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 40.0, r.laa);
    r = b.fecharDia(0.0, 1.0, 1.0, 5.0);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 5.0, r.chuvaEfetiva);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 45.0, r.laa);
}

void test_kl_reduz_consumo() {
    BalancoHidrico cheio(setorSimples());
    BalancoHidrico localizado(setorSimples());
    double a = cheio.fecharDia(5.0, 1.0, 1.0, 0.0).etc;
    double b = localizado.fecharDia(5.0, 1.0, coeficienteLocalizacao(40), 0.0).etc;
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 5.0, a);
    TEST_ASSERT_DOUBLE_WITHIN(1e-4, 3.1623, b);
}

void test_turno_fixo() {
    ParametrosSetor p = setorSimples();
    p.modo = ModoManejo::TurnoFixo;
    p.intervaloTurnoDias = 3;
    BalancoHidrico b(p);
    int diasComIrrigacao[10] = {0};
    for (int dia = 1; dia <= 9; ++dia) {
        ResultadoDia r = b.fecharDia(3.0, 1.0, 1.0, 0.0);
        if (r.irrigar) {
            diasComIrrigacao[dia] = 1;
            b.creditarIrrigacao(r.tempoMin);
            TEST_ASSERT_DOUBLE_WITHIN(1e-9, 60.0, b.laa());
        }
    }
    // Irriga nos dias 3, 6 e 9, mesmo sem chegar ao gatilho da CRA.
    for (int dia = 1; dia <= 9; ++dia) {
        TEST_ASSERT_EQUAL_INT(dia % 3 == 0 ? 1 : 0, diasComIrrigacao[dia]);
    }
}

void test_turno_fixo_sem_deficit_nao_irriga() {
    ParametrosSetor p = setorSimples();
    p.modo = ModoManejo::TurnoFixo;
    p.intervaloTurnoDias = 1;
    BalancoHidrico b(p);
    ResultadoDia r = b.fecharDia(3.0, 1.0, 1.0, 10.0);  // chuva repôs tudo
    TEST_ASSERT_FALSE(r.irrigar);
}

void test_restaurar_e_reiniciar() {
    BalancoHidrico b(setorSimples());
    b.restaurar(25.0, 4);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 25.0, b.laa());
    TEST_ASSERT_EQUAL_INT(4, b.diasDesdeIrrigacao());
    b.restaurar(999.0, -2);  // valores fora da faixa são limitados
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 60.0, b.laa());
    TEST_ASSERT_EQUAL_INT(0, b.diasDesdeIrrigacao());
    b.restaurar(10.0, 7);
    b.reiniciarSoloCheio();  // parada longa (D12)
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 60.0, b.laa());
}

// ---------------------------------------------------------------- execução

int rodarTestes() {
    UNITY_BEGIN();
    RUN_TEST(test_ra_igual_ao_siir);
    RUN_TEST(test_eto_rede_neural_igual_ao_siir);
    RUN_TEST(test_eto_hargreaves);
    RUN_TEST(test_balanco_igual_ao_siir_cinco_anos);
    RUN_TEST(test_cta_cra);
    RUN_TEST(test_intensidade_aplicacao);
    RUN_TEST(test_coeficiente_localizacao);
    RUN_TEST(test_kc_tabela);
    RUN_TEST(test_eto_escolhe_metodo_pelos_sensores);
    RUN_TEST(test_tempo_maximo_descarta_excedente);
    RUN_TEST(test_credito_parcial);
    RUN_TEST(test_credito_nao_passa_da_cta);
    RUN_TEST(test_chuva_minima_efetiva);
    RUN_TEST(test_kl_reduz_consumo);
    RUN_TEST(test_turno_fixo);
    RUN_TEST(test_turno_fixo_sem_deficit_nao_irriga);
    RUN_TEST(test_restaurar_e_reiniciar);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
    delay(2000);  // tempo para o monitor serial conectar
    rodarTestes();
}
void loop() {}
#else
int main() { return rodarTestes(); }
#endif
