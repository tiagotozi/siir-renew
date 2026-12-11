#include "controlador.h"

#include <string.h>

#include "clima_acum.h"
#include "datas.h"
#include "kc.h"
#include "planejador.h"

namespace siir {

namespace {

inline FaseItem fase(const ItemFila& it) { return static_cast<FaseItem>(it.fase); }
inline SituacaoItem situacao(const ItemFila& it) { return static_cast<SituacaoItem>(it.situacao); }
inline void definirFase(ItemFila& it, FaseItem f, uint32_t alvo) {
    it.fase = static_cast<uint8_t>(f);
    it.segFase = 0;
    it.alvoFaseSeg = alvo;
}
inline uint32_t segParaMin(double min) { return min <= 0.0 ? 0 : static_cast<uint32_t>(min * 60.0 + 0.5); }

// Primeiro instante depois de "depois" em que o relógio marca hh:mm.
uint32_t proximoHorario(uint32_t depois, int hora, int minuto) {
    DataHora d = deEpoch(depois);
    d.hora = hora;
    d.minuto = minuto;
    d.segundo = 0;
    uint32_t t = paraEpoch(d);
    if (t <= depois) t += 86400UL;
    return t;
}

}  // namespace

Controlador::Controlador(Config& cfg, Hardware& hw, Memoria* memoria, Registro* registro)
    : cfg_(cfg), hw_(hw), reg_(registro), persist_(memoria) {
    estadoInicial(e_);
}

// ===================================================================== início

void Controlador::iniciar(uint32_t agora, bool relogioValido) {
    agora_ = agora;
    relogioValido_ = relogioValido && agora >= EPOCH_MINIMO_VALIDO;
    if (!persist_.carregar(e_)) {
        estadoInicial(e_);
        if (persist_.falhou()) alarme(CodigoAlarme::MemoriaFalha, true, agora);
    }
    sincronizarStatusAplicacoes(cfg_, e_);
    registrar(TipoEvento::Inicializacao, -1, 0, 0, 0, agora);

    if (!relogioValido_) {
        alarme(CodigoAlarme::RelogioInvalido, true, agora);
        // Sem hora não dá para saber se a fila ainda vale: fica parada até um comando.
        if (estadoFila() == EstadoFila::Executando) {
            prepararRetomada(e_.fila.itens[e_.fila.atual]);
            e_.fila.estado = static_cast<uint8_t>(EstadoFila::Parada);
        }
    } else {
        const uint32_t hoje = dataCompactaDeEpoch(agora);
        if (e_.dataDia == 0) {
            novoDiaClima(e_.clima, hoje);
            e_.dataDia = hoje;
        } else if (e_.dataDia != hoje) {
            virarDia(e_.dataDia, hoje, agora);
        }

        if (filaAtiva()) {
            const uint32_t fimPeriodo = proximoHorario(e_.fila.montadaEpoch, cfg_.geral.horaInicio,
                                                       cfg_.geral.minutoInicio);
            if (agora >= fimPeriodo) {
                encerrarFilaAtiva(agora);
            } else if (estadoFila() == EstadoFila::Executando) {
                ItemFila& it = e_.fila.itens[e_.fila.atual];
                prepararRetomada(it);
                iniciarItem(e_.fila.atual, false, agora);
                registrar(TipoEvento::Retomada, it.setor, 0, 0, 0, agora);
            }
        }
    }

    ultimoTick_ = agora;
    ultimoMinuto_ = agora / 60;
    iniciado_ = true;
    sujo_ = true;
    salvarSe(0);
}

// ===================================================================== tick

void Controlador::tick(uint32_t agora, bool relogioValido) {
    if (!iniciado_) iniciar(agora, relogioValido);
    agora_ = agora;

    uint32_t dt = 0;
    if (agora > ultimoTick_) dt = agora - ultimoTick_;
    if (dt > 120) dt = 0;  // relógio acertado: não conta o salto como tempo de irrigação
    ultimoTick_ = agora;

    const bool valido = relogioValido && agora >= EPOCH_MINIMO_VALIDO;
    if (valido != relogioValido_) {
        relogioValido_ = valido;
        alarme(CodigoAlarme::RelogioInvalido, !valido, agora);
        if (valido) ultimoMinuto_ = agora / 60;
    }

    entradas_ = hw_.lerEntradas();
    const uint32_t pulsos = hw_.lerPulsosChuva();
    if (pulsos > 0) somarChuva(e_.clima, pulsos * cfg_.geral.mmPorPulso);

    // Emergência: o hardware já cortou bomba e injeção; aqui a fila é cancelada.
    if (entradas_.emergenciaAtiva) {
        if (!alarmes_.ativo(CodigoAlarme::Emergencia)) {
            alarme(CodigoAlarme::Emergencia, true, agora);
            if (estadoFila() == EstadoFila::Executando || estadoFila() == EstadoFila::Parada ||
                estadoFila() == EstadoFila::Suspensa) {
                if (estadoFila() == EstadoFila::Executando)
                    prepararRetomada(e_.fila.itens[e_.fila.atual]);
                e_.fila.estado = static_cast<uint8_t>(EstadoFila::Emergencia);
                desligarTransitorios();
                sujo_ = true;
            }
        }
    } else if (alarmes_.ativo(CodigoAlarme::Emergencia)) {
        alarme(CodigoAlarme::Emergencia, false, agora);  // a fila só volta por comando
    }

    // Placa de relés sem resposta: o watchdog de hardware já derrubou as saídas; a fila
    // fica suspensa e só volta por comando, depois que a comunicação voltar.
    if (!entradas_.saidasOk) {
        if (!alarmes_.ativo(CodigoAlarme::SaidasFalha)) {
            if (estadoFila() == EstadoFila::Executando) suspender(CodigoAlarme::SaidasFalha, agora);
            else alarme(CodigoAlarme::SaidasFalha, true, agora);
        }
    } else if (alarmes_.ativo(CodigoAlarme::SaidasFalha)) {
        alarme(CodigoAlarme::SaidasFalha, false, agora);
    }

    if (relogioValido_) {
        processarCalendario(agora);
        const uint32_t minuto = agora / 60;
        if (minuto != ultimoMinuto_) {
            ultimoMinuto_ = minuto;
            processarMinuto(agora);
        }
        verificarInicio(agora);
    }

    if (estadoFila() == EstadoFila::Executando && cfg_.geral.chuvaInterrompeMmH > 0.0) {
        // "Irrigar agora" é um pedido explícito do produtor: a chuva não corta.
        const ItemFila* it = itemAtual();
        const bool pedidoManual = it && (it->motivo & MOTIVO_AGORA);
        const double h = chuvaUltimaHora(e_.clima);
        if (!pedidoManual && h >= cfg_.geral.chuvaInterrompeMmH) interromperPorChuva(h, agora);
    }

    atualizarFila(dt, agora);

    saidas_ = calcularSaidas();
    hw_.escreverSaidas(saidas_);

    if (saidaLigada(saidas_, cfg_.geral.saidaBomba)) {
        bombaSeg_ += dt;
        e_.bombaSegDesdeRetro += dt;
        semComandoSeg_ = 0;
    } else {
        bombaSeg_ = 0;
        // Contator fechado sem comando: chave em MAN, relé colado ou fio trocado.
        semComandoSeg_ = (cfg_.geral.usaRetornoContator && entradas_.contatorLigado) ? semComandoSeg_ + dt : 0;
    }
    const bool semComando = semComandoSeg_ >= 10;
    if (semComando != alarmes_.ativo(CodigoAlarme::BombaSemComando))
        alarme(CodigoAlarme::BombaSemComando, semComando, agora);

    e_.ultimoEpoch = agora;
    salvarSe(dt);
}

// ===================================================================== dia e clima

void Controlador::processarCalendario(uint32_t agora) {
    const uint32_t hoje = dataCompactaDeEpoch(agora);
    if (e_.dataDia == 0) {
        novoDiaClima(e_.clima, hoje);
        e_.dataDia = hoje;
        sujo_ = true;
    } else if (hoje != e_.dataDia) {
        virarDia(e_.dataDia, hoje, agora);
    }
}

void Controlador::virarDia(uint32_t antigo, uint32_t novo, uint32_t agora) {
    const int32_t lacuna = diferencaDias(antigo, novo);
    if (lacuna < 0) {
        // Relógio voltou para trás: só recomeça o acumulador.
        novoDiaClima(e_.clima, novo);
        e_.dataDia = novo;
        sujo_ = true;
        return;
    }
    fecharDia(antigo, true, agora);
    if (lacuna > static_cast<int32_t>(cfg_.geral.paradaLongaDias)) {
        // Parada longa (D12): o balanço recomeça com o solo cheio.
        for (int s = 0; s < MAX_SETORES; ++s) e_.setores[s].inicializado = 0;
    } else {
        for (int32_t d = 1; d < lacuna; ++d) fecharDia(somarDias(antigo, d), false, agora);
    }
    novoDiaClima(e_.clima, novo);
    e_.dataDia = novo;
    for (int s = 0; s < MAX_SETORES; ++s) e_.setores[s].aplicadoHojeMin = 0.0f;
    verificarVencidas(novo, agora);
    sujo_ = true;
}

void Controlador::fecharDia(uint32_t data, bool comDados, uint32_t agora) {
    int ano, mes, dia;
    dataDeCompacta(data, ano, mes, dia);

    ClimaDia c;
    if (comDados) {
        c = climaDoDia(e_.clima);
    } else {
        c.dia = dia;
        c.mes = mes;
    }
    // Sem sensor e sem média aprendida (instalação nova): tabela de referência do cadastro.
    double media = mediaMensal(e_, mes);
    const bool usaReferencia = media < 0.0 && cfg_.geral.etoReferencia[mes - 1] > 0.0f;
    if (usaReferencia) media = cfg_.geral.etoReferencia[mes - 1];
    EtoResultado eto = calcularEto(c, cfg_.geral.latitude, media);
    if (usaReferencia && eto.metodo == MetodoEto::MediaMensal) eto.metodo = MetodoEto::Referencia;
    if (eto.metodo == MetodoEto::RedeNeural || eto.metodo == MetodoEto::Hargreaves)
        atualizarMediaMensal(e_, mes, eto.valor);
    e_.ultimaEto = static_cast<float>(eto.valor);
    e_.ultimoMetodoEto = static_cast<uint8_t>(eto.metodo);
    const double chuva = comDados ? e_.clima.chuvaMm : 0.0;
    if (reg_) reg_->diaFechado(data, c, chuva, eto.valor, eto.metodo);

    const int nSet = cfg_.numSetores > MAX_SETORES ? MAX_SETORES : cfg_.numSetores;
    for (int s = 0; s < nSet; ++s) {
        const ConfigSetor& cs = cfg_.setores[s];
        EstadoSetor& es = e_.setores[s];
        BalancoHidrico b(parametrosBalanco(cs, cfg_.geral), es.inicializado ? es.laa : -1.0);
        if (es.inicializado) b.restaurar(es.laa, es.diasDesdeIrrigacao);
        const double kc = kcCafe(cfg_.kc, idadeEmMeses(cs.anoPlantio, cs.mesPlantio, ano, mes), mes);
        const double kl = coeficienteLocalizacao(cs.areaMolhadaPct);
        const ResultadoDia r = b.fecharDia(eto.valor, kc, kl, chuva);

        es.laa = static_cast<float>(b.laa());
        es.diasDesdeIrrigacao = static_cast<uint16_t>(b.diasDesdeIrrigacao());
        es.inicializado = 1;
        es.ultimo.tempoMin = static_cast<float>(r.tempoMin);
        es.ultimo.tempoCalculadoMin = static_cast<float>(r.tempoCalculadoMin);
        es.ultimo.etc = static_cast<float>(r.etc);
        es.ultimo.laa = static_cast<float>(r.laa);
        es.ultimo.irn = static_cast<float>(r.irn);
        es.ultimo.irrigar = r.irrigar ? 1 : 0;
        es.ultimo.limitado = r.limitadoPeloMaximo ? 1 : 0;
        es.ultimo.data = data;
        if (reg_) reg_->balancoDia(data, s, eto.valor, eto.metodo, kc, kl, r);
    }
    registrar(TipoEvento::DiaFechado, -1, static_cast<int>(eto.metodo), eto.valor, chuva, agora);
    sujo_ = true;
}

void Controlador::processarMinuto(uint32_t agora) {
    AcumuladorClima& a = e_.clima;
    const int hora = deEpoch(agora).hora;
    if (a.hora != hora) {
        if (a.hora >= 0 && reg_) {
            const double t = a.horaNTemp ? a.horaSomaTemp / a.horaNTemp : 0.0;
            const double u = a.horaNUr ? a.horaSomaUr / a.horaNUr : 0.0;
            reg_->climaHora(agora - (agora % 3600) - 3600, t, u, a.horaChuva, a.horaUsouReserva != 0,
                            a.horaNUr > 0);
        }
        a.hora = static_cast<int16_t>(hora);
        a.horaNTemp = 0;
        a.horaNUr = 0;
        a.horaSomaTemp = 0;
        a.horaSomaUr = 0;
        a.horaChuva = 0;
        a.horaUsouReserva = 0;
    }

    clima_ = hw_.lerClima();
    amostrarClima(a, clima_);
    avancarMinutoChuva(a);

    alarme(CodigoAlarme::SensorUr, a.minutosSemUr >= 10, agora);
    alarme(CodigoAlarme::SensorTemperatura, a.minutosSemTemp >= 10, agora);
}

void Controlador::verificarInicio(uint32_t agora) {
    const uint32_t hoje = dataCompactaDeEpoch(agora);
    if (e_.dataFilaMontada == hoje) return;
    const DataHora d = deEpoch(agora);
    const int desdeInicio =
        (d.hora * 60 + d.minuto) - (cfg_.geral.horaInicio * 60 + cfg_.geral.minutoInicio);
    // Janela de 2 h: se a energia voltar logo depois do horário, a fila ainda roda.
    if (desdeInicio >= 0 && desdeInicio < 120) montarEIniciar(agora, hoje);
}

void Controlador::verificarVencidas(uint32_t hoje, uint32_t agora) {
    sincronizarStatusAplicacoes(cfg_, e_);
    for (int a = 0; a < MAX_APLICACOES; ++a) {
        const Aplicacao& ap = cfg_.aplicacoes[a];
        StatusAplicacao& st = e_.aplicacoes[a];
        if (ap.id == 0 || st.vencida || ap.data == 0) continue;
        if (diferencaDias(ap.data, hoje) <= cfg_.geral.diasMaxPendente) continue;
        for (int s = 0; s < MAX_SETORES; ++s) {
            if (ap.injecaoSeg[s] > 0 && st.feitoSeg[s] < ap.injecaoSeg[s]) {
                st.vencida = 1;
                registrar(TipoEvento::FertirrigacaoVencida, s, ap.id, 0, 0, agora);
            }
        }
    }
}

// ===================================================================== fila

bool Controlador::filaAtiva() const {
    const EstadoFila f = estadoFila();
    return f == EstadoFila::Executando || f == EstadoFila::Parada || f == EstadoFila::Suspensa ||
           f == EstadoFila::Emergencia;
}

void Controlador::montarEIniciar(uint32_t agora, uint32_t hoje) {
    encerrarFilaAtiva(agora);
    e_.suspensaoAteInicio = 0;
    alarme(CodigoAlarme::BombaSeco, false, agora);
    alarme(CodigoAlarme::ContatorSemRetorno, false, agora);

    const int n = montarFila(cfg_, e_, hoje, agora);
    uint32_t total = 0;
    for (int i = 0; i < n; ++i) total += e_.fila.itens[i].totalSeg;
    registrar(TipoEvento::FilaMontada, -1, n, total / 60.0, 0, agora);
    if (n == 0) {
        sujo_ = true;
        return;
    }
    if (entradas_.emergenciaAtiva) {
        e_.fila.estado = static_cast<uint8_t>(EstadoFila::Emergencia);
    } else if (!entradas_.saidasOk) {
        alarme(CodigoAlarme::SaidasFalha, true, agora);
        e_.fila.estado = static_cast<uint8_t>(EstadoFila::Suspensa);
        e_.suspensaoAteInicio = 1;
    } else {
        e_.fila.estado = static_cast<uint8_t>(EstadoFila::Executando);
        registrar(TipoEvento::FilaIniciada, -1, n, 0, 0, agora);
        iniciarItem(0, true, agora);
    }
    sujo_ = true;
}

void Controlador::encerrarFilaAtiva(uint32_t agora) {
    if (!filaAtiva()) return;
    FilaDia& f = e_.fila;
    if (f.atual < f.n && situacao(f.itens[f.atual]) == SituacaoItem::EmAndamento) {
        concluirItem(SituacaoItem::Interrompido, 0, false, agora);
    }
    bool faltou = false;
    for (int i = 0; i < f.n; ++i) {
        if (situacao(f.itens[i]) == SituacaoItem::Pendente) {
            f.itens[i].situacao = static_cast<uint8_t>(SituacaoItem::NaoAtendido);
            registrar(TipoEvento::SetorNaoAtendido, f.itens[i].setor, 0, 0, 0, agora);
            faltou = true;
        }
    }
    if (faltou) alarme(CodigoAlarme::FilaNaoConcluida, true, agora);
    f.estado = static_cast<uint8_t>(EstadoFila::Cancelada);
    registrar(TipoEvento::FilaCancelada, -1, 0, 0, 0, agora);
    desligarTransitorios();
    sujo_ = true;
}

uint32_t Controlador::aguaInicialSeg(const ItemFila& it) const {
    if (!it.fertiliza()) return it.totalSeg;
    const uint32_t outros = it.injecaoAlvoSeg + it.limpezaSeg;
    uint32_t agua = it.totalSeg > outros ? it.totalSeg - outros : 0;
    if (agua < it.avancoSeg) agua = it.avancoSeg;
    return agua;
}

bool Controlador::precisaInjetar(const ItemFila& it) const {
    return it.fertiliza() && !it.injecaoPulada && it.injetadoSeg < it.injecaoAlvoSeg;
}

void Controlador::iniciarItem(int indice, bool novo, uint32_t agora) {
    FilaDia& f = e_.fila;
    if (indice < 0 || indice >= f.n) return;
    f.atual = static_cast<uint8_t>(indice);
    ItemFila& it = f.itens[indice];
    if (novo) {
        it.situacao = static_cast<uint8_t>(SituacaoItem::EmAndamento);
        definirFase(it, FaseItem::Agua, aguaInicialSeg(it));
        it.inicioEpoch = agora;
        registrar(TipoEvento::SetorIniciado, it.setor, it.motivo, it.totalSeg / 60.0, 0, agora);
    }
    itemSeg_ = 0;
    pressaoBaixaSeg_ = pressaoAltaSeg_ = correnteBaixaSeg_ = contatorSeg_ = 0;
    injFalhaSeg_ = injBloqueioSeg_ = 0;
    sujo_ = true;
}

void Controlador::prepararRetomada(ItemFila& it) {
    if (situacao(it) != SituacaoItem::EmAndamento) return;
    switch (fase(it)) {
        case FaseItem::Agua:
            // Avanço incompleto: a linha pode ter esvaziado, refaz o avanço inteiro.
            if (precisaInjetar(it) && it.segFase < it.avancoSeg) it.segFase = 0;
            break;
        case FaseItem::Injecao:
            // Refaz o avanço e injeta só o que faltava.
            definirFase(it, FaseItem::Agua, it.avancoSeg);
            break;
        case FaseItem::Limpeza:
            it.segFase = 0;  // refaz a limpeza completa
            break;
        default:
            break;
    }
}

bool Controlador::estabilizando() const {
    const uint32_t t = cfg_.geral.tempoEstabilizacaoSeg;
    return itemSeg_ < t || bombaSeg_ < t;
}

bool Controlador::injecaoPermitida() const {
    const ConfigGeral& g = cfg_.geral;
    if (g.usaPressao) {
        if (!entradas_.pressaoOk) return false;
        if (entradas_.pressaoBar < g.pressaoMinBar || entradas_.pressaoBar > g.pressaoMaxBar) return false;
    }
    if (g.usaCorrente) {
        if (!entradas_.correnteOk || entradas_.correnteA < g.correnteMinA) return false;
    }
    return true;
}

bool Controlador::aguardandoInjecao() const {
    const ItemFila* it = itemAtual();
    return it && fase(*it) == FaseItem::Agua && precisaInjetar(*it) && it->segFase >= it->alvoFaseSeg;
}

void Controlador::atualizarFila(uint32_t dt, uint32_t agora) {
    // Contagens dos transitórios de saída.
    if (fimFilaRestante_ > 0) {
        fimFilaRestante_ = fimFilaRestante_ > dt ? fimFilaRestante_ - dt : 0;
        if (fimFilaRestante_ == 0) fimFilaSetor_ = -1;
    }
    if (trocaRestante_ > 0) {
        trocaRestante_ = trocaRestante_ > dt ? trocaRestante_ - dt : 0;
        if (trocaRestante_ == 0) trocaSetorAnterior_ = -1;
    }

    if (estadoFila() != EstadoFila::Executando) return;
    FilaDia& f = e_.fila;
    if (f.atual >= f.n) {
        f.estado = static_cast<uint8_t>(EstadoFila::Concluida);
        return;
    }
    ItemFila& it = f.itens[f.atual];
    if (situacao(it) != SituacaoItem::EmAndamento) {
        int prox;
        if (proximoPendente(f.atual, prox)) {
            iniciarItem(prox, true, agora);
        } else {
            f.estado = static_cast<uint8_t>(EstadoFila::Concluida);
            registrar(TipoEvento::FilaConcluida, -1, 0, 0, 0, agora);
        }
        return;
    }
    if (dt == 0) return;

    const ConfigGeral& g = cfg_.geral;
    itemSeg_ += dt;
    const bool estab = estabilizando();

    if (retroRestante_ > 0) {
        retroRestante_ = retroRestante_ > dt ? retroRestante_ - dt : 0;
        if (retroRestante_ == 0) {
            e_.bombaSegDesdeRetro = 0;
            registrar(TipoEvento::RetrolavagemConcluida, -1, 0, 0, 0, agora);
        }
    }

    // ---- verificações de falha ----
    if (g.usaCorrente && bombaSeg_ >= 5) {
        if (!entradas_.correnteOk) {
            alarme(CodigoAlarme::SensorCorrente, true, agora);
            correnteBaixaSeg_ = 0;
        } else {
            alarme(CodigoAlarme::SensorCorrente, false, agora);
            correnteBaixaSeg_ = entradas_.correnteA < g.correnteMinA ? correnteBaixaSeg_ + dt : 0;
            if (correnteBaixaSeg_ >= g.tempoBombaSecoSeg) {
                suspender(CodigoAlarme::BombaSeco, agora);
                return;
            }
        }
    }
    if (g.usaRetornoContator && bombaSeg_ > 0) {
        contatorSeg_ = entradas_.contatorLigado ? 0 : contatorSeg_ + dt;
        if (contatorSeg_ >= g.tempoRetornoContatorSeg) {
            suspender(CodigoAlarme::ContatorSemRetorno, agora);
            return;
        }
    }
    if (g.usaPressao && !estab && retroRestante_ == 0) {
        if (!entradas_.pressaoOk) {
            alarme(CodigoAlarme::SensorPressao, true, agora);
            pressaoBaixaSeg_ = pressaoAltaSeg_ = 0;
        } else {
            alarme(CodigoAlarme::SensorPressao, false, agora);
            pressaoBaixaSeg_ = entradas_.pressaoBar < g.pressaoMinBar ? pressaoBaixaSeg_ + dt : 0;
            pressaoAltaSeg_ = entradas_.pressaoBar > g.pressaoMaxBar ? pressaoAltaSeg_ + dt : 0;
            if (pressaoBaixaSeg_ >= g.tempoFalhaPressaoSeg) {
                falhaSetor(CodigoAlarme::PressaoBaixa, agora);
                return;
            }
            if (pressaoAltaSeg_ >= g.tempoFalhaPressaoSeg) {
                falhaSetor(CodigoAlarme::PressaoAlta, agora);
                return;
            }
        }
    }

    // ---- tempo da fase ----
    it.aplicadoSeg += dt;
    switch (fase(it)) {
        case FaseItem::Agua: {
            it.segFase += dt;
            // Retrolavagem só durante a água, nunca durante a injeção.
            if (g.retroIntervaloHoras > 0.0 && retroRestante_ == 0 && !estab &&
                e_.bombaSegDesdeRetro >= static_cast<uint32_t>(g.retroIntervaloHoras * 3600.0)) {
                retroRestante_ = g.retroDuracaoSeg;
                registrar(TipoEvento::RetrolavagemIniciada, it.setor, 0, g.retroDuracaoSeg, 0, agora);
            }
            if (it.segFase < it.alvoFaseSeg) break;
            if (precisaInjetar(it)) {
                if (estab || retroRestante_ > 0) break;  // espera: a água continua
                if (injecaoPermitida()) {
                    injBloqueioSeg_ = 0;
                    injFalhaSeg_ = 0;
                    definirFase(it, FaseItem::Injecao, it.injecaoAlvoSeg - it.injetadoSeg);
                    registrar(TipoEvento::InjecaoIniciada, it.setor, it.tanque, it.alvoFaseSeg, 0, agora);
                    sujo_ = true;
                } else {
                    injBloqueioSeg_ += dt;
                    if (injBloqueioSeg_ >= g.tempoFalhaInjecaoSeg) {
                        it.injecaoPulada = 1;
                        alarme(CodigoAlarme::PressaoInjecao, true, agora, it.setor);
                        registrar(TipoEvento::InjecaoPulada, it.setor, it.tanque, 0, 0, agora);
                        // Só água no tempo que seria da injeção, e a aplicação fica pendente.
                        definirFase(it, FaseItem::Limpeza,
                                    (it.injecaoAlvoSeg - it.injetadoSeg) + it.limpezaSeg);
                        sujo_ = true;
                    }
                }
            } else if (it.fertiliza() && it.limpezaSeg > 0 && it.injetadoSeg > 0) {
                definirFase(it, FaseItem::Limpeza, it.limpezaSeg);
                registrar(TipoEvento::LimpezaIniciada, it.setor, 0, it.limpezaSeg, 0, agora);
                sujo_ = true;
            } else {
                concluirItem(SituacaoItem::Concluido, 0, true, agora);
            }
            break;
        }
        case FaseItem::Injecao: {
            it.segFase += dt;
            if (!injecaoPermitida()) {
                injFalhaSeg_ += dt;
                if (injFalhaSeg_ >= g.tempoFalhaInjecaoSeg) {
                    alarme(CodigoAlarme::PressaoInjecao, true, agora, it.setor);
                    registrar(TipoEvento::InjecaoInterrompida, it.setor, it.tanque, it.injetadoSeg, 0,
                              agora);
                    definirFase(it, FaseItem::Limpeza, it.limpezaSeg);
                    sujo_ = true;
                }
                break;
            }
            injFalhaSeg_ = 0;
            it.injetadoSeg += dt;
            if (it.injetadoSeg >= it.injecaoAlvoSeg) {
                it.injetadoSeg = it.injecaoAlvoSeg;
                definirFase(it, FaseItem::Limpeza, it.limpezaSeg);
                registrar(TipoEvento::LimpezaIniciada, it.setor, 0, it.limpezaSeg, 0, agora);
                sujo_ = true;
            }
            break;
        }
        case FaseItem::Limpeza: {
            it.segFase += dt;
            if (it.segFase >= it.alvoFaseSeg) concluirItem(SituacaoItem::Concluido, 0, true, agora);
            break;
        }
        default:
            break;
    }
}

bool Controlador::proximoPendente(int depoisDe, int& indice) const {
    for (int i = depoisDe + 1; i < e_.fila.n; ++i) {
        if (situacao(e_.fila.itens[i]) == SituacaoItem::Pendente) {
            indice = i;
            return true;
        }
    }
    return false;
}

void Controlador::creditar(const ItemFila& it) {
    if (it.setor >= MAX_SETORES) return;
    EstadoSetor& es = e_.setores[it.setor];
    const ConfigSetor& cs = cfg_.setores[it.setor];
    BalancoHidrico b(parametrosBalanco(cs, cfg_.geral), es.inicializado ? es.laa : -1.0);
    if (es.inicializado) b.restaurar(es.laa, es.diasDesdeIrrigacao);
    const double min = it.aplicadoSeg / 60.0;
    b.creditarIrrigacao(min);
    es.laa = static_cast<float>(b.laa());
    es.diasDesdeIrrigacao = static_cast<uint16_t>(b.diasDesdeIrrigacao());
    es.inicializado = 1;
    es.aplicadoHojeMin += static_cast<float>(min);

    if (it.fertiliza() && it.aplicacaoSlot < MAX_APLICACOES) {
        StatusAplicacao& st = e_.aplicacoes[it.aplicacaoSlot];
        if (st.id == cfg_.aplicacoes[it.aplicacaoSlot].id) {
            uint32_t feito = st.feitoSeg[it.setor] + it.injetadoSeg;
            if (feito > 0xFFFF) feito = 0xFFFF;
            st.feitoSeg[it.setor] = static_cast<uint16_t>(feito);
        }
    }
}

void Controlador::concluirItem(SituacaoItem sit, int codigoAlarme, bool seguir, uint32_t agora) {
    FilaDia& f = e_.fila;
    ItemFila& it = f.itens[f.atual];
    it.situacao = static_cast<uint8_t>(sit);
    it.fase = static_cast<uint8_t>(FaseItem::Concluido);
    it.fimEpoch = agora;
    creditar(it);

    if (sit == SituacaoItem::Falha) {
        registrar(TipoEvento::SetorFalha, it.setor, codigoAlarme, it.aplicadoSeg / 60.0, 0, agora);
    } else {
        registrar(TipoEvento::SetorConcluido, it.setor, static_cast<int>(sit), it.aplicadoSeg / 60.0,
                  it.injetadoSeg, agora);
    }
    sujo_ = true;

    const int setorSaida = cfg_.setores[it.setor].saida;
    if (!seguir) return;

    int prox;
    if (proximoPendente(f.atual, prox)) {
        // Troca: o próximo abre, os dois ficam abertos por um tempo, este fecha.
        trocaSetorAnterior_ = setorSaida;
        trocaRestante_ = cfg_.geral.sobreposicaoSeg;
        iniciarItem(prox, true, agora);
    } else {
        f.estado = static_cast<uint8_t>(EstadoFila::Concluida);
        registrar(TipoEvento::FilaConcluida, -1, 0, 0, 0, agora);
        // A bomba desliga primeiro; a válvula fecha depois, sem golpe na linha.
        fimFilaSetor_ = setorSaida;
        fimFilaRestante_ = cfg_.geral.sobreposicaoSeg;
    }
}

void Controlador::falhaSetor(CodigoAlarme c, uint32_t agora) {
    const ItemFila* it = itemAtual();
    alarme(c, true, agora, it ? it->setor : -1);
    concluirItem(SituacaoItem::Falha, static_cast<int>(c), true, agora);
}

void Controlador::suspender(CodigoAlarme c, uint32_t agora) {
    const ItemFila* it = itemAtual();
    alarme(c, true, agora, it ? it->setor : -1);
    prepararRetomada(e_.fila.itens[e_.fila.atual]);
    e_.fila.estado = static_cast<uint8_t>(EstadoFila::Suspensa);
    e_.suspensaoAteInicio = 1;
    desligarTransitorios();
    sujo_ = true;
}

void Controlador::interromperPorChuva(double mm, uint32_t agora) {
    registrar(TipoEvento::FilaInterrompidaChuva, -1, 0, mm, 0, agora);
    FilaDia& f = e_.fila;
    if (f.atual < f.n && situacao(f.itens[f.atual]) == SituacaoItem::EmAndamento) {
        const int saida = cfg_.setores[f.itens[f.atual].setor].saida;
        concluirItem(SituacaoItem::Interrompido, 0, false, agora);
        fimFilaSetor_ = saida;
        fimFilaRestante_ = cfg_.geral.sobreposicaoSeg;
    }
    for (int i = 0; i < f.n; ++i) {
        if (situacao(f.itens[i]) == SituacaoItem::Pendente) {
            f.itens[i].situacao = static_cast<uint8_t>(SituacaoItem::NaoAtendido);
            registrar(TipoEvento::SetorNaoAtendido, f.itens[i].setor, 0, 0, 0, agora);
        }
    }
    f.estado = static_cast<uint8_t>(EstadoFila::InterrompidaChuva);
    sujo_ = true;
}

void Controlador::desligarTransitorios() {
    trocaSetorAnterior_ = -1;
    trocaRestante_ = 0;
    fimFilaSetor_ = -1;
    fimFilaRestante_ = 0;
    retroRestante_ = 0;
    itemSeg_ = 0;
}

// ===================================================================== comandos

bool Controlador::pararTudo(bool botao) {
    registrar(TipoEvento::Comando, -1, static_cast<int>(botao ? Comando::BotaoParar : Comando::PararTudo),
              0, 0, agora_);
    if (estadoFila() != EstadoFila::Executando) {
        desligarTransitorios();
        return false;
    }
    prepararRetomada(e_.fila.itens[e_.fila.atual]);
    e_.fila.estado = static_cast<uint8_t>(EstadoFila::Parada);
    desligarTransitorios();
    sujo_ = true;
    return true;
}

bool Controlador::retomar() {
    registrar(TipoEvento::Comando, -1, static_cast<int>(Comando::Retomar), 0, 0, agora_);
    const EstadoFila f = estadoFila();
    if (f != EstadoFila::Parada && f != EstadoFila::Suspensa && f != EstadoFila::Emergencia) return false;
    if (entradas_.emergenciaAtiva || !entradas_.saidasOk) return false;
    alarme(CodigoAlarme::BombaSeco, false, agora_);
    alarme(CodigoAlarme::ContatorSemRetorno, false, agora_);
    e_.suspensaoAteInicio = 0;
    e_.fila.estado = static_cast<uint8_t>(EstadoFila::Executando);
    ItemFila& it = e_.fila.itens[e_.fila.atual];
    if (situacao(it) == SituacaoItem::EmAndamento) {
        prepararRetomada(it);
        iniciarItem(e_.fila.atual, false, agora_);
    } else if (situacao(it) == SituacaoItem::Pendente) {
        iniciarItem(e_.fila.atual, true, agora_);
    } else {
        int prox;
        if (proximoPendente(e_.fila.atual, prox)) {
            iniciarItem(prox, true, agora_);
        } else {
            e_.fila.estado = static_cast<uint8_t>(EstadoFila::Concluida);
        }
    }
    registrar(TipoEvento::Retomada, -1, 0, 0, 0, agora_);
    sujo_ = true;
    return true;
}

bool Controlador::pularSetor(bool botao) {
    const ItemFila* it = itemAtual();
    registrar(TipoEvento::Comando, it ? it->setor : -1,
              static_cast<int>(botao ? Comando::BotaoPular : Comando::PularSetor), 0, 0, agora_);
    if (!it || situacao(*it) != SituacaoItem::EmAndamento) return false;
    const bool rodando = estadoFila() == EstadoFila::Executando;
    concluirItem(SituacaoItem::Pulado, 0, rodando, agora_);
    if (!rodando) {
        int prox;
        if (proximoPendente(e_.fila.atual, prox)) e_.fila.atual = static_cast<uint8_t>(prox);
    }
    return true;
}

bool Controlador::irrigarAgora(int setor, double minutos) {
    if (setor < 0 || setor >= MAX_SETORES || minutos <= 0.0 || minutos > 1440.0) return false;
    registrar(TipoEvento::Comando, setor, static_cast<int>(Comando::IrrigarAgora), minutos, 0, agora_);
    FilaDia& f = e_.fila;
    const EstadoFila ef = estadoFila();
    if (ef == EstadoFila::Suspensa || ef == EstadoFila::Emergencia) return false;
    if (!entradas_.saidasOk) return false;
    if (f.n >= MAX_ITENS_FILA) return false;
    const ItemFila novo = itemManual(setor, segParaMin(minutos));

    if (ef == EstadoFila::Executando || ef == EstadoFila::Parada) {
        // Entra logo depois do setor em andamento.
        const int pos = f.atual + 1;
        for (int i = f.n; i > pos; --i) f.itens[i] = f.itens[i - 1];
        f.itens[pos] = novo;
        ++f.n;
    } else {
        // Fila encerrada ou vazia. Se for de outro dia, começa uma fila nova só com
        // este setor; se for de hoje, o setor entra no fim dela.
        const uint32_t hoje = relogioValido_ ? dataCompactaDeEpoch(agora_) : 0;
        if (f.n == 0 || f.data != hoje) {
            memset(&f, 0, sizeof(f));
            f.data = hoje;
            f.montadaEpoch = agora_;
        }
        f.itens[f.n] = novo;
        ++f.n;
        f.estado = static_cast<uint8_t>(EstadoFila::Executando);
        desligarTransitorios();
        iniciarItem(f.n - 1, true, agora_);
    }
    sujo_ = true;
    return true;
}

bool Controlador::tirarDaFila(int indice) {
    if (indice < 0 || indice >= e_.fila.n) return false;
    ItemFila& it = e_.fila.itens[indice];
    registrar(TipoEvento::Comando, it.setor, static_cast<int>(Comando::TirarDaFila), 0, 0, agora_);
    if (situacao(it) != SituacaoItem::Pendente) return false;
    it.situacao = static_cast<uint8_t>(SituacaoItem::Cancelado);
    sujo_ = true;
    return true;
}

bool Controlador::iniciarFilaAgora() {
    registrar(TipoEvento::Comando, -1, static_cast<int>(Comando::IniciarFilaAgora), 0, 0, agora_);
    if (!relogioValido_) return false;
    // Não conta como a fila programada do dia: ela ainda roda no horário,
    // descontando a água que esta execução aplicar.
    const uint32_t anterior = e_.dataFilaMontada;
    montarEIniciar(agora_, dataCompactaDeEpoch(agora_));
    e_.dataFilaMontada = anterior;
    return true;
}

void Controlador::reconhecerAlarmes() {
    const CodigoAlarme reconheciveis[] = {
        CodigoAlarme::PressaoBaixa, CodigoAlarme::PressaoAlta, CodigoAlarme::PressaoInjecao,
        CodigoAlarme::FilaNaoConcluida, CodigoAlarme::FertirrigacaoPendente, CodigoAlarme::MemoriaFalha,
    };
    for (unsigned i = 0; i < sizeof(reconheciveis) / sizeof(reconheciveis[0]); ++i)
        alarme(reconheciveis[i], false, agora_);
}

void Controlador::configAlterada() {
    sincronizarStatusAplicacoes(cfg_, e_);
    registrar(TipoEvento::ConfigAlterada, -1, 0, 0, 0, agora_);
    sujo_ = true;
}

void Controlador::salvarAgora() {
    sujo_ = true;
    salvarSe(0);
}

// ===================================================================== saídas

Saidas Controlador::calcularSaidas() const {
    Saidas s = 0;
    if (entradas_.emergenciaAtiva) return 0;
    const ConfigGeral& g = cfg_.geral;

    const ItemFila* it = itemAtual();
    if (estadoFila() == EstadoFila::Executando && it && situacao(*it) == SituacaoItem::EmAndamento) {
        ligarSaida(s, cfg_.setores[it->setor].saida);
        ligarSaida(s, g.saidaBomba);
        if (trocaRestante_ > 0 && trocaSetorAnterior_ >= 0) ligarSaida(s, trocaSetorAnterior_);
        if (retroRestante_ > 0) ligarSaida(s, g.saidaRetrolavagem);

        if (it->fertiliza() && it->tanque < MAX_TANQUES) {
            const ConfigTanque& tq = cfg_.tanques[it->tanque];
            if (fase(*it) == FaseItem::Injecao && injecaoPermitida()) {
                ligarSaida(s, g.saidaInjetora);
                ligarSaida(s, saidaTanque(g, it->tanque));
            }
            // Agitador: liga antes da injeção e fica ligado (ou em ciclo) durante ela.
            if (precisaInjetar(*it) && fase(*it) == FaseItem::Agua) {
                const uint32_t antes = segParaMin(tq.agitacaoAntesMin);
                const uint32_t faltaAgua =
                    it->alvoFaseSeg > it->segFase ? it->alvoFaseSeg - it->segFase : 0;
                if (faltaAgua <= antes) ligarSaida(s, saidaAgitador(g, it->tanque));
            } else if (fase(*it) == FaseItem::Injecao) {
                const uint32_t lig = segParaMin(tq.agitacaoLigadoMin);
                const uint32_t des = segParaMin(tq.agitacaoDesligadoMin);
                if (lig == 0 || des == 0 || (it->segFase % (lig + des)) < lig)
                    ligarSaida(s, saidaAgitador(g, it->tanque));
            }
        }
    }
    if (fimFilaRestante_ > 0 && fimFilaSetor_ >= 0) ligarSaida(s, fimFilaSetor_);

    // Intertravamentos de software (os de hardware ficam no quadro):
    // bomba só com algum setor aberto; injeção e retrolavagem só com a bomba ligada.
    bool algumSetor = false;
    for (int i = 0; i < MAX_SETORES && !algumSetor; ++i)
        algumSetor = !saidaAuxiliar(g, cfg_.setores[i].saida) && saidaLigada(s, cfg_.setores[i].saida);
    if (!algumSetor) desligarSaida(s, g.saidaBomba);
    if (!saidaLigada(s, g.saidaBomba)) {
        desligarSaida(s, g.saidaInjetora);
        desligarSaida(s, g.saidaRetrolavagem);
        for (int t = 0; t < MAX_TANQUES; ++t) desligarSaida(s, saidaTanque(g, t));
    }
    return s;
}

// ===================================================================== consultas

const ItemFila* Controlador::itemAtual() const {
    const FilaDia& f = e_.fila;
    if (f.n == 0 || f.atual >= f.n) return nullptr;
    return &f.itens[f.atual];
}

uint32_t Controlador::restanteDoItem(const ItemFila& it) const {
    const uint32_t naFase = it.alvoFaseSeg > it.segFase ? it.alvoFaseSeg - it.segFase : 0;
    switch (fase(it)) {
        case FaseItem::Pendente:
            return it.totalSeg;
        case FaseItem::Agua:
            if (precisaInjetar(it)) return naFase + (it.injecaoAlvoSeg - it.injetadoSeg) + it.limpezaSeg;
            return naFase;
        case FaseItem::Injecao:
            return naFase + it.limpezaSeg;
        case FaseItem::Limpeza:
            return naFase;
        default:
            return 0;
    }
}

uint32_t Controlador::restanteItemSeg() const {
    const ItemFila* it = itemAtual();
    if (!it || situacao(*it) != SituacaoItem::EmAndamento) return 0;
    return restanteDoItem(*it);
}

uint32_t Controlador::restanteFilaSeg() const {
    if (!filaAtiva()) return 0;
    uint32_t total = restanteItemSeg();
    for (int i = 0; i < e_.fila.n; ++i)
        if (situacao(e_.fila.itens[i]) == SituacaoItem::Pendente) total += e_.fila.itens[i].totalSeg;
    return total;
}

double Controlador::ctaSetor(int s) const {
    if (s < 0 || s >= MAX_SETORES) return 0.0;
    return capacidadeTotalAgua(parametrosBalanco(cfg_.setores[s], cfg_.geral).solo);
}

double Controlador::craSetor(int s) const {
    if (s < 0 || s >= MAX_SETORES) return 0.0;
    return capacidadeRealAgua(parametrosBalanco(cfg_.setores[s], cfg_.geral).solo);
}

double Controlador::intensidadeSetor(int s) const {
    if (s < 0 || s >= MAX_SETORES) return 0.0;
    return parametrosBalanco(cfg_.setores[s], cfg_.geral).intensidadeMmH;
}

int Controlador::eventosRecentes(Evento* saida, int maximo) const {
    int n = nEventos_ < maximo ? nEventos_ : maximo;
    for (int i = 0; i < n; ++i) {
        int idx = (idxEvento_ - 1 - i + MAX_EVENTOS_RECENTES) % MAX_EVENTOS_RECENTES;
        saida[i] = eventos_[idx];
    }
    return n;
}

// ===================================================================== utilidades

void Controlador::registrar(TipoEvento t, int setor, int codigo, double v1, double v2, uint32_t agora) {
    Evento e;
    e.epoch = agora;
    e.tipo = t;
    e.setor = static_cast<int8_t>(setor);
    e.codigo = static_cast<int16_t>(codigo);
    e.valor1 = static_cast<float>(v1);
    e.valor2 = static_cast<float>(v2);
    eventos_[idxEvento_] = e;
    idxEvento_ = (idxEvento_ + 1) % MAX_EVENTOS_RECENTES;
    if (nEventos_ < MAX_EVENTOS_RECENTES) ++nEventos_;
    if (reg_) reg_->evento(e);
}

void Controlador::alarme(CodigoAlarme c, bool ativo, uint32_t agora, int setor) {
    if (ativo) {
        if (alarmes_.ativar(c, agora, setor))
            registrar(TipoEvento::AlarmeAtivado, setor, static_cast<int>(c), 0, 0, agora);
    } else if (alarmes_.normalizar(c)) {
        registrar(TipoEvento::AlarmeNormalizado, -1, static_cast<int>(c), 0, 0, agora);
    }
}

void Controlador::salvarSe(uint32_t dt) {
    segDesdeSalvar_ += dt;
    uint32_t periodo = 300;
    if (estadoFila() == EstadoFila::Executando) {
        const ItemFila* it = itemAtual();
        // Na injeção grava a cada 5 s: numa queda, repete no máximo 5 s de adubo.
        periodo = (it && fase(*it) == FaseItem::Injecao) ? 5 : 60;
    }
    if (!sujo_ && segDesdeSalvar_ < periodo) return;
    const bool ok = persist_.salvar(e_);
    if (!ok && !alarmes_.ativo(CodigoAlarme::MemoriaFalha)) alarme(CodigoAlarme::MemoriaFalha, true, agora_);
    sujo_ = false;
    segDesdeSalvar_ = 0;
}

}  // namespace siir
