#include "registro_arquivos.h"

#include <Arduino.h>
#include <LittleFS.h>

#include "datas.h"

using namespace siir;

const char* const RegistroArquivos::EVENTOS = "/eventos.csv";
const char* const RegistroArquivos::CLIMA = "/clima.csv";
const char* const RegistroArquivos::BALANCO = "/balanco.csv";
const char* const RegistroArquivos::DIAS = "/dias.csv";

namespace {

// Limites por arquivo (o .old dobra). Somam ~710 KB, dentro dos 896 KB do LittleFS
// em particoes.csv (o resto da flash vai para as duas áreas de programa da atualização OTA).
const size_t LIMITE_EVENTOS = 64 * 1024;
const size_t LIMITE_CLIMA = 120 * 1024;    // uma linha por hora: ~4,5 meses por arquivo
const size_t LIMITE_BALANCO = 140 * 1024;  // 24 setores: ~2,5 meses por arquivo; 8 setores: ~7
const size_t LIMITE_DIAS = 30 * 1024;      // resumo diário: mais de um ano

const char* const CAB_EVENTOS = "data_hora;tipo;setor;codigo;valor1;valor2;descricao\n";
const char* const CAB_CLIMA = "data_hora;temp_c;ur_pct;chuva_mm;temp_reserva;ur_ok\n";
const char* const CAB_BALANCO =
    "data;setor;eto_mm;metodo;kc;kl;ks;etc_mm;chuva_ef_mm;laa_mm;irn_mm;itn_mm;tempo_calc_min;tempo_min;irrigar;limitado\n";
const char* const CAB_DIAS = "data;tmin;tmax;ur_media;chuva_mm;eto_mm;metodo\n";

const char* nomeMetodo(MetodoEto m) {
    switch (m) {
        case MetodoEto::RedeNeural: return "rede_neural";
        case MetodoEto::Hargreaves: return "hargreaves";
        case MetodoEto::MediaMensal: return "media_mensal";
        case MetodoEto::Referencia: return "referencia";
        default: return "indisponivel";
    }
}

void formatarDataHora(uint32_t epoch, char* s, size_t n) {
    const DataHora d = deEpoch(epoch);
    snprintf(s, n, "%04d-%02d-%02d %02d:%02d:%02d", d.ano, d.mes, d.dia, d.hora, d.minuto, d.segundo);
}

void formatarData(uint32_t aaaammdd, char* s, size_t n) {
    int a, m, d;
    dataDeCompacta(aaaammdd, a, m, d);
    snprintf(s, n, "%04d-%02d-%02d", a, m, d);
}

}  // namespace

bool RegistroArquivos::iniciar() {
    ok_ = LittleFS.begin(true);
    return ok_;
}

void RegistroArquivos::anexar(const char* arquivo, const char* cabecalho, const char* linha,
                              size_t limite) {
    if (!ok_) return;
    bool novo = !LittleFS.exists(arquivo);
    if (!novo) {
        File f = LittleFS.open(arquivo, "r");
        const size_t tam = f ? f.size() : 0;
        if (f) f.close();
        if (tam >= limite) {
            char antigo[40];
            snprintf(antigo, sizeof(antigo), "%s.old", arquivo);
            LittleFS.remove(antigo);
            LittleFS.rename(arquivo, antigo);
            novo = true;
        }
    }
    File f = LittleFS.open(arquivo, "a");
    if (!f) return;
    if (novo) f.print(cabecalho);
    // Vírgula decimal: o Excel em português abre o CSV (separado por ";") direto.
    char buf[256];
    size_t i = 0;
    for (; linha[i] && i < sizeof(buf) - 1; ++i) buf[i] = linha[i] == '.' ? ',' : linha[i];
    buf[i] = '\0';
    f.print(buf);
    f.close();
}

void RegistroArquivos::evento(const Evento& e) {
    char quando[24];
    formatarDataHora(e.epoch, quando, sizeof(quando));
    char texto[110];
    descreverEvento(e, texto, sizeof(texto));
    char linha[220];
    snprintf(linha, sizeof(linha), "%s;%s;%d;%d;%.2f;%.2f;%s\n", quando, nomeTipoEvento(e.tipo),
             e.setor >= 0 ? e.setor + 1 : 0, e.codigo, e.valor1, e.valor2, texto);
    anexar(EVENTOS, CAB_EVENTOS, linha, LIMITE_EVENTOS);
}

void RegistroArquivos::climaHora(uint32_t epoch, double temp, double ur, double chuvaMm,
                                 bool tempReserva, bool urOk) {
    char quando[24];
    formatarDataHora(epoch, quando, sizeof(quando));
    char linha[96];
    snprintf(linha, sizeof(linha), "%s;%.1f;%.0f;%.2f;%d;%d\n", quando, temp, ur, chuvaMm,
             tempReserva ? 1 : 0, urOk ? 1 : 0);
    anexar(CLIMA, CAB_CLIMA, linha, LIMITE_CLIMA);
}

void RegistroArquivos::balancoDia(uint32_t data, int setor, double eto, MetodoEto metodo, double kc,
                                  double kl, const ResultadoDia& r) {
    char d[12];
    formatarData(data, d, sizeof(d));
    char linha[200];
    snprintf(linha, sizeof(linha),
             "%s;%d;%.2f;%s;%.2f;%.3f;%.3f;%.2f;%.1f;%.1f;%.1f;%.1f;%.0f;%.0f;%d;%d\n", d, setor + 1, eto,
             nomeMetodo(metodo), kc, kl, r.ks, r.etc, r.chuvaEfetiva, r.laa, r.irn, r.itn,
             r.tempoCalculadoMin, r.tempoMin, r.irrigar ? 1 : 0, r.limitadoPeloMaximo ? 1 : 0);
    anexar(BALANCO, CAB_BALANCO, linha, LIMITE_BALANCO);
}

void RegistroArquivos::diaFechado(uint32_t data, const ClimaDia& c, double chuvaMm, double eto,
                                  MetodoEto metodo) {
    char d[12];
    formatarData(data, d, sizeof(d));
    char linha[120];
    if (c.temTemperatura) {
        snprintf(linha, sizeof(linha), "%s;%.1f;%.1f;%.0f;%.1f;%.2f;%s\n", d, c.tmin, c.tmax,
                 c.temUr ? c.urMedia : -1.0, chuvaMm, eto, nomeMetodo(metodo));
    } else {
        snprintf(linha, sizeof(linha), "%s;;;;%.1f;%.2f;%s\n", d, chuvaMm, eto, nomeMetodo(metodo));
    }
    anexar(DIAS, CAB_DIAS, linha, LIMITE_DIAS);
}
