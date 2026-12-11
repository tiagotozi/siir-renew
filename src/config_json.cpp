#include "config_json.h"

#include <LittleFS.h>
#include <string.h>

#include "datas.h"

using namespace siir;

namespace {

const char* const ARQUIVO = "/config.json";

template <typename T>
void ler(JsonVariantConst o, const char* chave, T& campo) {
    JsonVariantConst v = o[chave];
    if (!v.isNull()) campo = v.as<T>();
}

void lerTexto(JsonVariantConst o, const char* chave, char* destino, size_t n) {
    JsonVariantConst v = o[chave];
    if (v.isNull()) return;
    const char* s = v.as<const char*>();
    if (!s) return;
    strncpy(destino, s, n - 1);
    destino[n - 1] = '\0';
}

void dataParaTexto(uint32_t d, char* s, size_t n) {
    if (d == 0) {
        s[0] = '\0';
        return;
    }
    int a, m, dia;
    dataDeCompacta(d, a, m, dia);
    snprintf(s, n, "%04d-%02d-%02d", a, m, dia);
}

uint32_t textoParaData(const char* s) {
    if (!s) return 0;
    int a = 0, m = 0, d = 0;
    if (sscanf(s, "%d-%d-%d", &a, &m, &d) != 3) return 0;
    if (a < 2000 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
    return dataCompacta(a, m, d);
}

}  // namespace

void configParaJson(const Config& c, JsonDocument& doc) {
    doc.clear();
    JsonObject g = doc["geral"].to<JsonObject>();
    const ConfigGeral& cg = c.geral;
    g["nome"] = cg.nomePropriedade;
    g["latitude"] = cg.latitude;
    g["horaInicio"] = cg.horaInicio;
    g["minutoInicio"] = cg.minutoInicio;
    g["chuvaMinimaMm"] = cg.chuvaMinimaMm;
    g["chuvaInterrompeMmH"] = cg.chuvaInterrompeMmH;
    g["mmPorPulso"] = cg.mmPorPulso;
    g["usaPressao"] = cg.usaPressao;
    g["pressaoMinBar"] = cg.pressaoMinBar;
    g["pressaoMaxBar"] = cg.pressaoMaxBar;
    g["tempoEstabilizacaoSeg"] = cg.tempoEstabilizacaoSeg;
    g["tempoFalhaPressaoSeg"] = cg.tempoFalhaPressaoSeg;
    g["tempoFalhaInjecaoSeg"] = cg.tempoFalhaInjecaoSeg;
    g["usaCorrente"] = cg.usaCorrente;
    g["correnteMinA"] = cg.correnteMinA;
    g["tempoBombaSecoSeg"] = cg.tempoBombaSecoSeg;
    g["usaRetornoContator"] = cg.usaRetornoContator;
    g["tempoRetornoContatorSeg"] = cg.tempoRetornoContatorSeg;
    g["sobreposicaoSeg"] = cg.sobreposicaoSeg;
    g["retroIntervaloHoras"] = cg.retroIntervaloHoras;
    g["retroDuracaoSeg"] = cg.retroDuracaoSeg;
    g["paradaLongaDias"] = cg.paradaLongaDias;
    g["diasMaxPendente"] = cg.diasMaxPendente;
    g["modoManual"] = cg.modoManual;
    JsonArray er = g["etoReferencia"].to<JsonArray>();
    for (int m = 0; m < 12; ++m) er.add(cg.etoReferencia[m]);
    g["saidaBomba"] = cg.saidaBomba;
    g["saidaInjetora"] = cg.saidaInjetora;
    g["saidaRetrolavagem"] = cg.saidaRetrolavagem;
    for (int t = 0; t < MAX_TANQUES; ++t) {
        char k[20];
        snprintf(k, sizeof(k), "saidaTanque%d", t + 1);
        g[k] = cg.saidaTanque[t];
        snprintf(k, sizeof(k), "saidaAgitador%d", t + 1);
        g[k] = cg.saidaAgitador[t];
    }
    JsonObject s = g["sensores"].to<JsonObject>();
    s["pressaoFundoEscalaBar"] = cg.sensores.pressaoFundoEscalaBar;
    s["correnteAmperePorVolt"] = cg.sensores.correnteAmperePorVolt;
    s["modbusEndereco"] = cg.sensores.modbusEndereco;
    s["modbusFuncao"] = cg.sensores.modbusFuncao;
    s["modbusRegistroTemp"] = cg.sensores.modbusRegistroTemp;
    s["modbusRegistroUr"] = cg.sensores.modbusRegistroUr;
    s["modbusEscala"] = cg.sensores.modbusEscala;
    s["modbusBaud"] = cg.sensores.modbusBaud;

    doc["numSetores"] = c.numSetores;
    JsonArray setores = doc["setores"].to<JsonArray>();
    for (int i = 0; i < MAX_SETORES; ++i) {
        const ConfigSetor& cs = c.setores[i];
        JsonObject o = setores.add<JsonObject>();
        o["nome"] = cs.nome;
        o["saida"] = cs.saida;
        o["ativo"] = cs.ativo;
        o["modo"] = cs.modo == ModoManejo::TurnoFixo ? "turno" : "gatilho";
        o["intervaloTurnoDias"] = cs.intervaloTurnoDias;
        o["tempoMaximoMin"] = cs.tempoMaximoMin;
        o["tempoManualMin"] = cs.tempoManualMin;
        o["cc"] = cs.capacidadeCampo;
        o["pmp"] = cs.pontoMurcha;
        o["ds"] = cs.densidade;
        o["z"] = cs.profundidadeRaiz;
        o["f"] = cs.fatorF;
        o["ei"] = cs.eficiencia;
        o["vazaoEmissorLh"] = cs.vazaoEmissorLh;
        o["emissoresPorPlanta"] = cs.emissoresPorPlanta;
        o["espacamentoLinhasM"] = cs.espacamentoLinhasM;
        o["espacamentoPlantasM"] = cs.espacamentoPlantasM;
        o["areaMolhadaPct"] = cs.areaMolhadaPct;
        o["anoPlantio"] = cs.anoPlantio;
        o["mesPlantio"] = cs.mesPlantio;
        o["avancoMin"] = cs.avancoMin;
        o["limpezaMin"] = cs.limpezaMin;
    }

    JsonArray tanques = doc["tanques"].to<JsonArray>();
    for (int t = 0; t < MAX_TANQUES; ++t) {
        JsonObject o = tanques.add<JsonObject>();
        o["nome"] = c.tanques[t].nome;
        o["agitacaoAntesMin"] = c.tanques[t].agitacaoAntesMin;
        o["agitacaoLigadoMin"] = c.tanques[t].agitacaoLigadoMin;
        o["agitacaoDesligadoMin"] = c.tanques[t].agitacaoDesligadoMin;
    }

    JsonArray aps = doc["aplicacoes"].to<JsonArray>();
    for (int a = 0; a < MAX_APLICACOES; ++a) {
        const Aplicacao& ap = c.aplicacoes[a];
        if (ap.id == 0) continue;
        JsonObject o = aps.add<JsonObject>();
        char data[12];
        dataParaTexto(ap.data, data, sizeof(data));
        o["slot"] = a;
        o["id"] = ap.id;
        o["data"] = data;
        o["tanque"] = ap.tanque;
        JsonArray inj = o["injecaoSeg"].to<JsonArray>();
        for (int s2 = 0; s2 < MAX_SETORES; ++s2) inj.add(ap.injecaoSeg[s2]);
    }
    doc["proximoIdAplicacao"] = c.proximoIdAplicacao;

    JsonObject kc = doc["kc"].to<JsonObject>();
    JsonArray idades = kc["idadeMaxMeses"].to<JsonArray>();
    JsonArray valores = kc["valores"].to<JsonArray>();
    for (int f = 0; f < TabelaKc::FAIXAS; ++f) {
        idades.add(c.kc.idadeMaxMeses[f]);
        JsonArray linha = valores.add<JsonArray>();
        for (int m = 0; m < 12; ++m) linha.add(c.kc.valores[f][m]);
    }
}

void configDeJson(Config& c, JsonVariantConst raiz) {
    JsonVariantConst g = raiz["geral"];
    if (!g.isNull()) {
        ConfigGeral& cg = c.geral;
        lerTexto(g, "nome", cg.nomePropriedade, sizeof(cg.nomePropriedade));
        ler(g, "latitude", cg.latitude);
        ler(g, "horaInicio", cg.horaInicio);
        ler(g, "minutoInicio", cg.minutoInicio);
        ler(g, "chuvaMinimaMm", cg.chuvaMinimaMm);
        ler(g, "chuvaInterrompeMmH", cg.chuvaInterrompeMmH);
        ler(g, "mmPorPulso", cg.mmPorPulso);
        ler(g, "usaPressao", cg.usaPressao);
        ler(g, "pressaoMinBar", cg.pressaoMinBar);
        ler(g, "pressaoMaxBar", cg.pressaoMaxBar);
        ler(g, "tempoEstabilizacaoSeg", cg.tempoEstabilizacaoSeg);
        ler(g, "tempoFalhaPressaoSeg", cg.tempoFalhaPressaoSeg);
        ler(g, "tempoFalhaInjecaoSeg", cg.tempoFalhaInjecaoSeg);
        ler(g, "usaCorrente", cg.usaCorrente);
        ler(g, "correnteMinA", cg.correnteMinA);
        ler(g, "tempoBombaSecoSeg", cg.tempoBombaSecoSeg);
        ler(g, "usaRetornoContator", cg.usaRetornoContator);
        ler(g, "tempoRetornoContatorSeg", cg.tempoRetornoContatorSeg);
        ler(g, "sobreposicaoSeg", cg.sobreposicaoSeg);
        ler(g, "retroIntervaloHoras", cg.retroIntervaloHoras);
        ler(g, "retroDuracaoSeg", cg.retroDuracaoSeg);
        ler(g, "paradaLongaDias", cg.paradaLongaDias);
        ler(g, "diasMaxPendente", cg.diasMaxPendente);
        ler(g, "modoManual", cg.modoManual);
        JsonArrayConst er = g["etoReferencia"];
        for (int m = 0; m < 12 && m < static_cast<int>(er.size()); ++m)
            if (er[m].is<float>()) cg.etoReferencia[m] = er[m].as<float>();
        ler(g, "saidaBomba", cg.saidaBomba);
        ler(g, "saidaInjetora", cg.saidaInjetora);
        ler(g, "saidaRetrolavagem", cg.saidaRetrolavagem);
        for (int t = 0; t < MAX_TANQUES; ++t) {
            char k[20];
            snprintf(k, sizeof(k), "saidaTanque%d", t + 1);
            ler(g, k, cg.saidaTanque[t]);
            snprintf(k, sizeof(k), "saidaAgitador%d", t + 1);
            ler(g, k, cg.saidaAgitador[t]);
        }
        JsonVariantConst s = g["sensores"];
        if (!s.isNull()) {
            ConfigSensores& cs = cg.sensores;
            ler(s, "pressaoFundoEscalaBar", cs.pressaoFundoEscalaBar);
            ler(s, "correnteAmperePorVolt", cs.correnteAmperePorVolt);
            ler(s, "modbusEndereco", cs.modbusEndereco);
            ler(s, "modbusFuncao", cs.modbusFuncao);
            ler(s, "modbusRegistroTemp", cs.modbusRegistroTemp);
            ler(s, "modbusRegistroUr", cs.modbusRegistroUr);
            ler(s, "modbusEscala", cs.modbusEscala);
            ler(s, "modbusBaud", cs.modbusBaud);
        }
    }

    ler(raiz, "numSetores", c.numSetores);
    JsonArrayConst setores = raiz["setores"].as<JsonArrayConst>();
    int i = 0;
    for (JsonVariantConst o : setores) {
        if (i >= MAX_SETORES) break;
        ConfigSetor& cs = c.setores[i++];
        lerTexto(o, "nome", cs.nome, sizeof(cs.nome));
        ler(o, "saida", cs.saida);
        ler(o, "ativo", cs.ativo);
        JsonVariantConst modo = o["modo"];
        if (!modo.isNull()) {
            const char* m = modo.as<const char*>();
            cs.modo = (m && strcmp(m, "turno") == 0) ? ModoManejo::TurnoFixo : ModoManejo::Gatilho;
        }
        ler(o, "intervaloTurnoDias", cs.intervaloTurnoDias);
        ler(o, "tempoMaximoMin", cs.tempoMaximoMin);
        ler(o, "tempoManualMin", cs.tempoManualMin);
        ler(o, "cc", cs.capacidadeCampo);
        ler(o, "pmp", cs.pontoMurcha);
        ler(o, "ds", cs.densidade);
        ler(o, "z", cs.profundidadeRaiz);
        ler(o, "f", cs.fatorF);
        ler(o, "ei", cs.eficiencia);
        ler(o, "vazaoEmissorLh", cs.vazaoEmissorLh);
        ler(o, "emissoresPorPlanta", cs.emissoresPorPlanta);
        ler(o, "espacamentoLinhasM", cs.espacamentoLinhasM);
        ler(o, "espacamentoPlantasM", cs.espacamentoPlantasM);
        ler(o, "areaMolhadaPct", cs.areaMolhadaPct);
        ler(o, "anoPlantio", cs.anoPlantio);
        ler(o, "mesPlantio", cs.mesPlantio);
        ler(o, "avancoMin", cs.avancoMin);
        ler(o, "limpezaMin", cs.limpezaMin);
    }

    JsonArrayConst tanques = raiz["tanques"].as<JsonArrayConst>();
    int t = 0;
    for (JsonVariantConst o : tanques) {
        if (t >= MAX_TANQUES) break;
        ConfigTanque& ct = c.tanques[t++];
        lerTexto(o, "nome", ct.nome, sizeof(ct.nome));
        ler(o, "agitacaoAntesMin", ct.agitacaoAntesMin);
        ler(o, "agitacaoLigadoMin", ct.agitacaoLigadoMin);
        ler(o, "agitacaoDesligadoMin", ct.agitacaoDesligadoMin);
    }

    ler(raiz, "proximoIdAplicacao", c.proximoIdAplicacao);
    JsonVariantConst aps = raiz["aplicacoes"];
    if (!aps.isNull()) {
        for (int a = 0; a < MAX_APLICACOES; ++a) c.aplicacoes[a] = Aplicacao();
        for (JsonVariantConst o : aps.as<JsonArrayConst>()) {
            int slot = o["slot"] | -1;
            if (slot < 0 || slot >= MAX_APLICACOES || c.aplicacoes[slot].id != 0) {
                slot = -1;
                for (int a = 0; a < MAX_APLICACOES; ++a)
                    if (c.aplicacoes[a].id == 0) {
                        slot = a;
                        break;
                    }
            }
            if (slot < 0) break;
            Aplicacao& ap = c.aplicacoes[slot];
            ap.id = o["id"] | 0;
            if (ap.id == 0) ap.id = c.proximoIdAplicacao++;
            ap.data = textoParaData(o["data"].as<const char*>());
            ap.tanque = o["tanque"] | 0;
            int s2 = 0;
            for (JsonVariantConst v : o["injecaoSeg"].as<JsonArrayConst>()) {
                if (s2 >= MAX_SETORES) break;
                ap.injecaoSeg[s2++] = v.as<uint16_t>();
            }
        }
    }

    JsonVariantConst kc = raiz["kc"];
    if (!kc.isNull()) {
        int f = 0;
        for (JsonVariantConst v : kc["idadeMaxMeses"].as<JsonArrayConst>()) {
            if (f >= TabelaKc::FAIXAS) break;
            c.kc.idadeMaxMeses[f++] = v.as<int>();
        }
        f = 0;
        for (JsonVariantConst linha : kc["valores"].as<JsonArrayConst>()) {
            if (f >= TabelaKc::FAIXAS) break;
            int m = 0;
            for (JsonVariantConst v : linha.as<JsonArrayConst>()) {
                if (m >= 12) break;
                c.kc.valores[f][m++] = v.as<double>();
            }
            ++f;
        }
    }
    validarConfig(c);
}

bool carregarConfig(Config& c) {
    configPadrao(c);
    File f = LittleFS.open(ARQUIVO, "r");
    if (!f) return false;
    JsonDocument doc;
    const DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;
    configDeJson(c, doc.as<JsonVariantConst>());
    return true;
}

bool salvarConfig(const Config& c) {
    JsonDocument doc;
    configParaJson(c, doc);
    // Grava num arquivo temporário e troca: uma queda no meio não perde o cadastro.
    File f = LittleFS.open("/config.tmp", "w");
    if (!f) return false;
    const size_t n = serializeJson(doc, f);
    f.close();
    if (n == 0) return false;
    LittleFS.remove(ARQUIVO);
    return LittleFS.rename("/config.tmp", ARQUIVO);
}
