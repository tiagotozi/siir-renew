#include "config.h"

#include <stdio.h>
#include <string.h>

namespace siir {

namespace {

int limitar(double& v, double minimo, double maximo) {
    if (v != v || v < minimo) {  // v != v detecta NaN
        v = minimo;
        return 1;
    }
    if (v > maximo) {
        v = maximo;
        return 1;
    }
    return 0;
}

template <typename T>
int limitarInt(T& v, T minimo, T maximo) {
    if (v < minimo) {
        v = minimo;
        return 1;
    }
    if (v > maximo) {
        v = maximo;
        return 1;
    }
    return 0;
}

void terminarTexto(char* s, size_t n) { s[n - 1] = '\0'; }

}  // namespace

void configPadrao(Config& c) {
    // Campo a campo: um Config temporário inteiro (~7 KB) estouraria a pilha do ESP32.
    c.geral = ConfigGeral();
    c.numSetores = 8;
    c.kc = TabelaKc();
    c.proximoIdAplicacao = 1;
    for (int a = 0; a < MAX_APLICACOES; ++a) c.aplicacoes[a] = Aplicacao();
    for (int i = 0; i < MAX_SETORES; ++i) {
        ConfigSetor& s = c.setores[i];
        s = ConfigSetor();
        snprintf(s.nome, sizeof(s.nome), "Setor %d", i + 1);
        s.saida = static_cast<uint8_t>(i);
        s.ativo = i < c.numSetores;
    }
    for (int t = 0; t < MAX_TANQUES; ++t) {
        c.tanques[t] = ConfigTanque();
        snprintf(c.tanques[t].nome, sizeof(c.tanques[t].nome), "Tanque %d", t + 1);
    }
}

int validarConfig(Config& c) {
    int n = 0;
    ConfigGeral& g = c.geral;
    terminarTexto(g.nomePropriedade, sizeof(g.nomePropriedade));
    n += limitar(g.latitude, -35.0, 6.0);
    n += limitarInt<uint8_t>(g.horaInicio, 0, 23);
    n += limitarInt<uint8_t>(g.minutoInicio, 0, 59);
    n += limitar(g.chuvaMinimaMm, 0.0, 100.0);
    n += limitar(g.chuvaInterrompeMmH, 0.0, 200.0);
    n += limitar(g.mmPorPulso, 0.01, 10.0);
    n += limitar(g.pressaoMinBar, 0.0, 20.0);
    n += limitar(g.pressaoMaxBar, g.pressaoMinBar, 30.0);
    n += limitarInt<uint16_t>(g.tempoEstabilizacaoSeg, 5, 900);
    n += limitarInt<uint16_t>(g.tempoFalhaPressaoSeg, 1, 600);
    n += limitarInt<uint16_t>(g.tempoFalhaInjecaoSeg, 1, 60);
    n += limitar(g.correnteMinA, 0.0, 500.0);
    n += limitarInt<uint16_t>(g.tempoBombaSecoSeg, 5, 600);
    n += limitarInt<uint16_t>(g.tempoRetornoContatorSeg, 1, 60);
    n += limitarInt<uint16_t>(g.sobreposicaoSeg, 0, 120);
    n += limitar(g.retroIntervaloHoras, 0.0, 500.0);
    n += limitarInt<uint16_t>(g.retroDuracaoSeg, 5, 900);
    n += limitarInt<uint16_t>(g.paradaLongaDias, 1, 60);
    n += limitarInt<uint8_t>(g.diasMaxPendente, 0, 30);
    for (int m = 0; m < 12; ++m) {
        double v = g.etoReferencia[m];
        if (limitar(v, 0.0, 12.0)) {
            g.etoReferencia[m] = static_cast<float>(v);
            ++n;
        }
    }
    n += limitar(g.sensores.pressaoFundoEscalaBar, 0.5, 100.0);
    n += limitar(g.sensores.correnteAmperePorVolt, 0.1, 1000.0);
    n += limitar(g.sensores.modbusEscala, 0.0001, 100.0);
    if (g.sensores.modbusFuncao != 3 && g.sensores.modbusFuncao != 4) {
        g.sensores.modbusFuncao = 4;
        ++n;
    }

    // Saídas auxiliares: dentro da faixa e sem repetição.
    uint8_t* aux[] = {&g.saidaBomba, &g.saidaInjetora, &g.saidaTanque[0], &g.saidaTanque[1],
                      &g.saidaTanque[2], &g.saidaAgitador[0], &g.saidaAgitador[1], &g.saidaAgitador[2],
                      &g.saidaRetrolavagem};
    const uint8_t padrao[] = {SAIDA_BOMBA, SAIDA_INJETORA, SAIDA_TANQUE_0, SAIDA_TANQUE_0 + 1,
                              SAIDA_TANQUE_0 + 2, SAIDA_AGITADOR_0, SAIDA_AGITADOR_0 + 1,
                              SAIDA_AGITADOR_0 + 2, SAIDA_RETROLAVAGEM};
    const int nAux = sizeof(padrao) / sizeof(padrao[0]);
    bool repetida = false;
    for (int i = 0; i < nAux; ++i) {
        if (*aux[i] >= MAX_SAIDAS) repetida = true;
        for (int j = 0; j < i; ++j)
            if (*aux[i] == *aux[j]) repetida = true;
    }
    if (repetida) {
        for (int i = 0; i < nAux; ++i) *aux[i] = padrao[i];
        ++n;
    }

    n += limitarInt<uint8_t>(c.numSetores, 1, MAX_SETORES);
    for (int i = 0; i < MAX_SETORES; ++i) {
        ConfigSetor& s = c.setores[i];
        terminarTexto(s.nome, sizeof(s.nome));
        n += limitarInt<uint8_t>(s.saida, 0, MAX_SAIDAS - 1);
        if (i < c.numSetores && saidaAuxiliar(g, s.saida)) {
            // A saída é de uma função auxiliar: usa a primeira livre.
            for (int k = 0; k < MAX_SAIDAS; ++k) {
                bool usada = saidaAuxiliar(g, k);
                for (int j = 0; j < c.numSetores && !usada; ++j)
                    usada = j != i && c.setores[j].saida == k;
                if (!usada) {
                    s.saida = static_cast<uint8_t>(k);
                    break;
                }
            }
            ++n;
        }
        if (s.modo != ModoManejo::Gatilho && s.modo != ModoManejo::TurnoFixo) {
            s.modo = ModoManejo::Gatilho;
            ++n;
        }
        n += limitarInt<uint8_t>(s.intervaloTurnoDias, 1, 30);
        n += limitar(s.tempoMaximoMin, 0.0, 1440.0);
        n += limitar(s.tempoManualMin, 0.0, 1440.0);
        n += limitar(s.capacidadeCampo, 1.0, 80.0);
        n += limitar(s.pontoMurcha, 0.0, s.capacidadeCampo);
        n += limitar(s.densidade, 0.5, 2.2);
        n += limitar(s.profundidadeRaiz, 5.0, 200.0);
        n += limitar(s.fatorF, 0.05, 0.95);
        n += limitar(s.eficiencia, 0.3, 1.0);
        n += limitar(s.vazaoEmissorLh, 0.1, 500.0);
        n += limitar(s.emissoresPorPlanta, 0.1, 50.0);
        n += limitar(s.espacamentoLinhasM, 0.1, 20.0);
        n += limitar(s.espacamentoPlantasM, 0.1, 20.0);
        n += limitar(s.areaMolhadaPct, 1.0, 100.0);
        n += limitarInt<uint16_t>(s.anoPlantio, 1950, 2100);
        n += limitarInt<uint8_t>(s.mesPlantio, 1, 12);
        n += limitar(s.avancoMin, 0.0, 240.0);
        n += limitar(s.limpezaMin, 0.0, 240.0);
    }
    for (int t = 0; t < MAX_TANQUES; ++t) {
        ConfigTanque& k = c.tanques[t];
        terminarTexto(k.nome, sizeof(k.nome));
        n += limitar(k.agitacaoAntesMin, 0.0, 120.0);
        n += limitar(k.agitacaoLigadoMin, 0.0, 120.0);
        n += limitar(k.agitacaoDesligadoMin, 0.0, 120.0);
    }
    for (int a = 0; a < MAX_APLICACOES; ++a) {
        Aplicacao& ap = c.aplicacoes[a];
        if (ap.id == 0) continue;
        if (ap.tanque >= MAX_TANQUES) {
            ap.tanque = 0;
            ++n;
        }
        for (int s = 0; s < MAX_SETORES; ++s) {
            if (ap.injecaoSeg[s] > 4 * 3600) {
                ap.injecaoSeg[s] = 4 * 3600;
                ++n;
            }
        }
        if (ap.id >= c.proximoIdAplicacao) c.proximoIdAplicacao = static_cast<uint16_t>(ap.id + 1);
    }
    return n;
}

bool saidaEmUso(const Config& c, int n) {
    if (saidaAuxiliar(c.geral, n)) return true;
    for (int i = 0; i < c.numSetores && i < MAX_SETORES; ++i)
        if (c.setores[i].saida == n) return true;
    return false;
}

bool saidaAuxiliar(const ConfigGeral& g, int n) {
    if (n == g.saidaBomba || n == g.saidaInjetora || n == g.saidaRetrolavagem) return true;
    for (int t = 0; t < MAX_TANQUES; ++t)
        if (n == g.saidaTanque[t] || n == g.saidaAgitador[t]) return true;
    return false;
}

ParametrosSetor parametrosBalanco(const ConfigSetor& s, const ConfigGeral& g) {
    ParametrosSetor p;
    p.solo.capacidadeCampo = s.capacidadeCampo;
    p.solo.pontoMurcha = s.pontoMurcha;
    p.solo.densidade = s.densidade;
    p.solo.profundidadeRaiz = s.profundidadeRaiz;
    p.solo.fatorF = s.fatorF;
    p.eficiencia = s.eficiencia;
    p.intensidadeMmH = intensidadeAplicacao(s.vazaoEmissorLh, s.emissoresPorPlanta,
                                            s.espacamentoLinhasM, s.espacamentoPlantasM);
    p.tempoMaximoMin = s.tempoMaximoMin;
    p.modo = s.modo;
    p.intervaloTurnoDias = s.intervaloTurnoDias;
    p.chuvaMinimaMm = g.chuvaMinimaMm;
    return p;
}

}  // namespace siir
