// Controlador: fila do dia, sequência dos setores, fertirrigação, intertravamentos,
// falhas e retomada (especificação funcional v0, seções "Agenda do dia",
// "Sequência de um setor", "Falhas e reações" e "Queda de energia").
//
// Uso: chame iniciar() uma vez e tick() pelo menos uma vez por segundo, com a hora
// local em segundos (epoch local) e se o relógio é válido.
#pragma once

#include <stdint.h>

#include "alarmes.h"
#include "config.h"
#include "estado.h"
#include "hal.h"
#include "persistencia.h"

namespace siir {

enum class Comando : uint8_t {
    PararTudo = 1,
    Retomar = 2,
    PularSetor = 3,
    IrrigarAgora = 4,
    TirarDaFila = 5,
    IniciarFilaAgora = 6,
    BotaoParar = 7,
    BotaoPular = 8,
};

static const int MAX_EVENTOS_RECENTES = 64;

class Controlador {
public:
    Controlador(Config& cfg, Hardware& hw, Memoria* memoria, Registro* registro);

    void iniciar(uint32_t agora, bool relogioValido);
    void tick(uint32_t agora, bool relogioValido);

    // ---- comandos (celular e botões) ----
    bool pararTudo(bool botao = false);
    bool retomar();
    bool pularSetor(bool botao = false);
    bool irrigarAgora(int setor, double minutos);
    bool tirarDaFila(int indice);
    bool iniciarFilaAgora();
    void reconhecerAlarmes();
    // Avise depois de alterar o cadastro (Config).
    void configAlterada();
    // Grava o estado imediatamente (antes de reiniciar, por exemplo).
    void salvarAgora();

    // ---- consultas para a tela ----
    const EstadoOperacao& estado() const { return e_; }
    const Config& config() const { return cfg_; }
    const Alarmes& alarmes() const { return alarmes_; }
    Saidas saidas() const { return saidas_; }
    const LeituraEntradas& entradas() const { return entradas_; }
    const LeituraClima& ultimoClima() const { return clima_; }
    EstadoFila estadoFila() const { return static_cast<EstadoFila>(e_.fila.estado); }
    const ItemFila* itemAtual() const;
    uint32_t restanteItemSeg() const;
    uint32_t restanteFilaSeg() const;
    bool emTroca() const { return trocaRestante_ > 0; }
    bool retrolavando() const { return retroRestante_ > 0; }
    bool estabilizando() const;
    bool aguardandoInjecao() const;
    double ctaSetor(int s) const;
    double craSetor(int s) const;
    double intensidadeSetor(int s) const;
    // Copia os eventos mais recentes, do mais novo para o mais antigo.
    int eventosRecentes(Evento* saida, int maximo) const;
    uint32_t ultimoTick() const { return ultimoTick_; }
    bool memoriaOk() const { return !persist_.falhou(); }

private:
    // dia e clima
    void processarCalendario(uint32_t agora);
    void virarDia(uint32_t antigo, uint32_t novo, uint32_t agora);
    void fecharDia(uint32_t data, bool comDados, uint32_t agora);
    void processarMinuto(uint32_t agora);
    void verificarInicio(uint32_t agora);
    void verificarVencidas(uint32_t hoje, uint32_t agora);

    // fila
    void montarEIniciar(uint32_t agora, uint32_t hoje);
    void encerrarFilaAtiva(uint32_t agora);
    void iniciarItem(int indice, bool novo, uint32_t agora);
    void prepararRetomada(ItemFila& it);
    void atualizarFila(uint32_t dt, uint32_t agora);
    void concluirItem(SituacaoItem sit, int codigoAlarme, bool seguir, uint32_t agora);
    void falhaSetor(CodigoAlarme c, uint32_t agora);
    void suspender(CodigoAlarme c, uint32_t agora);
    void interromperPorChuva(double mm, uint32_t agora);
    void desligarTransitorios();
    bool proximoPendente(int depoisDe, int& indice) const;
    uint32_t aguaInicialSeg(const ItemFila& it) const;
    bool precisaInjetar(const ItemFila& it) const;
    bool injecaoPermitida() const;    // pressão e corrente na faixa
    bool filaAtiva() const;
    uint32_t restanteDoItem(const ItemFila& it) const;

    // saídas
    Saidas calcularSaidas() const;

    // utilidades
    void registrar(TipoEvento t, int setor, int codigo, double v1, double v2, uint32_t agora);
    void alarme(CodigoAlarme c, bool ativo, uint32_t agora, int setor = -1);
    void creditar(const ItemFila& it);
    void salvarSe(uint32_t dt);

    Config& cfg_;
    Hardware& hw_;
    Registro* reg_;
    Persistencia persist_;
    EstadoOperacao e_;
    Alarmes alarmes_;

    Saidas saidas_ = 0;
    LeituraEntradas entradas_;
    LeituraClima clima_;
    uint32_t ultimoTick_ = 0;
    uint32_t ultimoMinuto_ = 0;
    bool iniciado_ = false;
    bool relogioValido_ = false;
    uint32_t agora_ = 0;

    // transitórios (não precisam sobreviver a uma queda)
    uint32_t itemSeg_ = 0;          // segundos desde o início (ou retomada) do item
    uint32_t bombaSeg_ = 0;         // segundos com a bomba ligada sem parar
    int trocaSetorAnterior_ = -1;
    uint32_t trocaRestante_ = 0;
    int fimFilaSetor_ = -1;
    uint32_t fimFilaRestante_ = 0;
    uint32_t retroRestante_ = 0;
    uint32_t pressaoBaixaSeg_ = 0;
    uint32_t pressaoAltaSeg_ = 0;
    uint32_t correnteBaixaSeg_ = 0;
    uint32_t contatorSeg_ = 0;
    uint32_t semComandoSeg_ = 0;    // contator ligado com a saída da bomba desligada
    uint32_t injFalhaSeg_ = 0;
    uint32_t injBloqueioSeg_ = 0;

    bool sujo_ = false;
    uint32_t segDesdeSalvar_ = 0;

    Evento eventos_[MAX_EVENTOS_RECENTES];
    int nEventos_ = 0;
    int idxEvento_ = 0;
};

}  // namespace siir
