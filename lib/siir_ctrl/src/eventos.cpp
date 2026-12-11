#include <stdio.h>

#include "alarmes.h"
#include "hal.h"

namespace siir {

const char* nomeTipoEvento(TipoEvento t) {
    switch (t) {
        case TipoEvento::Inicializacao: return "inicializacao";
        case TipoEvento::DiaFechado: return "dia_fechado";
        case TipoEvento::FilaMontada: return "fila_montada";
        case TipoEvento::FilaIniciada: return "fila_iniciada";
        case TipoEvento::SetorIniciado: return "setor_iniciado";
        case TipoEvento::InjecaoIniciada: return "injecao_iniciada";
        case TipoEvento::LimpezaIniciada: return "limpeza_iniciada";
        case TipoEvento::SetorConcluido: return "setor_concluido";
        case TipoEvento::SetorFalha: return "setor_falha";
        case TipoEvento::InjecaoPulada: return "injecao_pulada";
        case TipoEvento::InjecaoInterrompida: return "injecao_interrompida";
        case TipoEvento::FilaConcluida: return "fila_concluida";
        case TipoEvento::FilaInterrompidaChuva: return "fila_interrompida_chuva";
        case TipoEvento::FilaCancelada: return "fila_cancelada";
        case TipoEvento::SetorNaoAtendido: return "setor_nao_atendido";
        case TipoEvento::RetrolavagemIniciada: return "retrolavagem_iniciada";
        case TipoEvento::RetrolavagemConcluida: return "retrolavagem_concluida";
        case TipoEvento::Comando: return "comando";
        case TipoEvento::AlarmeAtivado: return "alarme_ativado";
        case TipoEvento::AlarmeNormalizado: return "alarme_normalizado";
        case TipoEvento::Retomada: return "retomada";
        case TipoEvento::ConfigAlterada: return "config_alterada";
        case TipoEvento::FertirrigacaoVencida: return "fertirrigacao_vencida";
    }
    return "evento";
}

static const char* nomeComando(int c) {
    switch (c) {
        case 1: return "parar tudo";
        case 2: return "retomar";
        case 3: return "pular setor";
        case 4: return "irrigar agora";
        case 5: return "tirar da fila";
        case 6: return "iniciar fila agora";
        case 7: return "botao parar";
        case 8: return "botao pular";
    }
    return "comando";
}

void descreverEvento(const Evento& e, char* t, int n) {
    const int s = e.setor + 1;
    switch (e.tipo) {
        case TipoEvento::Inicializacao:
            snprintf(t, n, "Controlador ligado");
            break;
        case TipoEvento::DiaFechado:
            snprintf(t, n, "Dia fechado: ETo %.2f mm, chuva %.1f mm", e.valor1, e.valor2);
            break;
        case TipoEvento::FilaMontada:
            snprintf(t, n, "Fila montada com %d setores (%.0f min)", e.codigo, e.valor1);
            break;
        case TipoEvento::FilaIniciada:
            snprintf(t, n, "Fila iniciada");
            break;
        case TipoEvento::SetorIniciado:
            snprintf(t, n, "Setor %d iniciado: %.0f min", s, e.valor1);
            break;
        case TipoEvento::InjecaoIniciada:
            snprintf(t, n, "Setor %d: injecao do tanque %d por %.0f s", s, e.codigo + 1, e.valor1);
            break;
        case TipoEvento::LimpezaIniciada:
            snprintf(t, n, "Setor %d: limpeza por %.0f s", s, e.valor1);
            break;
        case TipoEvento::SetorConcluido:
            snprintf(t, n, "Setor %d concluido: %.1f min de agua, %.0f s de injecao", s, e.valor1,
                     e.valor2);
            break;
        case TipoEvento::SetorFalha:
            snprintf(t, n, "Setor %d com falha: %s (%.1f min aplicados)", s,
                     nomeAlarme(static_cast<CodigoAlarme>(e.codigo)), e.valor1);
            break;
        case TipoEvento::InjecaoPulada:
            snprintf(t, n, "Setor %d: injecao nao feita (pressao ou corrente fora)", s);
            break;
        case TipoEvento::InjecaoInterrompida:
            snprintf(t, n, "Setor %d: injecao interrompida apos %.0f s", s, e.valor1);
            break;
        case TipoEvento::FilaConcluida:
            snprintf(t, n, "Fila concluida");
            break;
        case TipoEvento::FilaInterrompidaChuva:
            snprintf(t, n, "Fila interrompida por chuva (%.1f mm na ultima hora)", e.valor1);
            break;
        case TipoEvento::FilaCancelada:
            snprintf(t, n, "Fila encerrada antes do fim");
            break;
        case TipoEvento::SetorNaoAtendido:
            snprintf(t, n, "Setor %d nao atendido", s);
            break;
        case TipoEvento::RetrolavagemIniciada:
            snprintf(t, n, "Retrolavagem iniciada");
            break;
        case TipoEvento::RetrolavagemConcluida:
            snprintf(t, n, "Retrolavagem concluida");
            break;
        case TipoEvento::Comando:
            if (e.setor >= 0)
                snprintf(t, n, "Comando: %s (setor %d)", nomeComando(e.codigo), s);
            else
                snprintf(t, n, "Comando: %s", nomeComando(e.codigo));
            break;
        case TipoEvento::AlarmeAtivado:
            if (e.setor >= 0)
                snprintf(t, n, "Alarme: %s (setor %d)", nomeAlarme(static_cast<CodigoAlarme>(e.codigo)), s);
            else
                snprintf(t, n, "Alarme: %s", nomeAlarme(static_cast<CodigoAlarme>(e.codigo)));
            break;
        case TipoEvento::AlarmeNormalizado:
            snprintf(t, n, "Normalizado: %s", nomeAlarme(static_cast<CodigoAlarme>(e.codigo)));
            break;
        case TipoEvento::Retomada:
            snprintf(t, n, "Operacao retomada apos parada");
            break;
        case TipoEvento::ConfigAlterada:
            snprintf(t, n, "Configuracao alterada");
            break;
        case TipoEvento::FertirrigacaoVencida:
            snprintf(t, n, "Fertirrigacao vencida no setor %d", s);
            break;
    }
}

}  // namespace siir
