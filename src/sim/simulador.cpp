// Simulador no PC: roda o controlador de verdade (lib/siir_ctrl) segundo a segundo,
// com clima real de tools/data/JANUARIA.csv e o cabeçal simulado.
//
//   pio run -e sim -t exec
//
// Cenário: 4 setores de café no manejo por gatilho, a partir de 1º de julho
// (período seco), 60 dias, fertirrigação semanal no setor 1 e 2, um cano rompido
// no dia 20 e uma queda de energia de 2 h no meio de uma injeção no dia 35.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "siir_ctrl.h"
#include "simulacao.h"

using namespace siir;

namespace {

struct DiaClima {
    int mes, dia;
    double tmin, tmax, chuva, urMin, urMax;
};

DiaClima dias[4000];
int nDias = 0;

bool carregarClima(const char* caminho) {
    FILE* f = fopen(caminho, "r");
    if (!f) return false;
    char linha[256];
    if (!fgets(linha, sizeof(linha), f)) {  // cabeçalho
        fclose(f);
        return false;
    }
    while (fgets(linha, sizeof(linha), f) && nDias < 4000) {
        int a, m, d;
        DiaClima c;
        if (sscanf(linha, "%d-%d-%d;%lf;%lf;%lf;%lf;%lf", &a, &m, &d, &c.tmin, &c.tmax, &c.chuva, &c.urMin,
                   &c.urMax) == 8) {
            c.mes = m;
            c.dia = d;
            dias[nDias++] = c;
        }
    }
    fclose(f);
    return nDias > 0;
}

const DiaClima* climaDe(int mes, int dia) {
    for (int i = 0; i < nDias; ++i)
        if (dias[i].mes == mes && dias[i].dia == dia) return &dias[i];
    return nullptr;
}

// Curva diária: mínima às 6 h, máxima às 15 h. UR anda ao contrário da temperatura.
struct ContextoClima {
    uint32_t* agora;
};

void gerarClima(void* ctx, LeituraClima& l) {
    const uint32_t t = *static_cast<ContextoClima*>(ctx)->agora;
    const DataHora d = deEpoch(t);
    const DiaClima* c = climaDe(d.mes, d.dia);
    DiaClima padrao = {d.mes, d.dia, 16.0, 30.0, 0.0, 55.0, 55.0};
    if (!c) c = &padrao;
    const double h = d.hora + d.minuto / 60.0;
    double frac;  // 0 = mínima, 1 = máxima
    if (h >= 6.0 && h <= 15.0) frac = 0.5 - 0.5 * cos(M_PI * (h - 6.0) / 9.0);
    else {
        const double desde = h > 15.0 ? h - 15.0 : h + 9.0;  // 15 h até 6 h do dia seguinte
        frac = 0.5 + 0.5 * cos(M_PI * desde / 15.0);
    }
    const double urMedia = (c->urMin + c->urMax) / 2.0;
    l.tempOk = true;
    l.temp = c->tmin + (c->tmax - c->tmin) * frac;
    l.urOk = true;
    l.ur = urMedia + 15.0 * (0.5 - frac) * 2.0;
    if (l.ur > 100) l.ur = 100;
    if (l.ur < 5) l.ur = 5;
    l.tempReservaOk = true;
    l.tempReserva = l.temp;
}

uint32_t epochDe(int ano, int mes, int dia, int h, int m) {
    DataHora d;
    d.ano = ano;
    d.mes = mes;
    d.dia = dia;
    d.hora = h;
    d.minuto = m;
    return paraEpoch(d);
}

// Objetos grandes fora da pilha.
Config cfg;
MemoriaRam mem;
RegistroMemoria reg;

}  // namespace

int main(int argc, char** argv) {
    const char* arquivo = argc > 1 ? argv[1] : "tools/data/JANUARIA.csv";
    const int totalDias = argc > 2 ? atoi(argv[2]) : 60;
    const bool detalhado = argc > 3 && strcmp(argv[3], "-v") == 0;

    if (!carregarClima(arquivo)) printf("Aviso: %s nao encontrado; usando clima fixo (16-30 C, UR 55%%).\n", arquivo);
    else printf("Clima: %s (%d dias)\n", arquivo, nDias);

    configPadrao(cfg);
    cfg.numSetores = 4;
    for (int i = 0; i < MAX_SETORES; ++i) cfg.setores[i].ativo = i < 4;
    cfg.geral.latitude = -15.45;  // Januária, de onde vem o clima
    cfg.geral.horaInicio = 18;
    cfg.geral.retroIntervaloHoras = 8;
    cfg.geral.retroDuracaoSeg = 60;
    cfg.setores[2].modo = ModoManejo::TurnoFixo;
    cfg.setores[2].intervaloTurnoDias = 2;
    cfg.setores[3].tempoMaximoMin = 120;

    const int ANO = 2025;
    // Fertirrigação semanal nos setores 1 e 2 (tanque 1), 4 min de injeção.
    for (int s = 0; s < totalDias; s += 7) {
        const int a = s / 7;
        if (a >= MAX_APLICACOES) break;
        cfg.aplicacoes[a].id = cfg.proximoIdAplicacao++;
        cfg.aplicacoes[a].data = somarDias(dataCompacta(ANO, 7, 1), s);
        cfg.aplicacoes[a].tanque = 0;
        cfg.aplicacoes[a].injecaoSeg[0] = 240;
        cfg.aplicacoes[a].injecaoSeg[1] = 240;
    }

    uint32_t t = epochDe(ANO, 7, 1, 0, 0);
    HardwareSimulado hw(&cfg);
    ContextoClima ctx = {&t};
    hw.gerador = gerarClima;
    hw.contextoGerador = &ctx;
    reg.imprimir = detalhado;

    Controlador* c = new Controlador(cfg, hw, &mem, &reg);
    c->iniciar(t, true);

    printf("\n%-10s %6s %6s | %-34s | %-27s\n", "dia", "ETo", "chuva", "min com valvula aberta S1..S4",
           "LAA mm S1..S4");
    double totalMin[4] = {0, 0, 0, 0};
    uint32_t ligadaAntes[4] = {0, 0, 0, 0};
    bool quedaFeita = false;
    for (int dia = 0; dia < totalDias; ++dia) {
        for (int seg = 0; seg < 86400; ++seg) {
            ++t;
            const DataHora d = deEpoch(t);
            // Chuva do dia (do arquivo) cai às 15 h, em pulsos de 0,25 mm.
            if (d.hora == 15 && d.minuto == 0 && d.segundo == 0) {
                const DiaClima* cl = climaDe(d.mes, d.dia);
                if (cl && cl->chuva > 0) hw.pulsosPendentes += static_cast<uint32_t>(cl->chuva / 0.25);
            }
            // Dias 20 e 21: cano rompido no setor 2 (a pressão cai só com ele aberto).
            if (dia == 20 || dia == 21) {
                const ItemFila* it = c->itemAtual();
                const bool s2 = it && it->setor == 1 && it->situacao == static_cast<uint8_t>(SituacaoItem::EmAndamento);
                hw.pressaoBar = s2 ? 0.4 : 2.5;
            } else {
                hw.pressaoBar = 2.5;
            }
            // Dia 35: queda de energia de 2 h logo depois de começar a injeção.
            if (dia == 35 && !quedaFeita && c->itemAtual() &&
                c->itemAtual()->fase == static_cast<uint8_t>(FaseItem::Injecao) && c->itemAtual()->injetadoSeg == 60) {
                quedaFeita = true;
                printf("   >> queda de energia de 2 h em %02d:%02d (injecao em andamento)\n", d.hora, d.minuto);
                delete c;
                hw.escreverSaidas(0);
                t += 7200;
                c = new Controlador(cfg, hw, &mem, &reg);
                c->iniciar(t, true);
                continue;
            }
            c->tick(t, true);
        }
        // Resumo do dia que acabou de fechar (o fechamento acontece à meia-noite).
        const EstadoOperacao& e = c->estado();
        const DataHora d = deEpoch(t - 1);
        const DiaClima* cl = climaDe(d.mes, d.dia);
        char mins[64] = "", laas[64] = "";
        for (int s = 0; s < 4; ++s) {
            // Tempo com a válvula do setor aberta nas últimas 24 h (inclui a irrigação
            // que começou à noite e passou da meia-noite).
            const uint32_t agoraLigada = hw.segundosLigada[cfg.setores[s].saida];
            const double m = (agoraLigada - ligadaAntes[s]) / 60.0;
            ligadaAntes[s] = agoraLigada;
            totalMin[s] += m;
            char b[16];
            snprintf(b, sizeof(b), "%7.1f ", m);
            strcat(mins, b);
            snprintf(b, sizeof(b), "%6.1f ", e.setores[s].laa);
            strcat(laas, b);
        }
        printf("%02d/%02d/%04d %6.2f %6.1f | %-34s | %-27s\n", d.dia, d.mes, d.ano, e.ultimaEto,
               cl ? cl->chuva : 0.0, mins, laas);
    }

    printf("\nTotal aplicado (min): S1 %.0f  S2 %.0f  S3 %.0f  S4 %.0f\n", totalMin[0], totalMin[1],
           totalMin[2], totalMin[3]);
    printf("Injetora ligada: %u s | Retrolavagens: %d | Falhas de setor: %d | Nao atendidos: %d\n",
           hw.segundosLigada[cfg.geral.saidaInjetora], reg.contar(TipoEvento::RetrolavagemIniciada),
           reg.contar(TipoEvento::SetorFalha), reg.contar(TipoEvento::SetorNaoAtendido));
    printf("Fertirrigacao feita no setor 1: ");
    for (int a = 0; a < MAX_APLICACOES; ++a)
        if (cfg.aplicacoes[a].id) printf("%u ", c->estado().aplicacoes[a].feitoSeg[0]);
    printf("(segundos por aplicacao; alvo 240)\n");
    printf("Intertravamento desrespeitado: %u vezes\n", hw.violacoes);
    delete c;
    return hw.violacoes == 0 ? 0 : 1;
}
