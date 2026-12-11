#include "alarmes.h"

namespace siir {

const char* nomeAlarme(CodigoAlarme c) {
    switch (c) {
        case CodigoAlarme::PressaoBaixa: return "Pressao baixa (cano rompido ou vazamento)";
        case CodigoAlarme::PressaoAlta: return "Pressao alta (setor nao abriu ou entupido)";
        case CodigoAlarme::BombaSeco: return "Bomba a seco";
        case CodigoAlarme::ContatorSemRetorno: return "Contator da bomba sem retorno";
        case CodigoAlarme::PressaoInjecao: return "Pressao fora da faixa para injetar";
        case CodigoAlarme::SensorUr: return "Sensor de UR sem resposta (ETo por Hargreaves)";
        case CodigoAlarme::SensorTemperatura: return "Sem temperatura valida (ETo pela media do mes)";
        case CodigoAlarme::Emergencia: return "Emergencia acionada";
        case CodigoAlarme::RelogioInvalido: return "Relogio sem hora valida";
        case CodigoAlarme::FilaNaoConcluida: return "Setores nao atendidos";
        case CodigoAlarme::FertirrigacaoPendente: return "Fertirrigacao pendente";
        case CodigoAlarme::MemoriaFalha: return "Falha na memoria (FRAM)";
        case CodigoAlarme::SensorPressao: return "Transdutor de pressao sem sinal";
        case CodigoAlarme::SensorCorrente: return "Sensor de corrente sem sinal";
        case CodigoAlarme::SaidasFalha: return "Placa de reles sem resposta (saidas desligadas)";
        case CodigoAlarme::BombaSemComando: return "Bomba ligada sem comando (chave em MAN?)";
    }
    return "Alarme";
}

bool Alarmes::ativar(CodigoAlarme c, uint32_t agora, int setor) {
    int i = static_cast<int>(c);
    if (i <= 0 || i >= MAX_CODIGOS_ALARME) return false;
    if (a_[i].ativo) return false;
    a_[i].ativo = true;
    a_[i].desde = agora;
    a_[i].setor = static_cast<int8_t>(setor);
    return true;
}

bool Alarmes::normalizar(CodigoAlarme c) {
    int i = static_cast<int>(c);
    if (i <= 0 || i >= MAX_CODIGOS_ALARME) return false;
    bool estava = a_[i].ativo;
    a_[i] = AlarmeAtivo();
    return estava;
}

bool Alarmes::ativo(CodigoAlarme c) const {
    int i = static_cast<int>(c);
    return i > 0 && i < MAX_CODIGOS_ALARME && a_[i].ativo;
}

const AlarmeAtivo& Alarmes::info(CodigoAlarme c) const {
    int i = static_cast<int>(c);
    if (i <= 0 || i >= MAX_CODIGOS_ALARME) i = 0;
    return a_[i];
}

bool Alarmes::algumAtivo() const { return quantidadeAtivos() > 0; }

int Alarmes::quantidadeAtivos() const {
    int n = 0;
    for (int i = 1; i < MAX_CODIGOS_ALARME; ++i) n += a_[i].ativo ? 1 : 0;
    return n;
}

void Alarmes::limparTodos() {
    for (int i = 0; i < MAX_CODIGOS_ALARME; ++i) a_[i] = AlarmeAtivo();
}

}  // namespace siir
