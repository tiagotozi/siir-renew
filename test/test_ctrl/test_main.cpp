// Testes da lógica de controle (lib/siir_ctrl) com hardware simulado.
// Cada teste roda o controlador segundo a segundo, como no ESP32.
//
// No PC:  pio test -e native -f test_ctrl
#include <unity.h>

#include <string.h>

#include "siir_ctrl.h"
#include "simulacao.h"

using namespace siir;

void setUp() {}
void tearDown() {}

namespace {

uint32_t epoch(int ano, int mes, int dia, int h, int m, int s = 0) {
    DataHora d;
    d.ano = ano;
    d.mes = mes;
    d.dia = dia;
    d.hora = h;
    d.minuto = m;
    d.segundo = s;
    return paraEpoch(d);
}

// Ambiente completo de simulação: cadastro, hardware, FRAM, registro e controlador.
struct Bancada {
    Config cfg;
    HardwareSimulado hw;
    MemoriaRam mem;
    RegistroMemoria reg;
    Controlador* c;
    uint32_t t;

    explicit Bancada(int setores = 3) : hw(&cfg), c(nullptr), t(epoch(2026, 12, 10, 12, 0)) {
        configPadrao(cfg);
        cfg.numSetores = static_cast<uint8_t>(setores);
        for (int i = 0; i < MAX_SETORES; ++i) cfg.setores[i].ativo = i < setores;
        cfg.geral.modoManual = true;
        cfg.geral.horaInicio = 18;
        cfg.geral.minutoInicio = 0;
        cfg.geral.tempoEstabilizacaoSeg = 60;
        cfg.geral.sobreposicaoSeg = 8;
        cfg.geral.chuvaInterrompeMmH = 5.0;
        for (int i = 0; i < MAX_SETORES; ++i) cfg.setores[i].tempoManualMin = 10.0;
        hw.clima.tempOk = true;
        hw.clima.temp = 25.0;
        hw.clima.urOk = true;
        hw.clima.ur = 60.0;
        hw.clima.tempReservaOk = true;
        hw.clima.tempReserva = 25.0;
    }
    ~Bancada() { delete c; }

    void ligar() {
        delete c;
        c = new Controlador(cfg, hw, &mem, &reg);
        c->iniciar(t, true);
    }
    // Simula uma queda de energia: o controlador some e volta depois de "segundos".
    void quedaDeEnergia(uint32_t segundos) {
        delete c;
        c = nullptr;
        hw.escreverSaidas(0);
        t += segundos;
        ligar();
    }
    void avancar(uint32_t segundos) {
        for (uint32_t i = 0; i < segundos; ++i) {
            ++t;
            c->tick(t, true);
        }
    }
    void ate(int h, int m, int s = 0) {
        DataHora d = deEpoch(t);
        d.hora = h;
        d.minuto = m;
        d.segundo = s;
        uint32_t alvo = paraEpoch(d);
        if (alvo <= t) alvo += 86400UL;
        avancar(alvo - t);
    }
    bool ligada(int saida) const { return saidaLigada(hw.saidas, saida); }
    const ItemFila& item(int i) const { return c->estado().fila.itens[i]; }
    SituacaoItem situacao(int i) const { return static_cast<SituacaoItem>(item(i).situacao); }
    EstadoFila estadoFila() const { return c->estadoFila(); }
    int agendarFert(int setor, int tanque, uint16_t injecaoSeg, uint32_t data = 20261210) {
        for (int a = 0; a < MAX_APLICACOES; ++a) {
            if (cfg.aplicacoes[a].id != 0) continue;
            cfg.aplicacoes[a] = Aplicacao();
            cfg.aplicacoes[a].id = cfg.proximoIdAplicacao++;
            cfg.aplicacoes[a].data = data;
            cfg.aplicacoes[a].tanque = static_cast<uint8_t>(tanque);
            cfg.aplicacoes[a].injecaoSeg[setor] = injecaoSeg;
            if (c) c->configAlterada();
            return a;
        }
        return -1;
    }
    uint16_t feito(int slot, int setor) const { return c->estado().aplicacoes[slot].feitoSeg[setor]; }
};

}  // namespace

// ===================================================================== fila e troca

void test_fila_manual_roda_os_setores_em_ordem() {
    Bancada b;
    b.ligar();
    b.ate(17, 59, 59);
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
    b.avancar(2);  // 18:00:01
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Executando);
    TEST_ASSERT_EQUAL_INT(3, b.c->estado().fila.n);
    TEST_ASSERT_TRUE(b.ligada(0));
    TEST_ASSERT_TRUE(b.ligada(SAIDA_BOMBA));
    TEST_ASSERT_FALSE(b.ligada(1));

    b.ate(18, 10, 3);  // troca para o setor 2: os dois abertos
    TEST_ASSERT_TRUE(b.ligada(0));
    TEST_ASSERT_TRUE(b.ligada(1));
    b.ate(18, 10, 12);  // depois da sobreposição de 8 s, o setor 1 fecha
    TEST_ASSERT_FALSE(b.ligada(0));
    TEST_ASSERT_TRUE(b.ligada(1));

    b.ate(18, 40, 0);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Concluida);
    for (int i = 0; i < 3; ++i) {
        TEST_ASSERT_TRUE(b.situacao(i) == SituacaoItem::Concluido);
        TEST_ASSERT_EQUAL_INT(600, b.item(i).aplicadoSeg);
    }
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
    TEST_ASSERT_EQUAL_INT(0, b.hw.violacoes);
}

void test_fim_da_fila_desliga_bomba_antes_da_valvula() {
    Bancada b(1);
    b.ligar();
    b.ate(18, 10, 2);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Concluida);
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
    TEST_ASSERT_TRUE(b.ligada(0));  // válvula ainda aberta
    b.avancar(10);
    TEST_ASSERT_FALSE(b.ligada(0));
}

void test_ordem_fertirrigacao_por_tanque_depois_agua() {
    Bancada b(5);
    b.agendarFert(3, 2, 60);
    b.agendarFert(1, 0, 60);
    b.agendarFert(4, 0, 60);
    b.ligar();
    b.ate(18, 0, 5);
    const FilaDia& f = b.c->estado().fila;
    TEST_ASSERT_EQUAL_INT(5, f.n);
    // tanque 1 (setores 2 e 5), tanque 3 (setor 4), depois só água (1 e 3)
    TEST_ASSERT_EQUAL_INT(1, f.itens[0].setor);
    TEST_ASSERT_EQUAL_INT(4, f.itens[1].setor);
    TEST_ASSERT_EQUAL_INT(3, f.itens[2].setor);
    TEST_ASSERT_EQUAL_INT(0, f.itens[3].setor);
    TEST_ASSERT_EQUAL_INT(2, f.itens[4].setor);
}

void test_setor_pausado_fica_fora_da_fila() {
    Bancada b(3);
    b.cfg.setores[1].ativo = false;
    b.ligar();
    b.ate(18, 0, 5);
    TEST_ASSERT_EQUAL_INT(2, b.c->estado().fila.n);
    TEST_ASSERT_EQUAL_INT(0, b.item(0).setor);
    TEST_ASSERT_EQUAL_INT(2, b.item(1).setor);
}

// ===================================================================== fertirrigação

void test_fertirrigacao_avanco_injecao_limpeza() {
    Bancada b(1);
    b.cfg.setores[0].tempoManualMin = 0;  // sem demanda: irriga só para fertirrigar (E3)
    b.cfg.setores[0].avancoMin = 5;
    b.cfg.setores[0].limpezaMin = 10;
    b.cfg.tanques[1].agitacaoAntesMin = 2;
    const int slot = b.agendarFert(0, 1, 120);
    b.ligar();

    b.ate(18, 0, 1);
    TEST_ASSERT_EQUAL_INT(1, b.c->estado().fila.n);
    TEST_ASSERT_EQUAL_INT(5 * 60 + 120 + 10 * 60, b.item(0).totalSeg);  // estendido (E2)
    TEST_ASSERT_TRUE(b.item(0).motivo & MOTIVO_MIN_FERT);

    b.ate(18, 2, 30);  // avanço, sem agitador ainda
    TEST_ASSERT_FALSE(b.ligada(saidaAgitador(b.cfg.geral, 1)));
    TEST_ASSERT_FALSE(b.ligada(SAIDA_INJETORA));
    b.ate(18, 3, 30);  // faltam menos de 2 min de água: agitador liga
    TEST_ASSERT_TRUE(b.ligada(saidaAgitador(b.cfg.geral, 1)));
    TEST_ASSERT_FALSE(b.ligada(SAIDA_INJETORA));
    b.ate(18, 6, 0);  // injetando
    TEST_ASSERT_TRUE(b.ligada(SAIDA_INJETORA));
    TEST_ASSERT_TRUE(b.ligada(saidaTanque(b.cfg.geral, 1)));
    TEST_ASSERT_FALSE(b.ligada(saidaTanque(b.cfg.geral, 0)));
    TEST_ASSERT_TRUE(b.ligada(saidaAgitador(b.cfg.geral, 1)));
    b.ate(18, 8, 0);  // limpeza: só água
    TEST_ASSERT_FALSE(b.ligada(SAIDA_INJETORA));
    TEST_ASSERT_FALSE(b.ligada(saidaAgitador(b.cfg.geral, 1)));
    TEST_ASSERT_TRUE(b.ligada(0));

    b.ate(18, 20, 0);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Concluido);
    TEST_ASSERT_EQUAL_INT(120, b.item(0).injetadoSeg);
    TEST_ASSERT_EQUAL_INT(120, b.feito(slot, 0));
    TEST_ASSERT_EQUAL_INT(120, b.hw.segundosLigada[SAIDA_INJETORA]);
    TEST_ASSERT_EQUAL_INT(0, b.hw.violacoes);
}

void test_fertirrigacao_com_demanda_maior_mantem_demanda() {
    Bancada b(1);
    b.cfg.setores[0].tempoManualMin = 60;
    b.agendarFert(0, 0, 120);
    b.ligar();
    b.ate(18, 0, 1);
    TEST_ASSERT_EQUAL_INT(3600, b.item(0).totalSeg);
    // água = 60 min - injeção - limpeza; a injeção acontece no fim
    TEST_ASSERT_EQUAL_INT(3600 - 120 - 600, b.item(0).alvoFaseSeg);
    b.ate(19, 1, 0);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Concluido);
    TEST_ASSERT_EQUAL_INT(3600, b.item(0).aplicadoSeg);
}

void test_injecao_pulada_sem_pressao_fica_pendente_e_volta_no_dia_seguinte() {
    Bancada b(1);
    b.cfg.setores[0].tempoManualMin = 0;
    const int slot = b.agendarFert(0, 0, 120);
    b.ligar();
    b.ate(18, 4, 55);  // perto do fim do avanço de 5 min, a pressão cai por alguns segundos
    b.hw.pressaoBar = 0.4;
    b.avancar(10);
    b.hw.pressaoBar = 2.5;
    TEST_ASSERT_EQUAL_INT(1, b.item(0).injecaoPulada);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::PressaoInjecao));
    TEST_ASSERT_EQUAL_INT(1, b.reg.contar(TipoEvento::InjecaoPulada));
    b.ate(18, 30, 0);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Concluido);  // a água foi feita
    TEST_ASSERT_EQUAL_INT(0, b.feito(slot, 0));
    TEST_ASSERT_EQUAL_INT(0, b.hw.segundosLigada[SAIDA_INJETORA]);

    b.ate(18, 0, 5);  // dia seguinte: a aplicação pendente volta para a fila
    TEST_ASSERT_EQUAL_INT(1, b.c->estado().fila.n);
    TEST_ASSERT_EQUAL_INT(slot, b.item(0).aplicacaoSlot);
    b.ate(18, 30, 0);
    TEST_ASSERT_EQUAL_INT(120, b.feito(slot, 0));
}

void test_injecao_interrompida_guarda_o_que_foi_feito() {
    Bancada b(1);
    b.cfg.setores[0].tempoManualMin = 0;
    const int slot = b.agendarFert(0, 0, 300);
    b.ligar();
    b.ate(18, 6, 0);  // 60 s de injeção
    TEST_ASSERT_TRUE(b.ligada(SAIDA_INJETORA));
    b.hw.correnteA = 0.5;  // bomba perdendo carga: corta a injeção na hora
    b.avancar(1);
    TEST_ASSERT_FALSE(b.ligada(SAIDA_INJETORA));
    b.avancar(3);
    b.hw.correnteA = 12.0;
    TEST_ASSERT_EQUAL_INT(1, b.reg.contar(TipoEvento::InjecaoInterrompida));
    b.ate(18, 30, 0);
    TEST_ASSERT_TRUE(b.feito(slot, 0) >= 59 && b.feito(slot, 0) <= 61);
    TEST_ASSERT_EQUAL_INT(0, b.hw.violacoes);
}

void test_aplicacao_vencida_sai_da_fila() {
    Bancada b(1);
    b.cfg.setores[0].tempoManualMin = 0;
    b.cfg.geral.diasMaxPendente = 2;
    b.agendarFert(0, 0, 120, 20261205);  // 5 dias atrás
    b.ligar();
    b.ate(18, 0, 5);
    TEST_ASSERT_EQUAL_INT(0, b.c->estado().fila.n);
}

// ===================================================================== falhas

void test_pressao_baixa_falha_o_setor_e_segue() {
    Bancada b(2);
    b.ligar();
    b.ate(18, 3, 0);
    b.hw.pressaoBar = 0.3;  // cano rompido
    b.avancar(16);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Falha);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::PressaoBaixa));
    TEST_ASSERT_EQUAL_INT(1, b.c->estado().fila.atual);
    TEST_ASSERT_TRUE(b.ligada(1));
    TEST_ASSERT_TRUE(b.item(0).aplicadoSeg > 170 && b.item(0).aplicadoSeg < 200);
    b.hw.pressaoBar = 2.5;
    b.ate(18, 20, 0);
    TEST_ASSERT_TRUE(b.situacao(1) == SituacaoItem::Concluido);
}

void test_pressao_ignorada_durante_estabilizacao() {
    Bancada b(1);
    b.hw.pressaoBar = 0.2;
    b.ligar();
    b.ate(18, 0, 50);  // 50 s: ainda estabilizando
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::EmAndamento);
    b.hw.pressaoBar = 2.5;
    b.ate(18, 11, 0);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Concluido);
}

void test_bomba_a_seco_suspende_e_retoma_por_comando() {
    Bancada b(2);
    b.ligar();
    b.ate(18, 4, 0);
    b.hw.correnteA = 0.5;
    b.avancar(31);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Suspensa);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::BombaSeco));
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
    TEST_ASSERT_FALSE(b.ligada(0));
    const uint32_t antes = b.item(0).aplicadoSeg;
    b.avancar(600);  // fica parada
    TEST_ASSERT_EQUAL_INT(antes, b.item(0).aplicadoSeg);

    b.hw.correnteA = 12.0;
    TEST_ASSERT_TRUE(b.c->retomar());
    b.avancar(2);
    TEST_ASSERT_TRUE(b.ligada(SAIDA_BOMBA));
    TEST_ASSERT_TRUE(b.ligada(0));
    TEST_ASSERT_FALSE(b.c->alarmes().ativo(CodigoAlarme::BombaSeco));
    b.ate(18, 40, 0);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Concluida);
    TEST_ASSERT_EQUAL_INT(600, b.item(0).aplicadoSeg);
}

void test_contator_sem_retorno_suspende() {
    Bancada b(1);
    b.cfg.geral.usaRetornoContator = true;
    b.hw.contatorObedece = false;
    b.ligar();
    b.ate(18, 0, 10);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Suspensa);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::ContatorSemRetorno));
}

void test_emergencia_desliga_tudo_e_so_volta_por_comando() {
    Bancada b(2);
    b.cfg.setores[0].tempoManualMin = 0;
    b.agendarFert(0, 0, 300);
    b.ligar();
    b.ate(18, 6, 0);
    TEST_ASSERT_TRUE(b.ligada(SAIDA_INJETORA));
    b.hw.emergencia = true;
    b.avancar(1);
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(b.hw.saidas));
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Emergencia);
    TEST_ASSERT_FALSE(b.c->retomar());  // botão ainda acionado
    b.hw.emergencia = false;
    b.avancar(30);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Emergencia);
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(b.hw.saidas));
    TEST_ASSERT_TRUE(b.c->retomar());
    b.avancar(1);
    TEST_ASSERT_TRUE(b.ligada(0));
    // Injeção interrompida: refaz o avanço antes de injetar o restante.
    TEST_ASSERT_TRUE(static_cast<FaseItem>(b.item(0).fase) == FaseItem::Agua);
    TEST_ASSERT_EQUAL_INT(300, b.item(0).alvoFaseSeg);
}

void test_chuva_forte_interrompe_a_fila() {
    Bancada b(3);
    b.ligar();
    b.ate(18, 5, 0);
    b.hw.pulsosPendentes = 24;  // 6 mm de uma vez
    b.avancar(1);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::InterrompidaChuva);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Interrompido);
    TEST_ASSERT_TRUE(b.situacao(1) == SituacaoItem::NaoAtendido);
    TEST_ASSERT_TRUE(b.situacao(2) == SituacaoItem::NaoAtendido);
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
    b.avancar(20);
    TEST_ASSERT_FALSE(b.ligada(0));

    // Ainda chovendo: "irrigar agora" é pedido do produtor e não é cortado.
    TEST_ASSERT_TRUE(b.c->irrigarAgora(1, 3));
    b.avancar(60);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Executando);
    TEST_ASSERT_TRUE(b.ligada(1));
}

void test_relogio_invalido_nao_inicia_fila() {
    Bancada b(1);
    b.ligar();
    b.ate(17, 59, 0);
    for (int i = 0; i < 300; ++i) b.c->tick(++b.t, false);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::RelogioInvalido));
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
    b.avancar(5);  // hora acertada, ainda dentro da janela de 2 h: a fila roda
    TEST_ASSERT_FALSE(b.c->alarmes().ativo(CodigoAlarme::RelogioInvalido));
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Executando);
}

// ===================================================================== comandos

void test_parar_e_retomar() {
    Bancada b(2);
    b.ligar();
    b.ate(18, 4, 0);
    TEST_ASSERT_TRUE(b.c->pararTudo());
    b.avancar(1);
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(b.hw.saidas));
    b.avancar(300);
    TEST_ASSERT_TRUE(b.c->retomar());
    b.ate(18, 30, 0);  // 5 min parado: termina às 18:25 em vez de 18:20
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Concluida);
    TEST_ASSERT_EQUAL_INT(600, b.item(0).aplicadoSeg);
    TEST_ASSERT_EQUAL_INT(600, b.item(1).aplicadoSeg);
}

void test_pular_setor() {
    Bancada b(2);
    b.ligar();
    b.ate(18, 2, 0);
    TEST_ASSERT_TRUE(b.c->pularSetor());
    b.avancar(1);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Pulado);
    TEST_ASSERT_TRUE(b.ligada(1));
}

void test_irrigar_agora_e_tirar_da_fila() {
    Bancada b(3);
    b.ligar();
    b.ate(10, 0, 0);
    TEST_ASSERT_TRUE(b.c->irrigarAgora(2, 5));
    b.avancar(1);
    TEST_ASSERT_TRUE(b.ligada(2));
    b.ate(10, 6, 0);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Concluida);
    TEST_ASSERT_EQUAL_INT(300, b.item(0).aplicadoSeg);

    // À tarde a fila programada desconta os 5 min já aplicados no setor 3.
    b.ate(18, 0, 5);
    TEST_ASSERT_EQUAL_INT(3, b.c->estado().fila.n);
    TEST_ASSERT_EQUAL_INT(300, b.item(2).totalSeg);
    TEST_ASSERT_TRUE(b.c->tirarDaFila(1));
    b.ate(18, 30, 0);
    TEST_ASSERT_TRUE(b.situacao(1) == SituacaoItem::Cancelado);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Concluida);
}

// ===================================================================== queda de energia

void test_queda_durante_injecao_completa_so_o_que_faltou() {
    Bancada b(1);
    b.cfg.setores[0].tempoManualMin = 0;
    const int slot = b.agendarFert(0, 0, 120);
    b.ligar();
    b.ate(18, 6, 0);  // 60 s injetados
    TEST_ASSERT_TRUE(b.ligada(SAIDA_INJETORA));
    b.quedaDeEnergia(300);
    TEST_ASSERT_EQUAL_INT(1, b.reg.contar(TipoEvento::Retomada));
    b.avancar(1);
    TEST_ASSERT_TRUE(b.ligada(0));
    TEST_ASSERT_FALSE(b.ligada(SAIDA_INJETORA));  // refaz o avanço primeiro
    b.ate(19, 0, 0);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Concluido);
    const uint16_t f = b.feito(slot, 0);
    TEST_ASSERT_TRUE(f >= 119 && f <= 121);  // não duplica o adubo
    TEST_ASSERT_TRUE(b.hw.segundosLigada[SAIDA_INJETORA] >= 119 &&
                     b.hw.segundosLigada[SAIDA_INJETORA] <= 122);
}

void test_queda_durante_agua_completa_o_restante() {
    Bancada b(1);
    b.ligar();
    b.ate(18, 4, 0);
    b.quedaDeEnergia(120);
    b.ate(18, 30, 0);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Concluido);
    const uint32_t a = b.item(0).aplicadoSeg;
    TEST_ASSERT_TRUE(a >= 599 && a <= 660);  // pode repetir até o último salvamento
}

void test_queda_que_passa_do_horario_seguinte_encerra_a_fila() {
    Bancada b(2);
    b.ligar();
    b.ate(18, 4, 0);
    b.quedaDeEnergia(25 * 3600);  // volta às 19:04 do dia seguinte
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::FilaNaoConcluida));
    TEST_ASSERT_TRUE(b.reg.contar(TipoEvento::SetorNaoAtendido) >= 1);
    b.avancar(5);
    // ainda dentro da janela de 2 h: a fila do novo dia começa
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Executando);
}

void test_persistencia_usa_o_outro_espaco_se_um_corromper() {
    Bancada b(1);
    b.ligar();
    b.ate(18, 4, 0);
    b.c->salvarAgora();
    b.avancar(1);
    b.c->salvarAgora();
    // Corrompe o espaço mais recente.
    EstadoOperacao e;
    Persistencia p(&b.mem);
    TEST_ASSERT_TRUE(p.carregar(e));
    const uint32_t seq = p.sequencia();
    MemoriaRam copia;
    memcpy(copia.dados, b.mem.dados, MemoriaRam::TAMANHO);
    Persistencia p2(&copia);
    p2.carregar(e);
    // Estraga um byte de cada espaço por vez e confere que o outro é usado.
    for (int esp = 0; esp < 2; ++esp) {
        memcpy(copia.dados, b.mem.dados, MemoriaRam::TAMANHO);
        copia.dados[esp * PERSIST_ESPACO + 100] ^= 0xFF;
        Persistencia p3(&copia);
        TEST_ASSERT_TRUE(p3.carregar(e));
        TEST_ASSERT_TRUE(p3.sequencia() == seq || p3.sequencia() == seq - 1);
    }
}

// ===================================================================== balanço e dia

void test_dia_fechado_gera_demanda_no_turno_fixo() {
    Bancada b(1);
    b.cfg.geral.modoManual = false;
    b.cfg.setores[0].modo = ModoManejo::TurnoFixo;
    b.cfg.setores[0].intervaloTurnoDias = 1;
    b.hw.clima.temp = 30.0;
    b.ligar();
    // Dia quente: mínima de 18 °C de madrugada.
    b.ate(23, 59, 0);
    b.hw.clima.temp = 18.0;
    b.ate(4, 0, 0);  // passou da meia-noite: 10/12 fechado
    TEST_ASSERT_EQUAL_INT(1, b.reg.contar(TipoEvento::DiaFechado));
    TEST_ASSERT_EQUAL_INT(1, b.reg.nBalancos);
    const ResumoDia& r = b.c->estado().setores[0].ultimo;
    TEST_ASSERT_EQUAL_UINT32(20261210, r.data);
    TEST_ASSERT_TRUE(r.irrigar);
    TEST_ASSERT_TRUE(r.tempoMin > 10.0f);
    TEST_ASSERT_TRUE(b.c->estado().ultimoMetodoEto == static_cast<uint8_t>(MetodoEto::RedeNeural));

    b.ate(18, 0, 5);
    TEST_ASSERT_EQUAL_INT(1, b.c->estado().fila.n);
    TEST_ASSERT_TRUE(b.item(0).motivo & MOTIVO_DEMANDA);
    const double cta = b.c->ctaSetor(0);
    b.ate(23, 0, 0);
    TEST_ASSERT_TRUE(b.situacao(0) == SituacaoItem::Concluido);
    TEST_ASSERT_DOUBLE_WITHIN(0.05, cta, b.c->estado().setores[0].laa);
}

void test_sem_ur_usa_hargreaves_e_alarma() {
    Bancada b(1);
    b.hw.clima.urOk = false;
    b.ligar();
    b.ate(0, 30, 0);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::SensorUr));
    TEST_ASSERT_TRUE(b.c->estado().ultimoMetodoEto == static_cast<uint8_t>(MetodoEto::Hargreaves));
}

void test_sem_nenhum_sensor_de_clima_usa_tabela_de_referencia() {
    // Instalação nova sem estação (ou estação queimada desde o primeiro dia): o balanço
    // precisa andar com a ETo de referência do cadastro, senão nunca irriga.
    Bancada b(1);
    b.cfg.geral.modoManual = false;
    b.hw.clima = LeituraClima();  // nada responde
    b.ligar();
    b.ate(0, 30, 0);  // fecha 10/12
    TEST_ASSERT_TRUE(b.c->estado().ultimoMetodoEto == static_cast<uint8_t>(MetodoEto::Referencia));
    TEST_ASSERT_DOUBLE_WITHIN(1e-4, b.cfg.geral.etoReferencia[11], b.c->estado().ultimaEto);
    TEST_ASSERT_TRUE(b.c->estado().setores[0].ultimo.etc > 0.0f);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::SensorTemperatura));
}

void test_placa_de_reles_sem_resposta_suspende_e_so_volta_por_comando() {
    Bancada b;
    b.ligar();
    b.ate(18, 3, 0);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Executando);
    b.hw.saidasOk = false;
    b.avancar(1);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Suspensa);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::SaidasFalha));
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
    TEST_ASSERT_FALSE(b.c->retomar());          // ainda sem comunicação
    TEST_ASSERT_FALSE(b.c->irrigarAgora(1, 5));
    b.avancar(60);
    b.hw.saidasOk = true;
    b.avancar(5);
    TEST_ASSERT_FALSE(b.c->alarmes().ativo(CodigoAlarme::SaidasFalha));
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Suspensa);  // não volta sozinha
    TEST_ASSERT_TRUE(b.c->retomar());
    b.avancar(2);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Executando);
    TEST_ASSERT_TRUE(b.ligada(SAIDA_BOMBA));
}

void test_fila_nao_comeca_com_placa_de_reles_sem_resposta() {
    Bancada b;
    b.hw.saidasOk = false;
    b.ligar();
    b.ate(18, 0, 30);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Suspensa);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::SaidasFalha));
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
}

void test_bomba_ligada_sem_comando_alarma() {
    Bancada b;
    b.cfg.geral.usaRetornoContator = true;
    b.ligar();
    b.avancar(5);
    b.hw.contatorForcado = true;  // alguém pôs a chave em MAN
    b.avancar(5);
    TEST_ASSERT_FALSE(b.c->alarmes().ativo(CodigoAlarme::BombaSemComando));
    b.avancar(6);
    TEST_ASSERT_TRUE(b.c->alarmes().ativo(CodigoAlarme::BombaSemComando));
    b.hw.contatorForcado = false;
    b.avancar(1);
    TEST_ASSERT_FALSE(b.c->alarmes().ativo(CodigoAlarme::BombaSemComando));
}

void test_parada_longa_recomeca_solo_cheio() {
    Bancada b(1);
    b.cfg.geral.modoManual = false;
    b.ligar();
    b.ate(0, 30, 0);
    TEST_ASSERT_EQUAL_INT(1, b.c->estado().setores[0].inicializado);
    b.quedaDeEnergia(10 * 86400);
    TEST_ASSERT_EQUAL_INT(0, b.c->estado().setores[0].inicializado);
}

void test_intertravamento_nunca_violado_em_dez_dias() {
    Bancada b(4);
    b.cfg.geral.retroIntervaloHoras = 0.2;
    b.cfg.geral.retroDuracaoSeg = 30;
    for (int d = 0; d < 10; ++d) b.agendarFert(d % 4, d % 3, 90, somarDias(20261210, d));
    b.ligar();
    for (int d = 0; d < 10; ++d) {
        b.ate(18, 20, 0);
        if (d == 3) b.hw.pressaoBar = 0.5;
        if (d == 5) b.hw.pressaoBar = 2.5;
        if (d == 7) b.hw.pulsosPendentes = 40;
        b.ate(12, 0, 0);
    }
    TEST_ASSERT_EQUAL_INT(0, b.hw.violacoes);
    TEST_ASSERT_TRUE(b.reg.contar(TipoEvento::RetrolavagemIniciada) > 0);
    TEST_ASSERT_TRUE(b.hw.segundosLigada[SAIDA_INJETORA] > 0);
}

void test_uma_placa_de_reles_com_saidas_auxiliares_configuradas() {
    // Instalação pequena: 7 setores (S1..S7) e as auxiliares em S8..S16.
    Bancada b(2);
    ConfigGeral& g = b.cfg.geral;
    g.saidaBomba = 7;
    g.saidaInjetora = 8;
    g.saidaTanque[0] = 9;
    g.saidaTanque[1] = 10;
    g.saidaTanque[2] = 11;
    g.saidaAgitador[0] = 12;
    g.saidaAgitador[1] = 13;
    g.saidaAgitador[2] = 14;
    g.saidaRetrolavagem = 15;
    TEST_ASSERT_EQUAL_INT(0, validarConfig(b.cfg));
    b.cfg.setores[1].tempoManualMin = 0;
    b.agendarFert(1, 0, 60);
    b.ligar();
    b.ate(18, 1, 0);
    TEST_ASSERT_TRUE(b.ligada(7));        // bomba em S8
    TEST_ASSERT_FALSE(b.ligada(SAIDA_BOMBA));
    b.ate(18, 5, 30);                     // setor 2 vem primeiro (fertirrigação): injeção após 5 min
    TEST_ASSERT_TRUE(b.ligada(8));        // injetora em S9
    TEST_ASSERT_TRUE(b.ligada(9));        // tanque 1 em S10
    TEST_ASSERT_TRUE(b.ligada(12));       // agitador 1 em S13
    b.ate(18, 40, 0);
    TEST_ASSERT_TRUE(b.estadoFila() == EstadoFila::Concluida);
    TEST_ASSERT_EQUAL_INT(0, b.hw.violacoes);

    // Saída de setor em cima de uma auxiliar: o cadastro corrige para uma livre.
    b.cfg.setores[0].saida = 7;
    TEST_ASSERT_TRUE(validarConfig(b.cfg) > 0);
    TEST_ASSERT_FALSE(saidaAuxiliar(g, b.cfg.setores[0].saida));
    // Auxiliares repetidas voltam ao padrão.
    g.saidaInjetora = g.saidaBomba;
    validarConfig(b.cfg);
    TEST_ASSERT_EQUAL_INT(SAIDA_BOMBA, g.saidaBomba);
    TEST_ASSERT_EQUAL_INT(SAIDA_INJETORA, g.saidaInjetora);
}

int rodarTestes() {
    UNITY_BEGIN();
    RUN_TEST(test_fila_manual_roda_os_setores_em_ordem);
    RUN_TEST(test_fim_da_fila_desliga_bomba_antes_da_valvula);
    RUN_TEST(test_ordem_fertirrigacao_por_tanque_depois_agua);
    RUN_TEST(test_setor_pausado_fica_fora_da_fila);
    RUN_TEST(test_fertirrigacao_avanco_injecao_limpeza);
    RUN_TEST(test_fertirrigacao_com_demanda_maior_mantem_demanda);
    RUN_TEST(test_injecao_pulada_sem_pressao_fica_pendente_e_volta_no_dia_seguinte);
    RUN_TEST(test_injecao_interrompida_guarda_o_que_foi_feito);
    RUN_TEST(test_aplicacao_vencida_sai_da_fila);
    RUN_TEST(test_pressao_baixa_falha_o_setor_e_segue);
    RUN_TEST(test_pressao_ignorada_durante_estabilizacao);
    RUN_TEST(test_bomba_a_seco_suspende_e_retoma_por_comando);
    RUN_TEST(test_contator_sem_retorno_suspende);
    RUN_TEST(test_emergencia_desliga_tudo_e_so_volta_por_comando);
    RUN_TEST(test_chuva_forte_interrompe_a_fila);
    RUN_TEST(test_relogio_invalido_nao_inicia_fila);
    RUN_TEST(test_parar_e_retomar);
    RUN_TEST(test_pular_setor);
    RUN_TEST(test_irrigar_agora_e_tirar_da_fila);
    RUN_TEST(test_queda_durante_injecao_completa_so_o_que_faltou);
    RUN_TEST(test_queda_durante_agua_completa_o_restante);
    RUN_TEST(test_queda_que_passa_do_horario_seguinte_encerra_a_fila);
    RUN_TEST(test_persistencia_usa_o_outro_espaco_se_um_corromper);
    RUN_TEST(test_dia_fechado_gera_demanda_no_turno_fixo);
    RUN_TEST(test_sem_ur_usa_hargreaves_e_alarma);
    RUN_TEST(test_sem_nenhum_sensor_de_clima_usa_tabela_de_referencia);
    RUN_TEST(test_placa_de_reles_sem_resposta_suspende_e_so_volta_por_comando);
    RUN_TEST(test_fila_nao_comeca_com_placa_de_reles_sem_resposta);
    RUN_TEST(test_bomba_ligada_sem_comando_alarma);
    RUN_TEST(test_parada_longa_recomeca_solo_cheio);
    RUN_TEST(test_intertravamento_nunca_violado_em_dez_dias);
    RUN_TEST(test_uma_placa_de_reles_com_saidas_auxiliares_configuradas);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
    delay(2000);
    rodarTestes();
}
void loop() {}
#else
int main() { return rodarTestes(); }
#endif
