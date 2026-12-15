#include "remoto.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_task_wdt.h>

#include "codigo_rede.h"
#include "config_json.h"
#include "enlace.h"
#include "mensagens.h"
#include "perfil.h"
#include "placa.h"
#include "radio_mesh.h"
#include "sinal.h"
#include "versao.h"

using namespace siir;
using namespace siir::lora;

namespace {

const uint32_t SINAL_PARADO_MS = 300000;    // a cada 5 min
const uint32_t SINAL_FILA_MS = 60000;       // a cada minuto durante a fila
const uint32_t SINAL_MINIMO_MS = 15000;     // nunca mais de um a cada 15 s
const uint32_t GUARDA_JANELA_MS = 600000;
const uint32_t NOVA_TENTATIVA_MS[] = {120000, 300000, 600000, 1800000, 3600000};

struct OpcoesRemoto {
    bool ativo = false;
    uint16_t id = 0;
    uint8_t nivel = REMOTO_COMANDAR;
    bool temRede = false;
    DadosRede rede;
};

Sistema* sis = nullptr;
OpcoesRemoto op;
RadioMesh radio;
Enlace enlace;
bool radioOk = false;
uint32_t proximaTentativaMs = 0;
uint8_t tentativas = 0;

// pedido recebido, à espera do enlace livre para a resposta
uint8_t pedidoBuf[MAX_MENSAGEM];
size_t pedidoN = 0;
bool pedidoPendente = false;

uint32_t ultimoSinalMs = 0;
uint32_t assinaturaAnterior = 0;
bool sinalForcado = true;
uint32_t alarmesAvisados = 0;
uint32_t ultimaGuardaMs = 0;
uint32_t ultimoGuardado = 0;
uint32_t versaoCadastro = 0;
uint32_t versaoCadastroMs = 0;

void alimentar() {
    esp_task_wdt_reset();
    HardwareEsp32::batimento();
}

void carregarOpcoes() {
    Preferences p;
    p.begin("lora", true);
    op.ativo = p.getBool("ativo", false);
    op.id = p.getUShort("id", 0);
    op.nivel = p.getUChar("nivel", REMOTO_COMANDAR);
    op.temRede = p.getBytesLength("rede") == sizeof(DadosRede);
    if (op.temRede) p.getBytes("rede", &op.rede, sizeof(DadosRede));
    p.end();
}

class OuvinteControlador : public Ouvinte {
public:
    void aoReceberMensagem(uint16_t origem, const uint8_t* d, size_t n) override {
        if (origem != ID_PONTE || n == 0 || d[0] != MSG_PEDIDO || n > sizeof(pedidoBuf)) return;
        memcpy(pedidoBuf, d, n);  // a resposta sai quando o enlace estiver livre
        pedidoN = n;
        pedidoPendente = true;
    }
    void reservarContador(uint32_t ate) override {
        Preferences p;
        p.begin("lora", false);
        p.putULong("cont", ate);
        p.end();
    }
};
OuvinteControlador ouvinte;

uint32_t crc32(const uint8_t* b, size_t n, uint32_t crc = 0xFFFFFFFFu) {
    for (size_t i = 0; i < n; ++i) {
        crc ^= b[i];
        for (int k = 0; k < 8; ++k) crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
    }
    return crc;
}

// Muda sempre que o cadastro muda: a ponte refaz a cópia que guarda.
uint32_t calcularVersaoCadastro() {
    if (versaoCadastroMs && millis() - versaoCadastroMs < 60000) return versaoCadastro;
    JsonDocument doc;
    configParaJson(sis->cfg, doc);
    String s;
    serializeJson(doc, s);
    versaoCadastro = ~crc32(reinterpret_cast<const uint8_t*>(s.c_str()), s.length());
    versaoCadastroMs = millis();
    return versaoCadastro;
}

void montarSinal(Sinal& s) {
    Controlador& c = sis->ctrl;
    int a = 0, b = 0, d = 0;
    sscanf(SIIR_VERSAO, "%d.%d.%d", &a, &b, &d);
    s.versao[0] = static_cast<uint8_t>(a);
    s.versao[1] = static_cast<uint8_t>(b);
    s.versao[2] = static_cast<uint8_t>(d);
    s.estadoFila = static_cast<uint8_t>(c.estadoFila());
    const ItemFila* it = c.itemAtual();
    if (it && static_cast<SituacaoItem>(it->situacao) == SituacaoItem::EmAndamento) {
        s.setor = it->setor;
        s.fase = it->fase;
    }
    const uint32_t r = c.restanteFilaSeg() / 60;
    s.restanteMin = static_cast<uint16_t>(r > 65535 ? 65535 : r);
    const LeituraEntradas& en = c.entradas();
    if (en.pressaoOk) {
        const double p = en.pressaoBar * 10.0 + 0.5;
        s.pressaoDeciBar = static_cast<uint8_t>(p < 0 ? 0 : (p > 254 ? 254 : p));
    }
    for (int i = 1; i < MAX_CODIGOS_ALARME && i < 32; ++i)
        if (c.alarmes().ativo(static_cast<CodigoAlarme>(i))) s.alarmes |= 1u << i;
    s.versaoCadastro = calcularVersaoCadastro();
    s.epoch = c.ultimoTick();
    if (sis->relogio.valido()) s.marcas |= SINAL_RELOGIO_OK;
    if (sis->fram.presente() && c.memoriaOk()) s.marcas |= SINAL_MEMORIA_OK;
    if (en.emergenciaAtiva) s.marcas |= SINAL_EMERGENCIA;
    if (sis->cfg.geral.modoManual) s.marcas |= SINAL_MODO_MANUAL;
    if (en.contatorLigado) s.marcas |= SINAL_BOMBA;
    if (sis->hw.saidasOk()) s.marcas |= SINAL_SAIDAS_OK;
    s.marcas |= SINAL_REMOTO_VER;
    if (op.nivel >= REMOTO_COMANDAR) s.marcas |= SINAL_REMOTO_COMANDO;
    strncpy(s.nome, sis->cfg.geral.nomePropriedade, sizeof(s.nome) - 1);
}

void responderPedido() {
    Pedido p;
    if (!lerPedido(pedidoBuf, pedidoN, p)) {
        pedidoPendente = false;
        return;
    }
    String corpo;
    const int codigo = executarApiRemota(p.metodo, p.caminho, reinterpret_cast<const char*>(p.corpo), p.nCorpo,
                                         op.nivel, corpo);
    static uint8_t m[MAX_MENSAGEM];
    size_t n = montarResposta(p.id, static_cast<uint16_t>(codigo), reinterpret_cast<const uint8_t*>(corpo.c_str()),
                              corpo.length(), m, sizeof(m));
    if (!n) {
        const char* grande = "{\"ok\":false,\"mensagem\":\"Resposta grande demais para o radio\"}";
        n = montarResposta(p.id, 413, reinterpret_cast<const uint8_t*>(grande), strlen(grande), m, sizeof(m));
    }
    if (enlace.enviarMensagem(ID_PONTE, m, n)) pedidoPendente = false;
    sinalForcado = true;  // um comando pode ter mudado o estado
}

void avisarAlarmesNovos() {
    Controlador& c = sis->ctrl;
    uint32_t ativos = 0;
    for (int i = 1; i < MAX_CODIGOS_ALARME && i < 32; ++i)
        if (c.alarmes().ativo(static_cast<CodigoAlarme>(i))) ativos |= 1u << i;
    const uint32_t novos = ativos & ~alarmesAvisados;
    if (ativos != alarmesAvisados) sinalForcado = true;
    if (!novos) {
        alarmesAvisados = ativos;  // alarmes que sumiram saem no próximo sinal
        return;
    }
    if (!enlace.livre()) return;
    JsonDocument doc;
    doc["nome"] = sis->cfg.geral.nomePropriedade;
    doc["epoch"] = c.ultimoTick();
    JsonArray a = doc["alarmes"].to<JsonArray>();
    for (int i = 1; i < 32; ++i) {
        if (!(novos & (1u << i))) continue;
        const CodigoAlarme cod = static_cast<CodigoAlarme>(i);
        JsonObject o = a.add<JsonObject>();
        o["codigo"] = i;
        o["nome"] = nomeAlarme(cod);
        o["setor"] = c.alarmes().info(cod).setor;
    }
    static uint8_t m[600];
    m[0] = MSG_EVENTO;
    const size_t n = serializeJson(doc, reinterpret_cast<char*>(&m[1]), sizeof(m) - 1);
    if (n && enlace.enviarMensagem(ID_PONTE, m, n + 1)) alarmesAvisados = ativos;
}

void talvezMandarSinal() {
    const uint32_t agora = millis();
    Controlador& c = sis->ctrl;
    const ItemFila* it = c.itemAtual();
    const uint32_t assinatura = static_cast<uint32_t>(c.estadoFila()) * 1000003u +
                                (it ? it->setor * 131u + it->fase : 0u) + (c.entradas().contatorLigado ? 7u : 0u);
    if (assinatura != assinaturaAnterior) sinalForcado = true;
    const uint32_t intervalo = c.estadoFila() == EstadoFila::Executando ? SINAL_FILA_MS : SINAL_PARADO_MS;
    if (agora - ultimoSinalMs < SINAL_MINIMO_MS) return;
    if (!sinalForcado && agora - ultimoSinalMs < intervalo) return;
    Sinal s;
    montarSinal(s);
    uint8_t b[128];
    const size_t n = codificarSinal(s, b, perfilRadio(op.rede.perfil).carga - TAM_SOBRECARGA);
    if (n && enlace.enviarSinal(ID_PONTE, b, n)) {
        ultimoSinalMs = agora;
        sinalForcado = false;
        assinaturaAnterior = assinatura;
    }
}

void guardarJanela() {
    const uint32_t u = enlace.ultimoContadorDe(ID_PONTE);
    if (u == ultimoGuardado) return;
    Preferences p;
    p.begin("lora", false);
    p.putULong("ultP", u);
    p.end();
    ultimoGuardado = u;
}

bool ligarRadio() {
    radioOk = false;
    if (!op.ativo || !op.temRede || op.id < 1 || op.id > 2046) return false;
    radio.iniciar(Serial1, PINO_RADIO_RX, PINO_RADIO_TX, PINO_RADIO_LIGA);
    if (!radio.configurar(op.id, op.rede.senhaMesh, op.rede.perfil, false, alimentar)) {
        radio.desligar();
        return false;
    }
    const PerfilRadio& pr = perfilRadio(op.rede.perfil);
    ParametrosEnlace pe;
    pe.idLocal = op.id;
    pe.rede = op.rede.rede;
    memcpy(pe.chave, op.rede.chave, 16);
    pe.cargaMesh = pr.carga;
    pe.ritmoMs = ritmoEnvioMs(pr);
    pe.esperaConfirmaMs = esperaConfirmaMs(pr);
    pe.vagasRecepcao = 1;
    pe.soDaPonte = true;
    Preferences p;
    p.begin("lora", true);
    const uint32_t cont = p.getULong("cont", 1);
    const uint32_t ultP = p.getULong("ultP", 0);
    p.end();
    enlace.configurar(pe, &radio, &ouvinte, cont);
    enlace.restaurarJanela(ID_PONTE, ultP);
    ultimoGuardado = ultP;
    radioOk = true;
    tentativas = 0;
    sinalForcado = true;
    return true;
}

}  // namespace

void iniciarRemoto(Sistema& s) {
    sis = &s;
    carregarOpcoes();
    if (!op.ativo) return;
    if (!ligarRadio()) {
        proximaTentativaMs = millis() + NOVA_TENTATIVA_MS[0];
        Serial.printf("LoRa: %s\n", radio.erro());
    } else {
        Serial.printf("LoRa: modulo %08lX, ID %u, perfil %s\n", static_cast<unsigned long>(radio.uid()), op.id,
                      perfilRadio(op.rede.perfil).nome);
    }
}

void atenderRemoto() {
    if (!sis || !op.ativo) return;
    const uint32_t agora = millis();
    if (!radioOk || radio.precisaReconfigurar()) {
        if (static_cast<int32_t>(agora - proximaTentativaMs) < 0) return;
        if (!ligarRadio()) {
            const uint8_t k = tentativas < 4 ? tentativas : 4;
            proximaTentativaMs = millis() + NOVA_TENTATIVA_MS[k];
            if (tentativas < 255) ++tentativas;
            return;
        }
    }
    radio.atender(enlace);
    enlace.tick(millis());
    if (pedidoPendente && enlace.livre()) responderPedido();
    avisarAlarmesNovos();
    talvezMandarSinal();
    if (agora - ultimaGuardaMs >= GUARDA_JANELA_MS) {
        ultimaGuardaMs = agora;
        guardarJanela();
    }
}

void estadoRemoto(JsonDocument& doc) {
    doc["ativo"] = op.ativo;
    doc["id"] = op.id;
    doc["nivel"] = op.nivel;
    doc["temRede"] = op.temRede;
    if (op.temRede) {
        char r[8];
        snprintf(r, sizeof(r), "%04X", op.rede.rede);
        doc["rede"] = r;
        doc["perfil"] = perfilRadio(op.rede.perfil).nome;
    }
    JsonObject m = doc["modulo"].to<JsonObject>();
    m["presente"] = radio.presente();
    m["erro"] = radio.erro();
    if (radio.presente()) {
        char u[12];
        snprintf(u, sizeof(u), "%08lX", static_cast<unsigned long>(radio.uid()));
        m["uid"] = u;
        m["id"] = radio.idModulo();
    }
    m["religamentos"] = radio.religamentos();
    if (radioOk) {
        const EstatisticasEnlace& e = enlace.estatisticas();
        JsonObject en = doc["enlace"].to<JsonObject>();
        en["quadrosEnviados"] = e.quadrosEnviados;
        en["quadrosRecebidos"] = e.quadrosRecebidos;
        en["recusadosChave"] = e.recusadosChave;
        en["recusadosRepetidos"] = e.recusadosRepetidos;
        en["reenvios"] = e.reenvios;
        en["mensagensFalhas"] = e.mensagensFalhas;
        en["ultimoContatoSeg"] = e.ultimoContatoMs ? static_cast<int32_t>((millis() - e.ultimoContatoMs) / 1000) : -1;
    }
}

bool salvarRemoto(JsonVariantConst o, const char*& mensagem) {
    OpcoesRemoto novo = op;
    novo.ativo = o["ativo"] | op.ativo;
    novo.id = o["id"] | op.id;
    novo.nivel = o["nivel"] | op.nivel;
    const char* codigo = o["codigo"] | "";
    if (codigo[0]) {
        if (!lerCodigoRede(codigo, novo.rede)) {
            mensagem = "Codigo da rede invalido: copie de novo da pagina da ponte";
            return false;
        }
        novo.temRede = true;
    }
    if (novo.nivel < REMOTO_VER || novo.nivel > REMOTO_CONFIGURAR) novo.nivel = REMOTO_COMANDAR;
    if (novo.ativo && (novo.id < 1 || novo.id > 2046)) {
        mensagem = "Numero do controlador: de 1 a 2046, um para cada controlador da rede";
        return false;
    }
    if (novo.ativo && !novo.temRede) {
        mensagem = "Falta o codigo da rede";
        return false;
    }
    Preferences p;
    p.begin("lora", false);
    p.putBool("ativo", novo.ativo);
    p.putUShort("id", novo.id);
    p.putUChar("nivel", novo.nivel);
    if (codigo[0]) {
        p.putBytes("rede", &novo.rede, sizeof(DadosRede));
        p.putULong("ultP", 0);  // rede nova: a janela da ponte recomeça
    }
    p.end();
    const bool religar = novo.ativo != op.ativo || novo.id != op.id || codigo[0];
    op = novo;
    if (!op.ativo) {
        radio.desligar();
        radioOk = false;
    } else if (religar) {
        proximaTentativaMs = millis();
        radioOk = false;
        tentativas = 0;
        if (!ligarRadio()) {
            mensagem = radio.erro()[0] ? radio.erro() : "Radio nao configurado";
            proximaTentativaMs = millis() + NOVA_TENTATIVA_MS[0];
            return false;
        }
    }
    mensagem = op.ativo ? "Radio LoRa configurado" : "Radio LoRa desligado";
    return true;
}
