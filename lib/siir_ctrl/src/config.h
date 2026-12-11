// Cadastro do controlador (especificação, seção "Parâmetros de cadastro").
// Guardado em JSON no ESP32; aqui só as estruturas, os padrões e a validação.
#pragma once

#include <stdint.h>

#include "balanco.h"
#include "ctrl_tipos.h"
#include "kc.h"

namespace siir {

struct ConfigSensores {
    // Transdutor de pressão 4–20 mA: pressão no fundo de escala (20 mA).
    double pressaoFundoEscalaBar = 10.0;
    // Transformador de corrente: ampères no primário por volt RMS na entrada do ADC.
    double correnteAmperePorVolt = 30.0;
    // Sensor de temperatura e UR RS485 (Modbus RTU).
    uint8_t modbusEndereco = 1;
    uint8_t modbusFuncao = 4;           // 3 = holding, 4 = input registers
    uint16_t modbusRegistroTemp = 1;
    uint16_t modbusRegistroUr = 2;
    double modbusEscala = 0.1;          // valor bruto x escala
    uint32_t modbusBaud = 9600;
};

struct ConfigGeral {
    char nomePropriedade[32] = "Propriedade";
    double latitude = -19.4;

    uint8_t horaInicio = 18;            // início da fila do dia
    uint8_t minutoInicio = 0;

    double chuvaMinimaMm = 3.0;         // abaixo disso a chuva do dia não conta (D13)
    double chuvaInterrompeMmH = 5.0;    // chuva em 1 h que interrompe a fila; 0 = nunca
    double mmPorPulso = 0.25;

    bool usaPressao = true;
    double pressaoMinBar = 1.0;
    double pressaoMaxBar = 4.0;
    uint16_t tempoEstabilizacaoSeg = 60;   // depois de ligar ou trocar, não verifica pressão
    uint16_t tempoFalhaPressaoSeg = 15;    // fora da faixa por este tempo = falha do setor
    uint16_t tempoFalhaInjecaoSeg = 2;     // fora da faixa durante a injeção = para a injeção

    bool usaCorrente = true;
    double correnteMinA = 2.0;
    uint16_t tempoBombaSecoSeg = 30;

    bool usaRetornoContator = false;
    uint16_t tempoRetornoContatorSeg = 5;

    uint16_t sobreposicaoSeg = 8;          // troca de setor: abre o próximo, espera, fecha
    double retroIntervaloHoras = 0.0;      // horas de bomba entre retrolavagens; 0 = desligada
    uint16_t retroDuracaoSeg = 60;

    uint16_t paradaLongaDias = 3;          // acima disso o balanço recomeça com solo cheio
    uint8_t diasMaxPendente = 3;           // fertirrigação pendente expira depois disso
    bool modoManual = false;               // fila com tempo fixo por setor (H7)

    // ETo de referência (mm/dia) por mês, usada quando não há sensor de clima nem média
    // aprendida. Padrão: aproximação para o norte do ES (Linhares: ~153 mm em janeiro,
    // ~84 mm em junho, ~1440 mm/ano; Incaper, Ramos et al., 2010). Ajuste para a região.
    float etoReferencia[12] = {4.9f, 4.8f, 4.4f, 3.8f, 3.2f, 2.8f, 2.9f, 3.4f, 3.9f, 4.3f, 4.4f, 4.7f};

    // Saídas das funções auxiliares (índice 0 = S1).
    uint8_t saidaBomba = SAIDA_BOMBA;
    uint8_t saidaInjetora = SAIDA_INJETORA;
    uint8_t saidaTanque[MAX_TANQUES] = {SAIDA_TANQUE_0, SAIDA_TANQUE_0 + 1, SAIDA_TANQUE_0 + 2};
    uint8_t saidaAgitador[MAX_TANQUES] = {SAIDA_AGITADOR_0, SAIDA_AGITADOR_0 + 1, SAIDA_AGITADOR_0 + 2};
    uint8_t saidaRetrolavagem = SAIDA_RETROLAVAGEM;

    ConfigSensores sensores;
};

struct ConfigSetor {
    char nome[24] = "";
    uint8_t saida = 0;                 // índice da saída (0 = S1)
    bool ativo = false;                // false = pausado ou não instalado

    ModoManejo modo = ModoManejo::Gatilho;
    uint8_t intervaloTurnoDias = 1;
    double tempoMaximoMin = 240.0;
    double tempoManualMin = 60.0;      // usado no modo manual

    double capacidadeCampo = 32.0;
    double pontoMurcha = 18.0;
    double densidade = 1.2;
    double profundidadeRaiz = 40.0;
    double fatorF = 0.5;
    double eficiencia = 0.9;

    double vazaoEmissorLh = 2.3;
    double emissoresPorPlanta = 2.0;
    double espacamentoLinhasM = 3.5;
    double espacamentoPlantasM = 1.0;
    double areaMolhadaPct = 40.0;

    uint16_t anoPlantio = 2020;
    uint8_t mesPlantio = 1;

    double avancoMin = 5.0;
    double limpezaMin = 10.0;
};

struct ConfigTanque {
    char nome[24] = "";
    double agitacaoAntesMin = 5.0;     // agitador liga antes da injeção
    double agitacaoLigadoMin = 0.0;    // ciclo durante a injeção; 0 = contínuo
    double agitacaoDesligadoMin = 0.0;
};

// Uma aplicação de fertirrigação: data, tanque e tempo de injeção por setor.
struct Aplicacao {
    uint16_t id = 0;                         // 0 = posição vazia
    uint32_t data = 0;                       // AAAAMMDD
    uint8_t tanque = 0;                      // 0..2
    uint16_t injecaoSeg[MAX_SETORES] = {0};  // 0 = setor fora desta aplicação
};

struct Config {
    ConfigGeral geral;
    uint8_t numSetores = 8;
    ConfigSetor setores[MAX_SETORES];
    ConfigTanque tanques[MAX_TANQUES];
    Aplicacao aplicacoes[MAX_APLICACOES];
    TabelaKc kc;
    uint16_t proximoIdAplicacao = 1;
};

// Preenche os padrões de bancada: setores S1..S8 ativos, nomes e saídas.
void configPadrao(Config& c);

// Corrige valores fora da faixa. Retorna quantos campos foram corrigidos.
int validarConfig(Config& c);

// Parâmetros do balanço hídrico de um setor a partir do cadastro.
ParametrosSetor parametrosBalanco(const ConfigSetor& s, const ConfigGeral& g);

// Saída física de cada função auxiliar.
inline int saidaTanque(const ConfigGeral& g, int tanque) { return g.saidaTanque[tanque]; }
inline int saidaAgitador(const ConfigGeral& g, int tanque) { return g.saidaAgitador[tanque]; }
// true se a saída "n" é de alguma função auxiliar (bomba, injeção, tanques...).
bool saidaAuxiliar(const ConfigGeral& g, int n);
// Saída usada por um setor instalado ou por uma função auxiliar.
bool saidaEmUso(const Config& c, int n);

}  // namespace siir
