// Estado de operação: tudo o que precisa sobreviver a uma queda de energia
// (especificação, seção "Queda de energia"). É uma estrutura simples (POD),
// gravada inteira na FRAM com CRC, em dois espaços alternados.
#pragma once

#include <stdint.h>

#include "ctrl_tipos.h"

namespace siir {

enum class EstadoFila : uint8_t {
    Vazia = 0,          // nada para hoje
    Executando,
    Parada,             // "parar tudo" pelo botão ou celular; volta por comando
    Suspensa,           // bomba a seco ou contator sem retorno
    Emergencia,         // botão de emergência; volta por comando
    Concluida,
    InterrompidaChuva,
    Cancelada,          // substituída pela fila do dia seguinte
};

enum class FaseItem : uint8_t { Pendente = 0, Agua, Injecao, Limpeza, Concluido };

enum class SituacaoItem : uint8_t {
    Pendente = 0,
    EmAndamento,
    Concluido,
    Falha,
    Cancelado,      // tirado da fila pelo produtor
    Pulado,         // botão "pular setor"
    Interrompido,   // chuva ou fim do dia
    NaoAtendido,    // a fila acabou antes de chegar nele
};

// Motivos de um item estar na fila (bits).
static const uint8_t MOTIVO_DEMANDA = 1;
static const uint8_t MOTIVO_FERT = 2;
static const uint8_t MOTIVO_MANUAL = 4;
static const uint8_t MOTIVO_LIMITADO = 8;   // demanda cortada pelo tempo máximo
static const uint8_t MOTIVO_AGORA = 16;     // "irrigar agora" pelo celular
static const uint8_t MOTIVO_MIN_FERT = 32;  // tempo estendido para caber a fertirrigação

static const uint8_t SEM_APLICACAO = 0xFF;

struct ItemFila {
    uint8_t setor;
    uint8_t motivo;
    uint8_t tanque;
    uint8_t aplicacaoSlot;      // SEM_APLICACAO se não fertirriga
    uint8_t fase;               // FaseItem
    uint8_t situacao;           // SituacaoItem
    uint8_t injecaoPulada;
    uint8_t reservado;
    uint32_t totalSeg;          // planejado
    uint32_t demandaSeg;        // pedido pelo balanço (ou manual)
    uint32_t avancoSeg;
    uint32_t injecaoAlvoSeg;    // quanto falta injetar ao montar a fila
    uint32_t limpezaSeg;
    uint32_t segFase;           // segundos com água na fase atual
    uint32_t alvoFaseSeg;
    uint32_t aplicadoSeg;       // segundos com setor aberto e bomba ligada
    uint32_t injetadoSeg;
    uint32_t inicioEpoch;
    uint32_t fimEpoch;

    bool fertiliza() const { return aplicacaoSlot != SEM_APLICACAO; }
};

struct FilaDia {
    uint32_t data;              // AAAAMMDD em que foi montada
    uint32_t montadaEpoch;
    uint8_t n;
    uint8_t atual;              // índice do item em andamento
    uint8_t estado;             // EstadoFila
    uint8_t reservado;
    ItemFila itens[MAX_ITENS_FILA];
};

struct AcumuladorClima {
    uint32_t data;              // dia que está sendo acumulado (AAAAMMDD)
    uint16_t nTemp;
    uint16_t nUr;
    float tmin;
    float tmax;
    float somaUr;
    float chuvaMm;
    uint16_t minutosSemUr;
    uint16_t minutosSemTemp;
    // Hora corrente, para o registro horário.
    int16_t hora;
    uint16_t horaNTemp;
    uint16_t horaNUr;
    uint8_t horaUsouReserva;
    uint8_t reservado;
    float horaSomaTemp;
    float horaSomaUr;
    float horaChuva;
    // Chuva por minuto na última hora (interrupção por chuva).
    float chuvaMinuto[60];
    uint8_t idxMinuto;
    uint8_t reservado2[3];
};

struct ResumoDia {
    float tempoMin;             // a aplicar (já limitado)
    float tempoCalculadoMin;
    float etc;
    float laa;
    float irn;
    uint8_t irrigar;
    uint8_t limitado;
    uint8_t reservado[2];
    uint32_t data;              // dia fechado
};

struct EstadoSetor {
    float laa;                  // lâmina atual, mm
    uint16_t diasDesdeIrrigacao;
    uint8_t inicializado;       // 0 = começar com solo cheio
    uint8_t reservado;
    ResumoDia ultimo;
    float aplicadoHojeMin;
};

struct StatusAplicacao {
    uint16_t id;                // id da aplicação a que se refere
    uint8_t vencida;
    uint8_t reservado;
    uint16_t feitoSeg[MAX_SETORES];
};

struct EstadoOperacao {
    uint32_t ultimoEpoch;           // último instante em operação
    uint32_t dataDia;               // dia corrente (AAAAMMDD)
    AcumuladorClima clima;
    EstadoSetor setores[MAX_SETORES];
    float etoMediaMes[12];
    uint16_t etoNMes[12];
    float ultimaEto;
    uint8_t ultimoMetodoEto;
    uint8_t suspensaoAteInicio;     // bomba a seco: só volta no próximo horário
    uint8_t reservado[2];
    uint32_t bombaSegDesdeRetro;
    uint32_t dataFilaMontada;       // evita montar duas filas no mesmo dia
    FilaDia fila;
    StatusAplicacao aplicacoes[MAX_APLICACOES];
};

// Zera o estado (início de fábrica).
void estadoInicial(EstadoOperacao& e);

}  // namespace siir
