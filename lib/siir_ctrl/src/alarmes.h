// Alarmes ativos (especificação, seção "Falhas e reações").
#pragma once

#include <stdint.h>

namespace siir {

enum class CodigoAlarme : uint8_t {
    PressaoBaixa = 1,       // cano rompido ou vazamento
    PressaoAlta,            // setor não abriu ou entupido
    BombaSeco,              // corrente abaixo do mínimo
    ContatorSemRetorno,     // quadro não obedeceu
    PressaoInjecao,         // pressão fora da faixa para injetar
    SensorUr,               // UR sem resposta: ETo por Hargreaves
    SensorTemperatura,      // sem temperatura válida: ETo pela média do mês
    Emergencia,             // botão de emergência acionado
    RelogioInvalido,        // RTC perdeu a hora
    FilaNaoConcluida,       // setores não atendidos no dia
    FertirrigacaoPendente,  // aplicação incompleta
    MemoriaFalha,           // FRAM não respondeu
    SensorPressao,          // transdutor sem sinal
    SensorCorrente,         // TC sem sinal
    SaidasFalha,            // placa de relés não responde: tudo desligado pelo watchdog
    BombaSemComando,        // contator ligado sem comando (chave em MAN ou relé colado)
};

static const int MAX_CODIGOS_ALARME = 20;

const char* nomeAlarme(CodigoAlarme c);

struct AlarmeAtivo {
    bool ativo = false;
    uint32_t desde = 0;
    int8_t setor = -1;
};

class Alarmes {
public:
    // Retorna true se o alarme acabou de ser ativado (para registrar o evento).
    bool ativar(CodigoAlarme c, uint32_t agora, int setor = -1);
    // Retorna true se estava ativo.
    bool normalizar(CodigoAlarme c);
    bool ativo(CodigoAlarme c) const;
    const AlarmeAtivo& info(CodigoAlarme c) const;
    bool algumAtivo() const;
    int quantidadeAtivos() const;
    void limparTodos();

private:
    AlarmeAtivo a_[MAX_CODIGOS_ALARME];
};

}  // namespace siir
