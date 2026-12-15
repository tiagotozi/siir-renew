#include <Preferences.h>
#include <esp_mac.h>
#include <esp_random.h>

#include "enlace.h"
#include "mensagens.h"
#include "perfil.h"
#include "../placa.h"
#include "../radio_mesh.h"
#include "ponte.h"

using namespace siir::lora;

namespace ponte {

Opcoes op;

namespace {

const int MAX_PEDIDOS = 12;
const int MAX_COPIAS = 24;
const size_t MAX_BYTES_COPIAS = 96 * 1024;
const uint32_t FILA_MAXIMA_MS = 300000;
const uint32_t GUARDA_JANELAS_MS = 600000;
const uint32_t PRONTO_GUARDADO_MS = 90000;

RadioMesh radio;
Enlace enlace;
bool radioOk = false;
void (*alimentar_)() = nullptr;
uint32_t proximaTentativaMs = 0;
Controlador ctrls[MAX_CONTROLADORES];

enum class Etapa : uint8_t { Livre, Fila, Enviado, Pronto };
struct PedidoP {
    Etapa etapa = Etapa::Livre;
    uint32_t numero = 0;
    Origem origem = Origem::Http;
    char idMqtt[40] = "";
    uint16_t ctrl = 0;
    char metodo = 'G';
    char caminho[48] = "";
    String corpo;
    uint8_t idLora = 0;
    int codigo = 0;
    String resposta;
    const char* erro = nullptr;
    uint32_t idadeSeg = 0;
    uint32_t criadoMs = 0, enviadoMs = 0, prontoMs = 0;
};
PedidoP pedidos[MAX_PEDIDOS];
int emVoo = -1;  // pedido mandado pelo rádio, à espera da resposta
uint32_t proximoNumero = 1;
uint8_t proximoIdLora = 1;

struct Copia {
    bool usada = false;
    uint16_t ctrl = 0;
    char caminho[32] = "";
    String corpo;
    uint32_t ms = 0;
};
Copia copias[MAX_COPIAS];

struct EventoGuardado {
    uint16_t ctrl = 0;
    uint32_t epoch = 0;
    String json;
};
EventoGuardado eventos[10];
int nEventos = 0;

uint32_t ultimaGuardaMs = 0;

const char* NOMES_FILA[] = {"vazia", "executando", "parada", "suspensa", "emergencia", "concluida",
                            "interrompida_chuva", "cancelada"};
const char* NOMES_FASE[] = {"pendente", "agua", "injecao", "limpeza", "concluido"};

Controlador* acharControlador(uint16_t id, bool criar) {
    for (auto& c : ctrls)
        if (c.visto && c.id == id) return &c;
    if (!criar) return nullptr;
    for (auto& c : ctrls)
        if (!c.visto) {
            c = Controlador();
            c.visto = true;
            c.id = id;
            return &c;
        }
    return nullptr;
}

uint32_t validadeMs(const char* caminho) {
    if (!strcmp(caminho, "/api/estado")) return 12000;
    if (!strcmp(caminho, "/api/fila")) return 30000;
    if (!strcmp(caminho, "/api/setores") || !strcmp(caminho, "/api/aplicacoes")) return 60000;
    if (!strcmp(caminho, "/api/config")) return 3600000;  // e sai antes se o cadastro mudar
    if (!strcmp(caminho, "/api/dias") || !strcmp(caminho, "/api/firmware")) return 600000;
    return 0;
}

Copia* acharCopia(uint16_t ctrl, const char* caminho) {
    for (auto& c : copias)
        if (c.usada && c.ctrl == ctrl && !strcmp(c.caminho, caminho)) return &c;
    return nullptr;
}

void esquecerCopias(uint16_t ctrl, bool soCadastro) {
    for (auto& c : copias) {
        if (!c.usada || c.ctrl != ctrl) continue;
        if (soCadastro && strcmp(c.caminho, "/api/config") && strcmp(c.caminho, "/api/setores") &&
            strcmp(c.caminho, "/api/aplicacoes"))
            continue;
        c.usada = false;
        c.corpo = String();
    }
}

void guardarCopia(uint16_t ctrl, const char* caminho, const String& corpo) {
    if (!validadeMs(caminho) || strlen(caminho) >= sizeof(Copia::caminho)) return;
    Copia* c = acharCopia(ctrl, caminho);
    for (;;) {
        size_t total = 0;
        bool temVaga = false;
        for (auto& x : copias) {
            if (x.usada && &x != c) total += x.corpo.length();
            if (!x.usada) temVaga = true;
        }
        if (total + corpo.length() <= MAX_BYTES_COPIAS && (c || temVaga)) break;
        Copia* velha = nullptr;  // tira a mais antiga
        for (auto& x : copias)
            if (x.usada && &x != c && (!velha || millis() - x.ms > millis() - velha->ms)) velha = &x;
        if (!velha) return;
        velha->usada = false;
        velha->corpo = String();
    }
    if (!c) {
        for (auto& x : copias)
            if (!x.usada) {
                c = &x;
                break;
            }
    }
    if (!c) return;
    c->usada = true;
    c->ctrl = ctrl;
    strncpy(c->caminho, caminho, sizeof(c->caminho) - 1);
    c->corpo = corpo;
    c->ms = millis();
}

void terminarPedido(PedidoP& p, int codigo, const String& resposta, const char* erro, uint32_t idade) {
    p.etapa = Etapa::Pronto;
    p.codigo = codigo;
    p.resposta = resposta;
    p.erro = erro;
    p.idadeSeg = idade;
    p.prontoMs = millis();
    p.corpo = String();
    if (p.origem == Origem::Mqtt) {
        String env;
        montarEnvelope(env, p.idMqtt, codigo, idade, resposta, erro);
        publicarResposta(p.idMqtt, p.ctrl, env);
        p.etapa = Etapa::Livre;
        p.resposta = String();
    }
}

void falharEmVoo(const char* erro) {
    if (emVoo < 0) return;
    PedidoP& p = pedidos[emVoo];
    if (Controlador* c = acharControlador(p.ctrl, false)) ++c->pedidosFalhos;
    terminarPedido(p, 504, String(), erro, 0);
    emVoo = -1;
}

uint32_t esperaRespostaMs() {
    const PerfilRadio& pr = perfilRadio(op.rede.perfil);
    return 60000 + 30 * ritmoEnvioMs(pr);
}

void tentarMandar() {
    if (emVoo >= 0 || !enlace.livre()) return;
    int escolhido = -1;
    for (int i = 0; i < MAX_PEDIDOS; ++i)
        if (pedidos[i].etapa == Etapa::Fila && (escolhido < 0 || pedidos[i].criadoMs < pedidos[escolhido].criadoMs))
            escolhido = i;
    if (escolhido < 0) return;
    PedidoP& p = pedidos[escolhido];
    static uint8_t m[MAX_MENSAGEM];
    p.idLora = proximoIdLora++;
    const size_t n = montarPedido(p.idLora, p.metodo, p.caminho, reinterpret_cast<const uint8_t*>(p.corpo.c_str()),
                                  p.corpo.length(), m, sizeof(m));
    if (!n || !enlace.enviarMensagem(p.ctrl, m, n)) {
        terminarPedido(p, 413, String(), "pedido grande demais para o radio", 0);
        return;
    }
    p.etapa = Etapa::Enviado;
    p.enviadoMs = millis();
    emVoo = escolhido;
}

void tratarResposta(uint16_t origem, const uint8_t* d, size_t n) {
    Resposta r;
    if (!lerResposta(d, n, r) || emVoo < 0) return;
    PedidoP& p = pedidos[emVoo];
    if (p.ctrl != origem || p.idLora != r.id) return;  // resposta atrasada de um pedido já desistido
    String corpo;
    corpo.reserve(r.nCorpo + 1);
    for (size_t i = 0; i < r.nCorpo; ++i) corpo += static_cast<char>(r.corpo[i]);
    if (r.codigo == 200) {
        if (p.metodo == 'G') {
            guardarCopia(origem, p.caminho, corpo);
        } else {
            esquecerCopias(origem, false);  // um comando ou cadastro novo muda as telas
        }
    }
    emVoo = -1;
    terminarPedido(p, r.codigo, corpo, nullptr, 0);
}

void tratarEvento(uint16_t origem, const uint8_t* d, size_t n) {
    const char* json = reinterpret_cast<const char*>(&d[1]);
    publicarEvento(origem, json, n - 1);
    EventoGuardado& e = eventos[nEventos % 10];
    e.ctrl = origem;
    e.epoch = horaInternet();
    e.json = String();
    for (size_t i = 1; i < n; ++i) e.json += static_cast<char>(d[i]);
    ++nEventos;
}

class OuvintePonte : public Ouvinte {
public:
    void aoReceberMensagem(uint16_t origem, const uint8_t* d, size_t n) override {
        if (Controlador* c = acharControlador(origem, true)) c->contatoMs = millis();
        if (n == 0) return;
        if (d[0] == MSG_RESPOSTA) tratarResposta(origem, d, n);
        else if (d[0] == MSG_EVENTO) tratarEvento(origem, d, n);
    }
    void aoReceberSinal(uint16_t origem, const uint8_t* d, size_t n) override {
        Controlador* c = acharControlador(origem, true);
        if (!c) return;
        Sinal s;
        if (!decodificarSinal(d, n, s)) return;
        if (c->sinalMs && s.versaoCadastro != c->sinal.versaoCadastro) esquecerCopias(origem, true);
        c->sinal = s;
        c->sinalMs = c->contatoMs = millis();
        c->sinalEpoch = horaInternet();
        publicarSinal(*c);
    }
    void aoTerminarEnvio(uint16_t destino, bool ok) override {
        if (!ok && emVoo >= 0 && pedidos[emVoo].ctrl == destino) falharEmVoo("o controlador nao respondeu pelo radio");
    }
    void reservarContador(uint32_t ate) override {
        Preferences p;
        p.begin("lora", false);
        p.putULong("cont", ate);
        p.end();
    }
};
OuvintePonte ouvinte;

void guardarJanelas() {
    Preferences p;
    p.begin("janelas", false);
    for (auto& c : ctrls) {
        if (!c.visto) continue;
        char chave[8];
        snprintf(chave, sizeof(chave), "j%u", c.id);
        const uint32_t u = enlace.ultimoContadorDe(c.id);
        if (u && p.getULong(chave, 0) != u) p.putULong(chave, u);
    }
    p.end();
}

bool ligarRadio() {
    radioOk = false;
    if (!op.temRede) return false;
    radio.iniciar(Serial1, PINO_RADIO_RX, PINO_RADIO_TX, PINO_RADIO_LIGA);
    if (!radio.configurar(ID_PONTE, op.rede.senhaMesh, op.rede.perfil, true, alimentar_)) {
        radio.desligar();
        return false;
    }
    const PerfilRadio& pr = perfilRadio(op.rede.perfil);
    ParametrosEnlace pe;
    pe.idLocal = ID_PONTE;
    pe.rede = op.rede.rede;
    memcpy(pe.chave, op.rede.chave, 16);
    pe.cargaMesh = pr.carga;
    pe.ritmoMs = ritmoEnvioMs(pr);
    pe.esperaConfirmaMs = esperaConfirmaMs(pr);
    pe.vagasRecepcao = 4;
    pe.conferirIdMesh = true;
    Preferences p;
    p.begin("lora", true);
    const uint32_t cont = p.getULong("cont", 1);
    p.end();
    enlace.configurar(pe, &radio, &ouvinte, cont);
    // janelas anti-repetição dos controladores conhecidos
    Preferences j;
    j.begin("janelas", true);
    for (uint16_t id = 1; id <= 64; ++id) {
        char chave[8];
        snprintf(chave, sizeof(chave), "j%u", id);
        const uint32_t u = j.getULong(chave, 0);
        if (u) enlace.restaurarJanela(id, u);
    }
    j.end();
    radioOk = true;
    return true;
}

}  // namespace

void carregarOpcoes() {
    Preferences p;
    p.begin("ponte", true);
    p.getString("nome", op.nome, sizeof(op.nome));
    p.getString("ssid", op.wifiSsid, sizeof(op.wifiSsid));
    p.getString("senha", op.wifiSenha, sizeof(op.wifiSenha));
    p.getString("mqttHost", op.mqttHost, sizeof(op.mqttHost));
    op.mqttPorta = p.getUShort("mqttPorta", 8883);
    p.getString("mqttUsu", op.mqttUsuario, sizeof(op.mqttUsuario));
    p.getString("mqttSenha", op.mqttSenha, sizeof(op.mqttSenha));
    if (!p.getString("prefixo", op.prefixo, sizeof(op.prefixo))) strcpy(op.prefixo, "siir");
    p.getString("fazenda", op.fazenda, sizeof(op.fazenda));
    op.temRede = p.getBytesLength("rede") == sizeof(DadosRede);
    if (op.temRede) p.getBytes("rede", &op.rede, sizeof(DadosRede));
    p.end();
    if (!op.fazenda[0]) {
        uint8_t mac[6];
        esp_read_mac(mac, ESP_MAC_WIFI_STA);
        snprintf(op.fazenda, sizeof(op.fazenda), "faz-%02x%02x%02x", mac[3], mac[4], mac[5]);
    }
    if (!op.temRede) novaRede(PERFIL_PADRAO);
}

void salvarOpcoes() {
    Preferences p;
    p.begin("ponte", false);
    p.putString("nome", op.nome);
    p.putString("ssid", op.wifiSsid);
    p.putString("senha", op.wifiSenha);
    p.putString("mqttHost", op.mqttHost);
    p.putUShort("mqttPorta", op.mqttPorta);
    p.putString("mqttUsu", op.mqttUsuario);
    p.putString("mqttSenha", op.mqttSenha);
    p.putString("prefixo", op.prefixo);
    p.putString("fazenda", op.fazenda);
    if (op.temRede) p.putBytes("rede", &op.rede, sizeof(DadosRede));
    p.end();
}

void novaRede(uint8_t perfil) {
    DadosRede d;
    do {
        d.rede = static_cast<uint16_t>(esp_random());
    } while (d.rede == 0);
    d.senhaMesh = esp_random();
    d.perfil = perfil < NUM_PERFIS ? perfil : PERFIL_PADRAO;
    esp_fill_random(d.chave, sizeof(d.chave));
    op.rede = d;
    op.temRede = true;
    salvarOpcoes();
    Preferences j;  // contadores da rede antiga não valem mais
    j.begin("janelas", false);
    j.clear();
    j.end();
    if (alimentar_) {
        proximaTentativaMs = millis();
        radioOk = false;
    }
}

void iniciarRadio(void (*alimentar)()) {
    alimentar_ = alimentar;
    if (!ligarRadio()) proximaTentativaMs = millis() + 120000;
}

void atenderRadio() {
    const uint32_t agora = millis();
    if (!radioOk || radio.precisaReconfigurar()) {
        if (static_cast<int32_t>(agora - proximaTentativaMs) < 0) return;
        if (!ligarRadio()) {
            proximaTentativaMs = millis() + 300000;
            return;
        }
    }
    radio.atender(enlace);
    enlace.tick(millis());
    if (emVoo >= 0 && enlace.livre() && millis() - pedidos[emVoo].enviadoMs > esperaRespostaMs())
        falharEmVoo("sem resposta do controlador");
    for (auto& p : pedidos) {
        if (p.etapa == Etapa::Fila && agora - p.criadoMs > FILA_MAXIMA_MS)
            terminarPedido(p, 503, String(), "radio ocupado: tente de novo", 0);
        else if (p.etapa == Etapa::Pronto && agora - p.prontoMs > PRONTO_GUARDADO_MS) {
            p.etapa = Etapa::Livre;
            p.resposta = String();
        }
    }
    tentarMandar();
    if (agora - ultimaGuardaMs > GUARDA_JANELAS_MS) {
        ultimaGuardaMs = agora;
        guardarJanelas();
    }
}

bool radioPresente() { return radio.presente(); }
const char* erroRadio() { return radio.erro(); }
uint32_t uidRadio() { return radio.uid(); }

const Controlador* controlador(int i) {
    if (i < 0 || i >= MAX_CONTROLADORES || !ctrls[i].visto) return nullptr;
    return &ctrls[i];
}

uint32_t novoPedido(Origem o, const char* idMqtt, uint16_t ctrl, char metodo, const char* caminho, const char* corpo,
                    size_t nCorpo) {
    if (strlen(caminho) >= sizeof(PedidoP::caminho) || (metodo != 'G' && metodo != 'P')) return 0;
    // cópia recente de uma tela: responde na hora
    if (metodo == 'G') {
        Copia* c = acharCopia(ctrl, caminho);
        const uint32_t validade = validadeMs(caminho);
        if (c && millis() - c->ms < validade) {
            for (auto& p : pedidos)
                if (p.etapa == Etapa::Livre) {
                    p = PedidoP();
                    p.numero = proximoNumero++;
                    p.origem = o;
                    if (idMqtt) strncpy(p.idMqtt, idMqtt, sizeof(p.idMqtt) - 1);
                    p.ctrl = ctrl;
                    p.metodo = metodo;
                    terminarPedido(p, 200, c->corpo, nullptr, (millis() - c->ms) / 1000);
                    return p.numero;
                }
            return 0;
        }
        // o mesmo pedido já está na fila: junta (a página pede o estado a cada 10 s)
        if (o == Origem::Http)
            for (auto& p : pedidos)
                if ((p.etapa == Etapa::Fila || p.etapa == Etapa::Enviado) && p.origem == Origem::Http &&
                    p.ctrl == ctrl && p.metodo == 'G' && !strcmp(p.caminho, caminho))
                    return p.numero;
    }
    for (auto& p : pedidos) {
        if (p.etapa != Etapa::Livre) continue;
        p = PedidoP();
        p.etapa = Etapa::Fila;
        p.numero = proximoNumero++;
        p.origem = o;
        if (idMqtt) strncpy(p.idMqtt, idMqtt, sizeof(p.idMqtt) - 1);
        p.ctrl = ctrl;
        p.metodo = metodo;
        strncpy(p.caminho, caminho, sizeof(p.caminho) - 1);
        if (nCorpo) {
            p.corpo.reserve(nCorpo + 1);
            for (size_t i = 0; i < nCorpo; ++i) p.corpo += corpo[i];
        }
        p.criadoMs = millis();
        tentarMandar();
        return p.numero;
    }
    return 0;
}

bool respostaHttp(uint32_t numero, String& json) {
    for (auto& p : pedidos) {
        if (p.numero != numero || p.etapa == Etapa::Livre) continue;
        if (p.etapa != Etapa::Pronto) return false;
        montarEnvelope(json, nullptr, p.codigo, p.idadeSeg, p.resposta, p.erro);
        // a página pode pedir de novo (rede ruim): fica guardado até expirar
        return true;
    }
    montarEnvelope(json, nullptr, 410, 0, String(), "pedido expirou: recarregue a pagina");
    return true;
}

void estadoRadio(JsonDocument& doc) {
    JsonObject r = doc["radio"].to<JsonObject>();
    r["presente"] = radio.presente();
    r["erro"] = radio.erro();
    char u[12];
    snprintf(u, sizeof(u), "%08lX", static_cast<unsigned long>(radio.uid()));
    r["uid"] = u;
    r["perfil"] = perfilRadio(op.rede.perfil).nome;
    char rede[8];
    snprintf(rede, sizeof(rede), "%04X", op.rede.rede);
    r["rede"] = rede;
    if (radioOk) {
        const EstatisticasEnlace& e = enlace.estatisticas();
        r["quadrosEnviados"] = e.quadrosEnviados;
        r["quadrosRecebidos"] = e.quadrosRecebidos;
        r["recusadosChave"] = e.recusadosChave;
        r["recusadosRepetidos"] = e.recusadosRepetidos;
        r["reenvios"] = e.reenvios;
        r["mensagensFalhas"] = e.mensagensFalhas;
        r["ritmoMs"] = enlace.ritmoAtualMs();
    }
    int fila = 0;
    for (auto& p : pedidos)
        if (p.etapa == Etapa::Fila || p.etapa == Etapa::Enviado) ++fila;
    r["pedidosNaFila"] = fila;
    JsonArray a = doc["controladores"].to<JsonArray>();
    for (auto& c : ctrls) {
        if (!c.visto) continue;
        JsonObject o = a.add<JsonObject>();
        o["id"] = c.id;
        o["nome"] = c.sinal.nome;
        o["contatoSeg"] = c.contatoMs ? static_cast<int32_t>((millis() - c.contatoMs) / 1000) : -1;
        if (c.sinalMs) {
            char v[16];
            snprintf(v, sizeof(v), "%u.%u.%u", c.sinal.versao[0], c.sinal.versao[1], c.sinal.versao[2]);
            o["versao"] = v;
            o["fila"] = c.sinal.estadoFila < 8 ? NOMES_FILA[c.sinal.estadoFila] : "?";
            if (c.sinal.setor != 0xFF) {
                o["setor"] = c.sinal.setor;
                o["fase"] = c.sinal.fase < 5 ? NOMES_FASE[c.sinal.fase] : "?";
            }
            o["alarmes"] = c.sinal.alarmes;
        }
        o["pedidosFalhos"] = c.pedidosFalhos;
    }
}

void eventosRecentes(JsonArray a) {
    const int n = nEventos < 10 ? nEventos : 10;
    for (int k = 0; k < n; ++k) {
        const EventoGuardado& e = eventos[(nEventos - 1 - k) % 10];
        JsonObject o = a.add<JsonObject>();
        o["controlador"] = e.ctrl;
        o["epoch"] = e.epoch;
        o["json"] = e.json;
    }
}

void montarEnvelope(String& s, const char* idMqtt, int codigo, uint32_t idade, const String& corpo, const char* erro) {
    s = "{\"pronto\":true";
    if (idMqtt && idMqtt[0]) {
        JsonDocument d;
        d.set(idMqtt);
        s += ",\"id\":";
        serializeJson(d, s);
    }
    s += ",\"s\":";
    s += codigo;
    s += ",\"idade\":";
    s += idade;
    if (erro) {
        s += ",\"erro\":\"";
        s += erro;
        s += "\"";
    }
    s += ",\"corpo\":";
    s += corpo.length() ? corpo : String("null");
    s += "}";
}

// sinal em JSON para o MQTT e a página da ponte
void sinalJson(const Controlador& c, JsonDocument& o) {
    o["id"] = c.id;
    o["nome"] = c.sinal.nome;
    char v[16];
    snprintf(v, sizeof(v), "%u.%u.%u", c.sinal.versao[0], c.sinal.versao[1], c.sinal.versao[2]);
    o["versao"] = v;
    o["fila"] = c.sinal.estadoFila < 8 ? NOMES_FILA[c.sinal.estadoFila] : "?";
    if (c.sinal.setor != 0xFF) {
        o["setor"] = c.sinal.setor;
        o["fase"] = c.sinal.fase < 5 ? NOMES_FASE[c.sinal.fase] : "?";
    }
    o["restanteMin"] = c.sinal.restanteMin;
    if (c.sinal.pressaoDeciBar != 0xFF) o["pressaoBar"] = c.sinal.pressaoDeciBar / 10.0;
    JsonArray al = o["alarmes"].to<JsonArray>();
    for (int i = 1; i < 32; ++i)
        if (c.sinal.alarmes & (1u << i)) al.add(i);
    o["epoch"] = c.sinal.epoch;
    o["recebido"] = c.sinalEpoch;
    o["relogioOk"] = (c.sinal.marcas & SINAL_RELOGIO_OK) != 0;
    o["memoriaOk"] = (c.sinal.marcas & SINAL_MEMORIA_OK) != 0;
    o["emergencia"] = (c.sinal.marcas & SINAL_EMERGENCIA) != 0;
    o["modoManual"] = (c.sinal.marcas & SINAL_MODO_MANUAL) != 0;
    o["bomba"] = (c.sinal.marcas & SINAL_BOMBA) != 0;
    o["saidasOk"] = (c.sinal.marcas & SINAL_SAIDAS_OK) != 0;
    o["comandos"] = (c.sinal.marcas & SINAL_REMOTO_COMANDO) != 0;
}

}  // namespace ponte
