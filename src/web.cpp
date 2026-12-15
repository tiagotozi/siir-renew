#include "web.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_task_wdt.h>
#include <sdkconfig.h>

#include "config_json.h"
#include "datas.h"
#include "marca_firmware.h"
#include "pagina.h"
#include "placa.h"
#include "remoto.h"
#include "versao.h"

using namespace siir;

// Volta automática de versão: depende de como o bootloader do núcleo Arduino foi compilado.
// A mensagem aparece na compilação para conferir a cada troca de núcleo.
#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) || defined(CONFIG_APP_ROLLBACK_ENABLE)
#define VOLTA_AUTOMATICA 1
#pragma message("siir: bootloader com volta automatica de versao (firmware novo em teste ate se confirmar)")
#else
#define VOLTA_AUTOMATICA 0
#warning "siir: o bootloader deste nucleo NAO volta sozinho para a versao anterior"
#endif

// Identificação deste firmware dentro do .bin (procurada pela atualização e pela página).
extern const char MARCA_FIRMWARE[] __attribute__((used)) = SIIR_MARCA_PREFIXO SIIR_PLACA "|" SIIR_VERSAO "|";

namespace {

WebServer servidor(80);
DNSServer dns;
Sistema* sis = nullptr;
char ssid[33] = "";
char senha[65] = "";
bool reiniciarPendente = false;
uint32_t reiniciarEm = 0;

// Cópia de trabalho do cadastro para receber o JSON sem mexer no que está rodando.
Config configNova;

// Pedido que chegou pelo rádio (ponte LoRa): as mesmas funções da página respondem, mas o
// corpo vem daqui e a resposta volta para cá em vez de ir para o navegador.
struct PedidoRemoto {
    const char* corpo;
    size_t n;
    int codigo;
    String resposta;
};
PedidoRemoto* remotoAtual = nullptr;

const char* nomeEstadoFila(EstadoFila e) {
    switch (e) {
        case EstadoFila::Vazia: return "vazia";
        case EstadoFila::Executando: return "executando";
        case EstadoFila::Parada: return "parada";
        case EstadoFila::Suspensa: return "suspensa";
        case EstadoFila::Emergencia: return "emergencia";
        case EstadoFila::Concluida: return "concluida";
        case EstadoFila::InterrompidaChuva: return "interrompida_chuva";
        case EstadoFila::Cancelada: return "cancelada";
    }
    return "?";
}

const char* nomeFase(uint8_t f) {
    switch (static_cast<FaseItem>(f)) {
        case FaseItem::Pendente: return "pendente";
        case FaseItem::Agua: return "agua";
        case FaseItem::Injecao: return "injecao";
        case FaseItem::Limpeza: return "limpeza";
        case FaseItem::Concluido: return "concluido";
    }
    return "?";
}

const char* nomeSituacao(uint8_t s) {
    switch (static_cast<SituacaoItem>(s)) {
        case SituacaoItem::Pendente: return "pendente";
        case SituacaoItem::EmAndamento: return "em_andamento";
        case SituacaoItem::Concluido: return "concluido";
        case SituacaoItem::Falha: return "falha";
        case SituacaoItem::Cancelado: return "cancelado";
        case SituacaoItem::Pulado: return "pulado";
        case SituacaoItem::Interrompido: return "interrompido";
        case SituacaoItem::NaoAtendido: return "nao_atendido";
    }
    return "?";
}

const char* nomeMetodo(uint8_t m) {
    switch (static_cast<MetodoEto>(m)) {
        case MetodoEto::RedeNeural: return "rede_neural";
        case MetodoEto::Hargreaves: return "hargreaves";
        case MetodoEto::MediaMensal: return "media_mensal";
        case MetodoEto::Referencia: return "referencia";
        default: return "indisponivel";
    }
}

// Nome da saída conforme o cadastro (setor ou função auxiliar).
void nomeSaida(const Config& c, int n, char* s, size_t tam) {
    const ConfigGeral& g = c.geral;
    if (n == g.saidaBomba) { snprintf(s, tam, "Bomba (S%d)", n + 1); return; }
    if (n == g.saidaInjetora) { snprintf(s, tam, "Injetora (S%d)", n + 1); return; }
    if (n == g.saidaRetrolavagem) { snprintf(s, tam, "Retrolavagem (S%d)", n + 1); return; }
    for (int t = 0; t < MAX_TANQUES; ++t) {
        if (n == g.saidaTanque[t]) { snprintf(s, tam, "Tanque %d (S%d)", t + 1, n + 1); return; }
        if (n == g.saidaAgitador[t]) { snprintf(s, tam, "Agitador %d (S%d)", t + 1, n + 1); return; }
    }
    for (int i = 0; i < c.numSetores && i < MAX_SETORES; ++i) {
        if (c.setores[i].saida == n) { snprintf(s, tam, "%s (S%d)", c.setores[i].nome, n + 1); return; }
    }
    snprintf(s, tam, "S%d", n + 1);
}

void enviarJson(JsonDocument& doc, int codigo = 200) {
    if (remotoAtual) {
        remotoAtual->resposta = "";
        serializeJson(doc, remotoAtual->resposta);
        remotoAtual->codigo = codigo;
        return;
    }
    String s;
    serializeJson(doc, s);
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send(codigo, "application/json; charset=utf-8", s);
}

void enviarResultado(bool ok, const char* msg = nullptr) {
    JsonDocument doc;
    doc["ok"] = ok;
    if (msg) doc["mensagem"] = msg;
    enviarJson(doc, ok ? 200 : 400);
}

bool lerCorpo(JsonDocument& doc) {
    if (remotoAtual) return remotoAtual->n && !deserializeJson(doc, remotoAtual->corpo, remotoAtual->n);
    if (!servidor.hasArg("plain")) return false;
    return !deserializeJson(doc, servidor.arg("plain"));
}

void textoDataHora(uint32_t epoch, char* s, size_t n) {
    const DataHora d = deEpoch(epoch);
    snprintf(s, n, "%04d-%02d-%02d %02d:%02d:%02d", d.ano, d.mes, d.dia, d.hora, d.minuto, d.segundo);
}

// ------------------------------------------------------------------ páginas

void paginaPrincipal() {
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send_P(200, "text/html; charset=utf-8", PAGINA_HTML);
}

void apiEstado() {
    Controlador& c = sis->ctrl;
    const EstadoOperacao& e = c.estado();
    JsonDocument doc;
    char hora[24];
    textoDataHora(c.ultimoTick(), hora, sizeof(hora));
    doc["versao"] = SIIR_VERSAO;
    doc["placa"] = SIIR_PLACA;
    doc["nome"] = sis->cfg.geral.nomePropriedade;
    doc["agora"] = c.ultimoTick();
    doc["hora"] = hora;
    doc["relogioValido"] = sis->relogio.valido();
    doc["rtcPresente"] = sis->relogio.rtcPresente();
    doc["memoriaOk"] = sis->fram.presente() && c.memoriaOk();
    doc["registroOk"] = sis->reg.ok();
    doc["expansores"] = sis->hw.expansoresPresentes();
    doc["modoManual"] = sis->cfg.geral.modoManual;
    doc["inicio"] = String(sis->cfg.geral.horaInicio) + ":" +
                    (sis->cfg.geral.minutoInicio < 10 ? "0" : "") + String(sis->cfg.geral.minutoInicio);

    JsonObject f = doc["fila"].to<JsonObject>();
    f["estado"] = nomeEstadoFila(c.estadoFila());
    f["n"] = e.fila.n;
    f["atual"] = e.fila.atual;
    f["restanteSeg"] = c.restanteFilaSeg();

    const ItemFila* it = c.itemAtual();
    if (it && static_cast<SituacaoItem>(it->situacao) == SituacaoItem::EmAndamento) {
        JsonObject a = doc["atual"].to<JsonObject>();
        a["setor"] = it->setor;
        a["nome"] = sis->cfg.setores[it->setor].nome;
        a["fase"] = nomeFase(it->fase);
        a["restanteSeg"] = c.restanteItemSeg();
        a["totalSeg"] = it->totalSeg;
        a["aplicadoSeg"] = it->aplicadoSeg;
        a["fertiliza"] = it->fertiliza();
        a["tanque"] = it->tanque;
        a["injetadoSeg"] = it->injetadoSeg;
        a["injecaoAlvoSeg"] = it->injecaoAlvoSeg;
        a["estabilizando"] = c.estabilizando();
        a["aguardandoInjecao"] = c.aguardandoInjecao();
        a["troca"] = c.emTroca();
        a["retrolavagem"] = c.retrolavando();
    }

    const LeituraEntradas& en = c.entradas();
    JsonObject ent = doc["entradas"].to<JsonObject>();
    ent["pressaoOk"] = en.pressaoOk;
    ent["pressaoBar"] = en.pressaoBar;
    ent["correnteOk"] = en.correnteOk;
    ent["correnteA"] = en.correnteA;
    ent["contator"] = en.contatorLigado;
    ent["emergencia"] = en.emergenciaAtiva;

    const LeituraClima& cl = c.ultimoClima();
    JsonObject clima = doc["clima"].to<JsonObject>();
    clima["tempOk"] = cl.tempOk;
    clima["temp"] = cl.temp;
    clima["urOk"] = cl.urOk;
    clima["ur"] = cl.ur;
    clima["reservaOk"] = cl.tempReservaOk;
    clima["reserva"] = cl.tempReserva;
    clima["chuvaHojeMm"] = e.clima.chuvaMm;
    double hora1 = 0;
    for (int i = 0; i < 60; ++i) hora1 += e.clima.chuvaMinuto[i];
    clima["chuvaHoraMm"] = hora1;
    clima["tminHoje"] = e.clima.nTemp ? e.clima.tmin : 0;
    clima["tmaxHoje"] = e.clima.nTemp ? e.clima.tmax : 0;
    clima["ultimaEto"] = e.ultimaEto;
    clima["metodo"] = nomeMetodo(e.ultimoMetodoEto);

    JsonArray s = doc["saidas"].to<JsonArray>();
    const Saidas sd = c.saidas();
    for (int i = 0; i < MAX_SAIDAS; ++i) {
        if (!saidaLigada(sd, i)) continue;
        char nome[40];
        nomeSaida(sis->cfg, i, nome, sizeof(nome));
        s.add(nome);
    }

    JsonArray al = doc["alarmes"].to<JsonArray>();
    for (int i = 1; i < MAX_CODIGOS_ALARME; ++i) {
        const CodigoAlarme cod = static_cast<CodigoAlarme>(i);
        if (!c.alarmes().ativo(cod)) continue;
        JsonObject o = al.add<JsonObject>();
        o["codigo"] = i;
        o["nome"] = nomeAlarme(cod);
        o["setor"] = c.alarmes().info(cod).setor;
        o["desde"] = c.alarmes().info(cod).desde;
    }

    Evento ev[15];
    const int n = c.eventosRecentes(ev, 15);
    JsonArray evs = doc["eventos"].to<JsonArray>();
    for (int i = 0; i < n; ++i) {
        char texto[110];
        char quando[24];
        descreverEvento(ev[i], texto, sizeof(texto));
        textoDataHora(ev[i].epoch, quando, sizeof(quando));
        JsonObject o = evs.add<JsonObject>();
        o["quando"] = quando;
        o["texto"] = texto;
    }
    enviarJson(doc);
}

void apiFila() {
    const Controlador& c = sis->ctrl;
    const FilaDia& f = c.estado().fila;
    JsonDocument doc;
    char d[12];
    int a, m, dia;
    dataDeCompacta(f.data, a, m, dia);
    snprintf(d, sizeof(d), "%04d-%02d-%02d", a, m, dia);
    doc["data"] = d;
    doc["estado"] = nomeEstadoFila(c.estadoFila());
    doc["atual"] = f.atual;
    JsonArray itens = doc["itens"].to<JsonArray>();
    for (int i = 0; i < f.n; ++i) {
        const ItemFila& it = f.itens[i];
        JsonObject o = itens.add<JsonObject>();
        o["indice"] = i;
        o["setor"] = it.setor;
        o["nome"] = sis->cfg.setores[it.setor].nome;
        o["situacao"] = nomeSituacao(it.situacao);
        o["fase"] = nomeFase(it.fase);
        o["motivo"] = it.motivo;
        o["totalSeg"] = it.totalSeg;
        o["demandaSeg"] = it.demandaSeg;
        o["aplicadoSeg"] = it.aplicadoSeg;
        o["fertiliza"] = it.fertiliza();
        o["tanque"] = it.tanque;
        o["avancoSeg"] = it.avancoSeg;
        o["injecaoAlvoSeg"] = it.injecaoAlvoSeg;
        o["injetadoSeg"] = it.injetadoSeg;
        o["limpezaSeg"] = it.limpezaSeg;
        o["injecaoPulada"] = it.injecaoPulada != 0;
        o["inicio"] = it.inicioEpoch;
        o["fim"] = it.fimEpoch;
    }
    enviarJson(doc);
}

void apiSetores() {
    const Controlador& c = sis->ctrl;
    const Config& cfg = sis->cfg;
    JsonDocument doc;
    JsonArray arr = doc["setores"].to<JsonArray>();
    for (int i = 0; i < cfg.numSetores && i < MAX_SETORES; ++i) {
        const EstadoSetor& es = c.estado().setores[i];
        JsonObject o = arr.add<JsonObject>();
        o["indice"] = i;
        o["nome"] = cfg.setores[i].nome;
        o["ativo"] = cfg.setores[i].ativo;
        o["modo"] = cfg.setores[i].modo == ModoManejo::TurnoFixo ? "turno" : "gatilho";
        o["tempoMaximoMin"] = cfg.setores[i].tempoMaximoMin;
        o["laa"] = es.inicializado ? es.laa : c.ctaSetor(i);
        o["cta"] = c.ctaSetor(i);
        o["cra"] = c.craSetor(i);
        o["intensidadeMmH"] = c.intensidadeSetor(i);
        o["diasDesdeIrrigacao"] = es.diasDesdeIrrigacao;
        o["aplicadoHojeMin"] = es.aplicadoHojeMin;
        JsonObject u = o["ultimoDia"].to<JsonObject>();
        u["data"] = es.ultimo.data;
        u["etc"] = es.ultimo.etc;
        u["irn"] = es.ultimo.irn;
        u["irrigar"] = es.ultimo.irrigar != 0;
        u["tempoMin"] = es.ultimo.tempoMin;
        u["tempoCalculadoMin"] = es.ultimo.tempoCalculadoMin;
        u["limitado"] = es.ultimo.limitado != 0;
    }
    enviarJson(doc);
}

void apiAplicacoes() {
    const Config& cfg = sis->cfg;
    const EstadoOperacao& e = sis->ctrl.estado();
    JsonDocument doc;
    JsonArray arr = doc["aplicacoes"].to<JsonArray>();
    for (int a = 0; a < MAX_APLICACOES; ++a) {
        const Aplicacao& ap = cfg.aplicacoes[a];
        if (ap.id == 0) continue;
        JsonObject o = arr.add<JsonObject>();
        char d[12];
        int an, m, dia;
        dataDeCompacta(ap.data, an, m, dia);
        snprintf(d, sizeof(d), "%04d-%02d-%02d", an, m, dia);
        o["slot"] = a;
        o["id"] = ap.id;
        o["data"] = d;
        o["tanque"] = ap.tanque;
        o["vencida"] = e.aplicacoes[a].id == ap.id && e.aplicacoes[a].vencida;
        JsonArray inj = o["injecaoSeg"].to<JsonArray>();
        JsonArray feito = o["feitoSeg"].to<JsonArray>();
        for (int s = 0; s < MAX_SETORES; ++s) {
            inj.add(ap.injecaoSeg[s]);
            feito.add(e.aplicacoes[a].id == ap.id ? e.aplicacoes[a].feitoSeg[s] : 0);
        }
    }
    JsonArray tq = doc["tanques"].to<JsonArray>();
    for (int t = 0; t < MAX_TANQUES; ++t) tq.add(cfg.tanques[t].nome);
    enviarJson(doc);
}

void apiAplicacaoSalvar() {
    JsonDocument doc;
    if (!lerCorpo(doc)) return enviarResultado(false, "JSON invalido");
    Config& cfg = sis->cfg;
    int slot = doc["slot"] | -1;
    if (slot < 0 || slot >= MAX_APLICACOES || cfg.aplicacoes[slot].id == 0) {
        slot = -1;
        for (int a = 0; a < MAX_APLICACOES; ++a)
            if (cfg.aplicacoes[a].id == 0) {
                slot = a;
                break;
            }
        if (slot < 0) return enviarResultado(false, "Sem espaco para novas aplicacoes");
        cfg.aplicacoes[slot] = Aplicacao();
        cfg.aplicacoes[slot].id = cfg.proximoIdAplicacao++;
    }
    Aplicacao& ap = cfg.aplicacoes[slot];
    int a = 0, m = 0, d = 0;
    const char* data = doc["data"] | "";
    if (sscanf(data, "%d-%d-%d", &a, &m, &d) != 3) return enviarResultado(false, "Data invalida");
    ap.data = dataCompacta(a, m, d);
    ap.tanque = doc["tanque"] | 0;
    int s = 0;
    for (JsonVariantConst v : doc["injecaoSeg"].as<JsonArrayConst>()) {
        if (s >= MAX_SETORES) break;
        ap.injecaoSeg[s++] = v.as<uint16_t>();
    }
    validarConfig(cfg);
    salvarConfig(cfg);
    sis->ctrl.configAlterada();
    enviarResultado(true);
}

void apiAplicacaoRemover() {
    JsonDocument doc;
    if (!lerCorpo(doc)) return enviarResultado(false, "JSON invalido");
    const int slot = doc["slot"] | -1;
    if (slot < 0 || slot >= MAX_APLICACOES) return enviarResultado(false, "Posicao invalida");
    sis->cfg.aplicacoes[slot] = Aplicacao();
    salvarConfig(sis->cfg);
    sis->ctrl.configAlterada();
    enviarResultado(true);
}

void apiConfigLer() {
    JsonDocument doc;
    configParaJson(sis->cfg, doc);
    enviarJson(doc);
}

void apiConfigSalvar() {
    JsonDocument doc;
    if (!lerCorpo(doc)) return enviarResultado(false, "JSON invalido");
    configNova = sis->cfg;
    configDeJson(configNova, doc.as<JsonVariantConst>());
    const bool mudouBaud = configNova.geral.sensores.modbusBaud != sis->cfg.geral.sensores.modbusBaud;
    sis->cfg = configNova;
    if (!salvarConfig(sis->cfg)) return enviarResultado(false, "Falha ao gravar o cadastro");
    sis->ctrl.configAlterada();
    if (mudouBaud) {
        reiniciarPendente = true;  // a serial do RS485 é aberta no início
        reiniciarEm = millis() + 1500;
    }
    enviarResultado(true);
}

void apiComando() {
    JsonDocument doc;
    if (!lerCorpo(doc)) return enviarResultado(false, "JSON invalido");
    const char* acao = doc["acao"] | "";
    Controlador& c = sis->ctrl;
    bool ok = false;
    if (strcmp(acao, "parar") == 0) {
        ok = c.pararTudo();
    } else if (strcmp(acao, "retomar") == 0) {
        ok = c.retomar();
    } else if (strcmp(acao, "pular") == 0) {
        ok = c.pularSetor();
    } else if (strcmp(acao, "irrigar") == 0) {
        ok = c.irrigarAgora(doc["setor"] | -1, doc["minutos"] | 0.0);
    } else if (strcmp(acao, "tirar") == 0) {
        ok = c.tirarDaFila(doc["indice"] | -1);
    } else if (strcmp(acao, "iniciar") == 0) {
        ok = c.iniciarFilaAgora();
    } else if (strcmp(acao, "reconhecer") == 0) {
        c.reconhecerAlarmes();
        ok = true;
    } else if (strcmp(acao, "pausar") == 0 || strcmp(acao, "ativar") == 0) {
        const int s = doc["setor"] | -1;
        if (s >= 0 && s < MAX_SETORES) {
            sis->cfg.setores[s].ativo = strcmp(acao, "ativar") == 0;
            salvarConfig(sis->cfg);
            c.configAlterada();
            ok = true;
        }
    } else {
        return enviarResultado(false, "Acao desconhecida");
    }
    enviarResultado(ok, ok ? nullptr : "Comando nao aceito no estado atual");
}

void apiHora() {
    JsonDocument doc;
    if (!lerCorpo(doc)) return enviarResultado(false, "JSON invalido");
    const uint32_t epoch = doc["epoch"] | 0UL;
    if (epoch < EPOCH_MINIMO_VALIDO) return enviarResultado(false, "Hora invalida");
    sis->relogio.acertar(epoch);
    enviarResultado(true, sis->relogio.rtcPresente() ? nullptr : "Relogio DS3231 nao encontrado");
}

void apiWifi() {
    JsonDocument doc;
    if (!lerCorpo(doc)) return enviarResultado(false, "JSON invalido");
    const char* novoSsid = doc["ssid"] | "";
    const char* novaSenha = doc["senha"] | "";
    if (strlen(novoSsid) < 3 || strlen(novaSenha) < 8)
        return enviarResultado(false, "Nome com 3+ letras e senha com 8+ caracteres");
    Preferences p;
    p.begin("wifi", false);
    p.putString("ssid", novoSsid);
    p.putString("senha", novaSenha);
    p.end();
    reiniciarPendente = true;
    reiniciarEm = millis() + 1500;
    enviarResultado(true, "Reiniciando com a nova rede");
}

void apiReiniciar() {
    sis->ctrl.salvarAgora();
    reiniciarPendente = true;
    reiniciarEm = millis() + 1000;
    enviarResultado(true);
}

void apiDias() {
    // Últimas 31 linhas de /dias.csv.
    JsonDocument doc;
    JsonArray arr = doc["dias"].to<JsonArray>();
    File f = LittleFS.open(RegistroArquivos::DIAS, "r");
    if (f) {
        String linhas[31];
        int n = 0;
        bool cabecalho = true;
        while (f.available()) {
            String l = f.readStringUntil('\n');
            if (cabecalho) {
                cabecalho = false;
                continue;
            }
            if (l.length() == 0) continue;
            linhas[n % 31] = l;
            ++n;
        }
        f.close();
        const int k = n < 31 ? n : 31;
        for (int i = 0; i < k; ++i) arr.add(linhas[(n - k + i) % 31]);
    }
    enviarJson(doc);
}

void apiArquivo() {
    const String nome = servidor.arg("nome");
    const char* caminho = nullptr;
    if (nome == "eventos") caminho = RegistroArquivos::EVENTOS;
    else if (nome == "clima") caminho = RegistroArquivos::CLIMA;
    else if (nome == "balanco") caminho = RegistroArquivos::BALANCO;
    else if (nome == "dias") caminho = RegistroArquivos::DIAS;
    if (!caminho) return enviarResultado(false, "Arquivo desconhecido");
    String c = caminho;
    if (servidor.arg("old") == "1") c += ".old";
    File f = LittleFS.open(c, "r");
    if (!f) return enviarResultado(false, "Arquivo vazio");
    const String download = String("attachment; filename=\"") + nome +
                            (servidor.arg("old") == "1" ? "_anterior" : "") + ".csv\"";
    servidor.sendHeader("Content-Disposition", download);
    servidor.streamFile(f, "text/csv; charset=utf-8");
    f.close();
}

// ------------------------------------------------------------------ atualização do firmware
//
// O arquivo é gravado na outra área de programa enquanto chega; só no fim, se ele tiver a
// marca desta placa e passar na conferência do ESP32 (cabeçalho, soma e SHA-256), vira a área
// de partida. Qualquer recusa deixa a versão atual intacta. Depois de reiniciar, a versão nova
// fica "em teste" por 2 min (main.cpp): se reiniciar antes, o ESP32 volta sozinho para a anterior.

LeitorMarca leitorEnvio;
String erroEnvio;
bool envioGravado = false;
bool envioParouFila = false;

// Pedido de retomar a irrigação que a atualização parou. Fica na memória do RTC, que passa
// pelo reinício por software (não por uma queda de energia, que tem a retomada dela).
const uint32_t RETOMAR_APOS_ATUALIZAR = 0x52455431;  // "RET1"
RTC_NOINIT_ATTR uint32_t pedidoRetomada;

struct OutraVersao {
    bool lida = false;
    bool temPrograma = false;   // há um programa do ESP32 gravado na outra área
    bool identificada = false;  // e ele tem a marca (versões 0.5.0 em diante)
    bool falhou = false;        // foi a última atualização e não chegou a se confirmar
    char placa[LeitorMarca::MAX_CAMPO] = "";
    char versao[LeitorMarca::MAX_CAMPO] = "";
};
OutraVersao outra;

void recusarEnvio(const String& motivo) {
    if (erroEnvio.length() == 0) erroEnvio = motivo;
    if (Update.isRunning()) Update.abort();
}

void atualizacaoDados() {
    // O envio inteiro acontece dentro de uma chamada do servidor (10 a 40 s): sem isto o
    // watchdog reiniciaria o ESP32 no meio da gravação.
    esp_task_wdt_reset();
    HardwareEsp32::batimento();
    HTTPUpload& up = servidor.upload();
    if (up.status == UPLOAD_FILE_START) {
        erroEnvio = "";
        envioGravado = false;
        leitorEnvio.reiniciar();
        outra.lida = false;  // o arquivo novo vai para a outra área: o que estava lá deixa de valer
        // Nada pode estar irrigando durante a gravação do firmware.
        envioParouFila = sis->ctrl.pararTudo();
        sis->hw.saidasEmRepouso();
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) recusarEnvio(String("sem espaço (") + Update.errorString() + ").");
    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (!Update.isRunning()) return;
        if (!leitorEnvio.achou() && leitorEnvio.alimentar(up.buf, up.currentSize) &&
            strcmp(leitorEnvio.placa(), SIIR_PLACA) != 0) {
            return recusarEnvio(String("o arquivo é da placa \"") + leitorEnvio.placa() + "\" e este controlador é \"" +
                                SIIR_PLACA + "\".");
        }
        if (Update.write(up.buf, up.currentSize) != up.currentSize) {
            recusarEnvio(String("erro ao gravar (") + Update.errorString() + ").");
        }
    } else if (up.status == UPLOAD_FILE_END) {
        if (!Update.isRunning()) return;
        if (!leitorEnvio.achou()) return recusarEnvio("o arquivo não é um firmware deste controlador.");
        if (Update.end(true)) {
            envioGravado = true;
        } else {
            recusarEnvio(String("arquivo incompleto ou com defeito (") + Update.errorString() + ").");
        }
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        recusarEnvio("o envio foi interrompido.");
    }
}

void atualizacaoFim() {
    servidor.sendHeader("Connection", "close");
    if (envioGravado) {
        String m = String("Versão ") + leitorEnvio.versao() + " gravada. Reiniciando...";
        if (envioParouFila) {
            m += " A irrigação que estava rodando continua quando o controlador voltar.";
            pedidoRetomada = RETOMAR_APOS_ATUALIZAR;
        }
        servidor.send(200, "text/plain; charset=utf-8", m);
        sis->ctrl.salvarAgora();
        reiniciarPendente = true;
        reiniciarEm = millis() + 1500;
        return;
    }
    if (erroEnvio.length() == 0) erroEnvio = "falha desconhecida.";
    servidor.send(400, "text/plain; charset=utf-8",
                  String("Atualização recusada: ") + erroEnvio + " O controlador continua com a versão " +
                      SIIR_VERSAO + ".");
    // Nada foi trocado: a irrigação que estava rodando continua de onde parou.
    if (envioParouFila) sis->ctrl.retomar();
    envioParouFila = false;
}

// Lê a marca do programa gravado na outra área (uma vez; ela só muda numa atualização, que
// termina reiniciando). Em geral a marca está nos primeiros 200 kB.
void lerOutraVersao() {
    if (outra.lida) return;
    outra = OutraVersao();
    outra.lida = true;
    const esp_partition_t* p = esp_ota_get_next_update_partition(nullptr);
    esp_app_desc_t desc;
    if (!p || esp_ota_get_partition_description(p, &desc) != ESP_OK) return;
    outra.temPrograma = true;
    outra.falhou = esp_ota_get_last_invalid_partition() == p;
    LeitorMarca l;
    uint8_t buf[1024];
    for (uint32_t pos = 0; pos < p->size && !l.achou(); pos += sizeof(buf)) {
        const uint32_t n = (p->size - pos < sizeof(buf)) ? p->size - pos : sizeof(buf);
        if (esp_partition_read(p, pos, buf, n) != ESP_OK) break;
        l.alimentar(buf, n);
        if ((pos & 0xFFFF) == 0) {
            esp_task_wdt_reset();
            HardwareEsp32::batimento();
        }
    }
    if (l.achou()) {
        outra.identificada = true;
        strncpy(outra.placa, l.placa(), sizeof(outra.placa) - 1);
        strncpy(outra.versao, l.versao(), sizeof(outra.versao) - 1);
    }
}

bool firmwareEmTeste() {
    esp_ota_img_states_t st;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK &&
           st == ESP_OTA_IMG_PENDING_VERIFY;
}

void apiFirmware() {
    lerOutraVersao();
    JsonDocument doc;
    doc["versao"] = SIIR_VERSAO;
    doc["placa"] = SIIR_PLACA;
    doc["emTeste"] = firmwareEmTeste();
    doc["voltaAutomatica"] = VOLTA_AUTOMATICA == 1;
    const esp_partition_t* rodando = esp_ota_get_running_partition();
    doc["area"] = rodando ? rodando->label : "";
    JsonObject a = doc["anterior"].to<JsonObject>();
    a["existe"] = outra.temPrograma;
    a["identificada"] = outra.identificada;
    a["versao"] = outra.versao;
    a["placa"] = outra.placa;
    a["falhou"] = outra.falhou;
    a["podeVoltar"] = outra.temPrograma && !outra.falhou &&
                      (!outra.identificada || strcmp(outra.placa, SIIR_PLACA) == 0);
    enviarJson(doc);
}

void apiVoltarVersao() {
    lerOutraVersao();
    if (!outra.temPrograma) return enviarResultado(false, "Não há outra versão guardada.");
    if (outra.falhou) return enviarResultado(false, "A outra versão não chegou a funcionar; envie um arquivo.");
    if (outra.identificada && strcmp(outra.placa, SIIR_PLACA) != 0) {
        return enviarResultado(false, "A outra versão é de outra placa.");
    }
    // Confere o programa inteiro (soma e SHA-256) antes de trocar a área de partida.
    if (esp_ota_set_boot_partition(esp_ota_get_next_update_partition(nullptr)) != ESP_OK) {
        return enviarResultado(false, "A outra versão está danificada; envie um arquivo.");
    }
    sis->ctrl.salvarAgora();
    reiniciarPendente = true;
    reiniciarEm = millis() + 1500;
    enviarResultado(true, "Voltando para a outra versão. Reiniciando...");
}

// ------------------------------------------------------------------ rádio LoRa

void apiLoraLer() {
    JsonDocument doc;
    estadoRemoto(doc);
    enviarJson(doc);
}

void apiLoraSalvar() {
    JsonDocument doc;
    if (!lerCorpo(doc)) return enviarResultado(false, "JSON invalido");
    const char* msg = "";
    const bool ok = salvarRemoto(doc.as<JsonVariantConst>(), msg);
    enviarResultado(ok, msg);
}

// O que pode ser feito de longe, e com que nível de acesso (o controlador escolhe o nível).
// Firmware, Wi-Fi, rádio, reinício e planilhas ficam só na página local.
struct RotaRemota {
    char metodo;
    const char* caminho;
    void (*tratar)();
    uint8_t nivel;
};
const RotaRemota ROTAS_REMOTAS[] = {
    {'G', "/api/estado", apiEstado, REMOTO_VER},
    {'G', "/api/fila", apiFila, REMOTO_VER},
    {'G', "/api/setores", apiSetores, REMOTO_VER},
    {'G', "/api/aplicacoes", apiAplicacoes, REMOTO_VER},
    {'G', "/api/config", apiConfigLer, REMOTO_VER},
    {'G', "/api/dias", apiDias, REMOTO_VER},
    {'G', "/api/firmware", apiFirmware, REMOTO_VER},
    {'P', "/api/comando", apiComando, REMOTO_COMANDAR},
    {'P', "/api/hora", apiHora, REMOTO_COMANDAR},
    {'P', "/api/aplicacao", apiAplicacaoSalvar, REMOTO_CONFIGURAR},
    {'P', "/api/aplicacao/remover", apiAplicacaoRemover, REMOTO_CONFIGURAR},
    {'P', "/api/config", apiConfigSalvar, REMOTO_CONFIGURAR},
};

void naoEncontrado() {
    // Portal cativo: qualquer endereço abre a página.
    servidor.sendHeader("Location", "http://192.168.4.1/", true);
    servidor.send(302, "text/plain", "");
}

// Senha de fábrica: sorteada pelo gerador aleatório do ESP32 na primeira vez que liga e
// guardada numa área que a troca de rede não apaga. Cada controlador tem a sua.
void senhaDeFabrica(char* out, size_t n) {
    Preferences f;
    f.begin("fabrica", false);
    String s = f.getString("senha", "");
    if (s.length() < 8) {
        static const char ALFABETO[] = "abcdefghjkmnpqrstuvwxyz23456789";  // sem 0/o, 1/l/i
        char nova[11];
        for (int i = 0; i < 10; ++i) nova[i] = ALFABETO[esp_random() % (sizeof(ALFABETO) - 1)];
        nova[10] = '\0';
        f.putString("senha", nova);
        s = nova;
    }
    f.end();
    strncpy(out, s.c_str(), n - 1);
    out[n - 1] = '\0';
}

void carregarWifi() {
    Preferences p;
    p.begin("wifi", true);
    String s = p.getString("ssid", "");
    String k = p.getString("senha", "");
    p.end();
    if (s.length() < 3) {
        uint8_t mac[6];
        WiFi.macAddress(mac);
        snprintf(ssid, sizeof(ssid), "Irriga-%02X%02X", mac[4], mac[5]);
    } else {
        strncpy(ssid, s.c_str(), sizeof(ssid) - 1);
    }
    if (k.length() < 8) {
        senhaDeFabrica(senha, sizeof(senha));
    } else {
        strncpy(senha, k.c_str(), sizeof(senha) - 1);
    }
}

}  // namespace

void restaurarWifiFabrica() {
    Preferences p;
    p.begin("wifi", false);
    p.clear();
    p.end();
    reiniciarPendente = true;
    reiniciarEm = millis() + 3000;
}

const char* nomeRedeWifi() { return ssid; }
const char* senhaRedeWifi() { return senha; }
const char* versaoFirmware() { return SIIR_VERSAO; }

int executarApiRemota(char metodo, const char* caminho, const char* corpo, size_t n, uint8_t nivel,
                      String& resposta) {
    for (const RotaRemota& r : ROTAS_REMOTAS) {
        if (r.metodo != metodo || strcmp(r.caminho, caminho) != 0) continue;
        if (nivel < r.nivel) {
            resposta = r.nivel == REMOTO_CONFIGURAR
                           ? "{\"ok\":false,\"mensagem\":\"Este controlador nao aceita mudar o cadastro pela internet\"}"
                           : "{\"ok\":false,\"mensagem\":\"Este controlador nao aceita comandos pela internet\"}";
            return 403;
        }
        PedidoRemoto p{corpo, n, 200, String()};
        remotoAtual = &p;
        r.tratar();
        remotoAtual = nullptr;
        resposta = p.resposta;
        return p.codigo;
    }
    resposta = "{\"ok\":false,\"mensagem\":\"So na pagina local do controlador\"}";
    return 404;
}
const char* marcaFirmware() { return MARCA_FIRMWARE; }

void iniciarWeb(Sistema& s) {
    sis = &s;
    WiFi.mode(WIFI_AP);
    carregarWifi();
    WiFi.softAP(ssid, senha);
    delay(100);
    dns.start(53, "*", WiFi.softAPIP());

    servidor.on("/", HTTP_GET, paginaPrincipal);
    // a página é a mesma da ponte e do acesso pela internet; aqui ela fala direto com a API
    servidor.on("/modo.js", HTTP_GET, [] { servidor.send(200, "application/javascript", "window.SIIR_MODO='local';"); });
    servidor.on("/api/estado", HTTP_GET, apiEstado);
    servidor.on("/api/fila", HTTP_GET, apiFila);
    servidor.on("/api/setores", HTTP_GET, apiSetores);
    servidor.on("/api/aplicacoes", HTTP_GET, apiAplicacoes);
    servidor.on("/api/aplicacao", HTTP_POST, apiAplicacaoSalvar);
    servidor.on("/api/aplicacao/remover", HTTP_POST, apiAplicacaoRemover);
    servidor.on("/api/config", HTTP_GET, apiConfigLer);
    servidor.on("/api/config", HTTP_POST, apiConfigSalvar);
    servidor.on("/api/comando", HTTP_POST, apiComando);
    servidor.on("/api/hora", HTTP_POST, apiHora);
    servidor.on("/api/wifi", HTTP_POST, apiWifi);
    servidor.on("/api/reiniciar", HTTP_POST, apiReiniciar);
    servidor.on("/api/dias", HTTP_GET, apiDias);
    servidor.on("/arquivo", HTTP_GET, apiArquivo);
    servidor.on("/update", HTTP_POST, atualizacaoFim, atualizacaoDados);
    servidor.on("/api/firmware", HTTP_GET, apiFirmware);
    servidor.on("/api/firmware/voltar", HTTP_POST, apiVoltarVersao);
    servidor.on("/api/lora", HTTP_GET, apiLoraLer);
    servidor.on("/api/lora", HTTP_POST, apiLoraSalvar);
    servidor.onNotFound(naoEncontrado);
    servidor.begin();
}

void atenderWeb() {
    dns.processNextRequest();
    servidor.handleClient();
    // Depois de uma atualização: retoma a fila quando as entradas já foram lidas (emergência,
    // saídas respondendo). Se não puder, ela fica parada com o alarme que impediu.
    if (pedidoRetomada == RETOMAR_APOS_ATUALIZAR && millis() > 10000) {
        pedidoRetomada = 0;
        sis->ctrl.retomar();
    }
    if (reiniciarPendente && static_cast<int32_t>(millis() - reiniciarEm) >= 0) {
        sis->ctrl.salvarAgora();
        sis->hw.saidasEmRepouso();
        delay(100);
        ESP.restart();
    }
}
