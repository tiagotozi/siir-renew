#include "planejador.h"

#include <string.h>

#include "datas.h"

namespace siir {

namespace {

ItemFila itemVazio(int setor) {
    ItemFila it;
    memset(&it, 0, sizeof(it));
    it.setor = static_cast<uint8_t>(setor);
    it.aplicacaoSlot = SEM_APLICACAO;
    it.fase = static_cast<uint8_t>(FaseItem::Pendente);
    it.situacao = static_cast<uint8_t>(SituacaoItem::Pendente);
    return it;
}

uint32_t minutosParaSeg(double min) {
    if (min <= 0.0) return 0;
    return static_cast<uint32_t>(min * 60.0 + 0.5);
}

}  // namespace

void sincronizarStatusAplicacoes(const Config& c, EstadoOperacao& e) {
    for (int a = 0; a < MAX_APLICACOES; ++a) {
        StatusAplicacao& st = e.aplicacoes[a];
        if (st.id != c.aplicacoes[a].id) {
            memset(&st, 0, sizeof(st));
            st.id = c.aplicacoes[a].id;
        }
    }
}

uint8_t aplicacaoDoDia(const Config& c, const EstadoOperacao& e, int setor, uint32_t hoje) {
    uint8_t melhor = SEM_APLICACAO;
    uint32_t melhorData = 0;
    for (int a = 0; a < MAX_APLICACOES; ++a) {
        const Aplicacao& ap = c.aplicacoes[a];
        if (ap.id == 0 || ap.tanque >= MAX_TANQUES || ap.data == 0) continue;
        const uint16_t alvo = ap.injecaoSeg[setor];
        if (alvo == 0) continue;
        if (ap.data > hoje) continue;
        const StatusAplicacao& st = e.aplicacoes[a];
        const uint16_t feito = (st.id == ap.id) ? st.feitoSeg[setor] : 0;
        if (feito >= alvo) continue;
        if (diferencaDias(ap.data, hoje) > c.geral.diasMaxPendente) continue;  // vencida
        if (melhor == SEM_APLICACAO || ap.data < melhorData) {
            melhor = static_cast<uint8_t>(a);
            melhorData = ap.data;
        }
    }
    return melhor;
}

int montarFila(const Config& c, EstadoOperacao& e, uint32_t hoje, uint32_t agoraEpoch) {
    sincronizarStatusAplicacoes(c, e);

    // Estáticos: ~6 KB que não cabem com folga na pilha da tarefa principal do ESP32.
    static ItemFila fert[MAX_TANQUES][MAX_SETORES];
    int nFert[MAX_TANQUES] = {0, 0, 0};
    static ItemFila agua[MAX_SETORES];
    int nAgua = 0;

    const int nSet = c.numSetores > MAX_SETORES ? MAX_SETORES : c.numSetores;
    for (int s = 0; s < nSet; ++s) {
        const ConfigSetor& cs = c.setores[s];
        if (!cs.ativo) continue;

        ItemFila it = itemVazio(s);
        const ResumoDia& r = e.setores[s].ultimo;

        if (c.geral.modoManual) {
            it.demandaSeg = minutosParaSeg(cs.tempoManualMin);
            if (it.demandaSeg > 0) it.motivo |= MOTIVO_MANUAL;
        } else if (r.irrigar && r.data != 0) {
            it.demandaSeg = minutosParaSeg(r.tempoMin);
            if (r.limitado) it.motivo |= MOTIVO_LIMITADO;
        }
        // Água já aplicada hoje (irrigar agora, fila manual) é descontada da demanda.
        const uint32_t jaAplicado = minutosParaSeg(e.setores[s].aplicadoHojeMin);
        it.demandaSeg = it.demandaSeg > jaAplicado ? it.demandaSeg - jaAplicado : 0;
        if (it.demandaSeg > 0 && !(it.motivo & MOTIVO_MANUAL)) it.motivo |= MOTIVO_DEMANDA;
        it.totalSeg = it.demandaSeg;

        const uint8_t slot = aplicacaoDoDia(c, e, s, hoje);
        if (slot != SEM_APLICACAO) {
            const Aplicacao& ap = c.aplicacoes[slot];
            it.aplicacaoSlot = slot;
            it.tanque = ap.tanque;
            it.motivo |= MOTIVO_FERT;
            it.avancoSeg = minutosParaSeg(cs.avancoMin);
            it.limpezaSeg = minutosParaSeg(cs.limpezaMin);
            it.injecaoAlvoSeg = ap.injecaoSeg[s] - e.aplicacoes[slot].feitoSeg[s];
            const uint32_t minimo = it.avancoSeg + it.injecaoAlvoSeg + it.limpezaSeg;
            if (minimo > it.totalSeg) {
                it.totalSeg = minimo;
                it.motivo |= MOTIVO_MIN_FERT;
            }
        }

        if (it.totalSeg == 0) continue;
        if (it.fertiliza()) {
            fert[it.tanque][nFert[it.tanque]++] = it;
        } else {
            agua[nAgua++] = it;
        }
    }

    FilaDia& f = e.fila;
    memset(&f, 0, sizeof(f));
    f.data = hoje;
    f.montadaEpoch = agoraEpoch;
    for (int t = 0; t < MAX_TANQUES; ++t)
        for (int i = 0; i < nFert[t] && f.n < MAX_ITENS_FILA; ++i) f.itens[f.n++] = fert[t][i];
    for (int i = 0; i < nAgua && f.n < MAX_ITENS_FILA; ++i) f.itens[f.n++] = agua[i];
    f.atual = 0;
    f.estado = static_cast<uint8_t>(f.n > 0 ? EstadoFila::Executando : EstadoFila::Vazia);
    e.dataFilaMontada = hoje;
    return f.n;
}

ItemFila itemManual(int setor, uint32_t segundos) {
    ItemFila it = itemVazio(setor);
    it.demandaSeg = segundos;
    it.totalSeg = segundos;
    it.motivo = MOTIVO_AGORA | MOTIVO_MANUAL;
    return it;
}

}  // namespace siir
