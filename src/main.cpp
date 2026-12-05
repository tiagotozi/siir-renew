// Firmware do controlador. Por enquanto só demonstra o núcleo de cálculo no ESP32:
// calcula Ra, ETo e o balanço de um setor de exemplo e imprime na serial.
// A fila do dia, a sequência dos setores e a fertirrigação entram na etapa 3.
#include <Arduino.h>

#include "siir_core.h"

using namespace siir;

void setup() {
    Serial.begin(115200);
    delay(1500);

    const double latitude = -19.4;  // exemplo: norte do ES
    ClimaDia clima;
    clima.dia = 15;
    clima.mes = 9;
    clima.temTemperatura = true;
    clima.tmin = 18.0;
    clima.tmax = 31.0;
    clima.temUr = true;
    clima.urMedia = 65.0;

    const unsigned long t0 = micros();
    EtoResultado eto = calcularEto(clima, latitude, -1.0);
    const unsigned long dt = micros() - t0;

    ParametrosSetor setor;
    setor.solo.capacidadeCampo = 32.0;
    setor.solo.pontoMurcha = 18.0;
    setor.solo.densidade = 1.2;
    setor.solo.profundidadeRaiz = 40.0;
    setor.solo.fatorF = 0.5;
    setor.eficiencia = 0.9;
    setor.intensidadeMmH = intensidadeAplicacao(2.3, 2, 3.5, 1.0);
    setor.tempoMaximoMin = 240.0;

    BalancoHidrico balanco(setor, 30.0);
    ResultadoDia r = balanco.fecharDia(eto.valor, 1.0, coeficienteLocalizacao(40.0), 0.0);

    Serial.printf("Ra = %.3f MJ/m2/dia\n", radiacaoExtraterrestre(clima.dia, clima.mes, latitude));
    Serial.printf("ETo = %.3f mm/dia (metodo %d, %lu us)\n", eto.valor, (int)eto.metodo, dt);
    Serial.printf("CTA = %.1f mm, LAA = %.1f mm, ETc = %.2f mm\n", balanco.cta(), r.laa, r.etc);
    Serial.printf("Irrigar: %s, tempo = %.0f min (calculado %.0f)\n", r.irrigar ? "sim" : "nao",
                  r.tempoMin, r.tempoCalculadoMin);
}

void loop() {}
