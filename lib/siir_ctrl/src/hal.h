// Interfaces entre a lógica de controle e o mundo físico.
// No ESP32 são implementadas em src/; nos testes e no simulador, por classes falsas.
#pragma once

#include <stdint.h>

#include "balanco.h"
#include "ctrl_tipos.h"
#include "eto.h"

namespace siir {

struct LeituraEntradas {
    bool pressaoOk = false;       // sensor respondeu (4–20 mA dentro da faixa)
    double pressaoBar = 0.0;
    bool correnteOk = false;
    double correnteA = 0.0;
    bool contatorLigado = false;  // contato auxiliar do contator da bomba
    bool emergenciaAtiva = false; // botão de emergência aberto
    bool saidasOk = true;         // expansores das saídas respondendo (falha persistente = false)
};

struct LeituraClima {
    bool tempOk = false;          // sensor principal RS485
    double temp = 0.0;
    bool urOk = false;
    double ur = 0.0;
    bool tempReservaOk = false;   // DS18B20
    double tempReserva = 0.0;
};

class Hardware {
public:
    virtual ~Hardware() {}
    // Aplica o conjunto de saídas (já com os intertravamentos de software).
    virtual void escreverSaidas(Saidas s) = 0;
    virtual LeituraEntradas lerEntradas() = 0;
    // Chamado uma vez por minuto.
    virtual LeituraClima lerClima() = 0;
    // Pulsos do pluviômetro desde a última chamada.
    virtual uint32_t lerPulsosChuva() = 0;
};

// Memória não volátil para o estado de operação (FRAM no ESP32).
class Memoria {
public:
    virtual ~Memoria() {}
    virtual uint32_t tamanho() const = 0;
    virtual bool ler(uint32_t endereco, void* dados, uint32_t n) = 0;
    virtual bool escrever(uint32_t endereco, const void* dados, uint32_t n) = 0;
};

enum class TipoEvento : uint8_t {
    Inicializacao,
    DiaFechado,
    FilaMontada,
    FilaIniciada,
    SetorIniciado,
    InjecaoIniciada,
    LimpezaIniciada,
    SetorConcluido,
    SetorFalha,
    InjecaoPulada,
    InjecaoInterrompida,
    FilaConcluida,
    FilaInterrompidaChuva,
    FilaCancelada,
    SetorNaoAtendido,
    RetrolavagemIniciada,
    RetrolavagemConcluida,
    Comando,
    AlarmeAtivado,
    AlarmeNormalizado,
    Retomada,
    ConfigAlterada,
    FertirrigacaoVencida,
};

const char* nomeTipoEvento(TipoEvento t);

struct Evento {
    uint32_t epoch = 0;
    TipoEvento tipo = TipoEvento::Inicializacao;
    int8_t setor = -1;        // 0..23 ou -1
    int16_t codigo = 0;       // alarme, comando ou fase, conforme o tipo
    float valor1 = 0.0f;
    float valor2 = 0.0f;
};

// Texto curto do evento em português, para o histórico e a tela.
void descreverEvento(const Evento& e, char* texto, int tamanho);

// Registro permanente (LittleFS no ESP32).
class Registro {
public:
    virtual ~Registro() {}
    virtual void evento(const Evento& e) = 0;
    virtual void climaHora(uint32_t epoch, double temp, double ur, double chuvaMm, bool tempReserva,
                           bool urOk) = 0;
    virtual void balancoDia(uint32_t data, int setor, double eto, MetodoEto metodo, double kc,
                            double kl, const ResultadoDia& r) = 0;
    // Resumo de clima do dia fechado (opcional).
    virtual void diaFechado(uint32_t data, const ClimaDia& clima, double chuvaMm, double eto,
                            MetodoEto metodo) {
        (void)data;
        (void)clima;
        (void)chuvaMm;
        (void)eto;
        (void)metodo;
    }
};

}  // namespace siir
