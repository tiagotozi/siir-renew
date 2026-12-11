#include "simulacao.h"

#include <stdio.h>
#include <string.h>

#include "datas.h"

namespace siir {

bool HardwareSimulado::algumSetorAberto(Saidas s) const {
    if (!cfg_) {
        for (int i = 0; i < SAIDA_BOMBA; ++i)
            if (saidaLigada(s, i)) return true;
        return false;
    }
    for (int i = 0; i < MAX_SETORES; ++i)
        if (!saidaAuxiliar(cfg_->geral, cfg_->setores[i].saida) && saidaLigada(s, cfg_->setores[i].saida))
            return true;
    return false;
}

void HardwareSimulado::escreverSaidas(Saidas s) {
    saidas = s;
    ++escritas;
    for (int i = 0; i < MAX_SAIDAS; ++i)
        if (saidaLigada(s, i)) ++segundosLigada[i];

    ConfigGeral padrao;
    const ConfigGeral& g = cfg_ ? cfg_->geral : padrao;
    const bool bomba = saidaLigada(s, g.saidaBomba);
    if (bomba && !algumSetorAberto(s)) ++violacoes;
    bool injecao = saidaLigada(s, g.saidaInjetora) || saidaLigada(s, g.saidaRetrolavagem);
    for (int t = 0; t < MAX_TANQUES; ++t) injecao = injecao || saidaLigada(s, g.saidaTanque[t]);
    if (injecao && !bomba) ++violacoes;
}

LeituraEntradas HardwareSimulado::lerEntradas() {
    LeituraEntradas l;
    const bool bomba = saidaLigada(saidas, cfg_ ? cfg_->geral.saidaBomba : SAIDA_BOMBA);
    l.pressaoOk = sensorPressaoOk;
    l.pressaoBar = bomba ? pressaoBar : 0.0;
    l.correnteOk = sensorCorrenteOk;
    l.correnteA = bomba ? correnteA : 0.0;
    l.contatorLigado = (bomba && contatorObedece) || contatorForcado;
    l.emergenciaAtiva = emergencia;
    l.saidasOk = saidasOk;
    return l;
}

LeituraClima HardwareSimulado::lerClima() {
    if (gerador) gerador(contextoGerador, clima);
    return clima;
}

uint32_t HardwareSimulado::lerPulsosChuva() {
    const uint32_t p = pulsosPendentes;
    pulsosPendentes = 0;
    return p;
}

MemoriaRam::MemoriaRam() { memset(dados, 0xFF, sizeof(dados)); }

bool MemoriaRam::ler(uint32_t endereco, void* destino, uint32_t n) {
    if (falhar || endereco + n > TAMANHO) return false;
    memcpy(destino, dados + endereco, n);
    return true;
}

bool MemoriaRam::escrever(uint32_t endereco, const void* origem, uint32_t n) {
    if (falhar || endereco + n > TAMANHO) return false;
    memcpy(dados + endereco, origem, n);
    return true;
}

void RegistroMemoria::evento(const Evento& e) {
    if (n < MAX) eventos[n++] = e;
    if (imprimir) {
        char texto[120];
        descreverEvento(e, texto, sizeof(texto));
        const DataHora d = deEpoch(e.epoch);
        printf("%04d-%02d-%02d %02d:%02d:%02d  %s\n", d.ano, d.mes, d.dia, d.hora, d.minuto, d.segundo,
               texto);
    }
}

void RegistroMemoria::climaHora(uint32_t, double, double, double, bool, bool) { ++nClimaHora; }

void RegistroMemoria::balancoDia(uint32_t, int, double, MetodoEto, double, double, const ResultadoDia&) {
    ++nBalancos;
}

int RegistroMemoria::contar(TipoEvento t, int setor) const {
    int c = 0;
    for (int i = 0; i < n; ++i)
        if (eventos[i].tipo == t && (setor == -2 || eventos[i].setor == setor)) ++c;
    return c;
}

}  // namespace siir
