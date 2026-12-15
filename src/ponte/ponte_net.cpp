// Ponte: Wi-Fi (rede da casa + Wi-Fi próprio para configurar), páginas, pedidos da página local,
// MQTT com TLS para o acesso pela internet e atualização do próprio firmware.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_random.h>
#include <esp_task_wdt.h>
#include <time.h>

#include "../pagina.h"
#include "../versao.h"
#include "marca_firmware.h"
#include "pagina_ponte.h"
#include "ponte.h"
#include "raizes_tls.h"
#include "topico.h"

using namespace siir;

// Identificação deste firmware dentro do .bin (a atualização confere a placa "ponte").
extern const char MARCA_FIRMWARE[] __attribute__((used)) = SIIR_MARCA_PREFIXO SIIR_PLACA "|" SIIR_VERSAO "|";

namespace ponte {

namespace {

WebServer servidor(80);
WiFiClientSecure clienteTls;
WiFiClient clienteSimples;
PubSubClient mqtt;
char apSsid[33] = "";
char apSenha[16] = "";
String base;               // prefixo/fazenda
String erroMqtt;
uint32_t proximoMqttMs = 0;
uint32_t ultimoEstadoMqttMs = 0;
uint32_t ultimaWifiMs = 0;
bool reiniciarPendente = false;
uint32_t reiniciarEm = 0;

const char MODO_PONTE_JS[] PROGMEM = R"JS(window.SIIR_MODO='ponte';
window.SIIR_CTRL=+(location.pathname.split('/')[2]||0);
window.SIIR_TRANSPORTE=async function(m,u,o){
 const r=await fetch('/ponte/pedido',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({c:SIIR_CTRL,m:m==='GET'?'G':'P',p:u,corpo:o===undefined?null:o})});
 let j=await r.json();const t0=Date.now();
 while(!j.pronto){if(Date.now()-t0>240000)throw new Error('tempo');await new Promise(f=>setTimeout(f,800));
  j=await(await fetch('/ponte/resposta?n='+j.n,{cache:'no-store'})).json()}
 if(window.SIIR_IDADE)window.SIIR_IDADE(j.idade);
 if(j.corpo==null)throw new Error(j.erro||('erro '+j.s));
 return j.corpo};
)JS";

void senhaDeFabrica(char* out, size_t n) {
    Preferences f;
    f.begin("fabrica", false);
    String s = f.getString("senha", "");
    if (s.length() < 8) {
        static const char ALFABETO[] = "abcdefghjkmnpqrstuvwxyz23456789";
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

void enviarJson(JsonDocument& doc, int codigo = 200) {
    String s;
    serializeJson(doc, s);
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send(codigo, "application/json; charset=utf-8", s);
}

void resultado(bool ok, const char* msg) {
    JsonDocument d;
    d["ok"] = ok;
    if (msg) d["mensagem"] = msg;
    enviarJson(d, ok ? 200 : 400);
}

bool lerCorpo(JsonDocument& doc) { return servidor.hasArg("plain") && !deserializeJson(doc, servidor.arg("plain")); }

// ------------------------------------------------------------------ páginas e API da ponte

void paginaPonte() {
    servidor.sendHeader("Cache-Control", "no-store");
    servidor.send_P(200, "text/html; charset=utf-8", PAGINA_PONTE);
}

void apiEstado() {
    JsonDocument doc;
    doc["versao"] = SIIR_VERSAO;
    doc["nome"] = op.nome;
    JsonObject w = doc["wifi"].to<JsonObject>();
    w["conectado"] = WiFi.status() == WL_CONNECTED;
    w["ssid"] = op.wifiSsid;
    w["ip"] = WiFi.localIP().toString();
    w["rssi"] = WiFi.RSSI();
    w["ap"] = apSsid;
    JsonObject m = doc["mqtt"].to<JsonObject>();
    m["host"] = op.mqttHost;
    m["conectado"] = mqtt.connected();
    m["erro"] = erroMqtt;
    m["base"] = base;
    estadoRadio(doc);
    eventosRecentes(doc["eventos"].to<JsonArray>());
    enviarJson(doc);
}

void apiConfigLer() {
    JsonDocument doc;
    doc["nome"] = op.nome;
    doc["wifiSsid"] = op.wifiSsid;
    doc["mqttHost"] = op.mqttHost;
    doc["mqttPorta"] = op.mqttPorta;
    doc["mqttUsuario"] = op.mqttUsuario;
    doc["fazenda"] = op.fazenda;
    doc["perfil"] = op.rede.perfil;
    enviarJson(doc);  // senhas nunca saem da ponte
}

void copiar(JsonDocument& d, const char* chave, char* destino, size_t n, bool vazioMantem) {
    if (!d[chave].is<const char*>()) return;
    const char* v = d[chave];
    if (vazioMantem && !v[0]) return;
    strncpy(destino, v, n - 1);
    destino[n - 1] = '\0';
}

void conectarWifi() {
    WiFi.disconnect(false, false);
    if (op.wifiSsid[0]) WiFi.begin(op.wifiSsid, op.wifiSenha);
}

void apiConfigSalvar() {
    JsonDocument d;
    if (!lerCorpo(d)) return resultado(false, "JSON invalido");
    const String ssidAntes = op.wifiSsid, senhaAntes = op.wifiSenha;
    copiar(d, "nome", op.nome, sizeof(op.nome), false);
    copiar(d, "wifiSsid", op.wifiSsid, sizeof(op.wifiSsid), false);
    copiar(d, "wifiSenha", op.wifiSenha, sizeof(op.wifiSenha), true);
    copiar(d, "mqttHost", op.mqttHost, sizeof(op.mqttHost), false);
    copiar(d, "mqttUsuario", op.mqttUsuario, sizeof(op.mqttUsuario), false);
    copiar(d, "mqttSenha", op.mqttSenha, sizeof(op.mqttSenha), true);
    if (d["fazenda"].is<const char*>()) {
        char nome[sizeof(op.fazenda)];
        siir::normalizarNomeTopico(d["fazenda"], nome, sizeof(nome));
        if (nome[0]) memcpy(op.fazenda, nome, sizeof(nome));
    }
    if (d["mqttPorta"].is<int>()) op.mqttPorta = d["mqttPorta"];
    salvarOpcoes();
    base = String(op.prefixo) + "/" + op.fazenda;
    if (ssidAntes != op.wifiSsid || senhaAntes != op.wifiSenha) conectarWifi();
    mqtt.disconnect();
    proximoMqttMs = millis();
    resultado(true, "Gravado");
}

void apiRede() {
    char codigo[siir::lora::TAM_CODIGO_REDE];
    siir::lora::gerarCodigoRede(op.rede, codigo, sizeof(codigo));
    JsonDocument doc;
    doc["codigo"] = codigo;
    enviarJson(doc);
}

void apiRedeNova() {
    JsonDocument d;
    lerCorpo(d);
    novaRede(d["perfil"] | op.rede.perfil);
    resultado(true, "Rede nova criada: passe o codigo novo para cada controlador");
}

void apiPedido() {
    JsonDocument d;
    if (!lerCorpo(d)) return resultado(false, "JSON invalido");
    const char* m = d["m"] | "G";
    const char* caminho = d["p"] | "";
    String corpo;
    if (!d["corpo"].isNull()) serializeJson(d["corpo"], corpo);
    const uint32_t n = novoPedido(Origem::Http, nullptr, d["c"] | 0, m[0], caminho, corpo.c_str(), corpo.length());
    if (!n) {
        servidor.send(503, "application/json", "{\"pronto\":true,\"s\":503,\"erro\":\"fila de pedidos cheia\",\"corpo\":null}");
        return;
    }
    String env;
    if (respostaHttp(n, env)) {
        servidor.send(200, "application/json; charset=utf-8", env);
        return;
    }
    servidor.send(200, "application/json", String("{\"pronto\":false,\"n\":") + n + "}");
}

void apiResposta() {
    const uint32_t n = static_cast<uint32_t>(servidor.arg("n").toInt());
    String env;
    if (respostaHttp(n, env)) servidor.send(200, "application/json; charset=utf-8", env);
    else servidor.send(200, "application/json", String("{\"pronto\":false,\"n\":") + n + "}");
}

void apiReiniciar() {
    reiniciarPendente = true;
    reiniciarEm = millis() + 1000;
    resultado(true, "Reiniciando");
}

// ------------------------------------------------------------------ firmware da ponte

LeitorMarca leitorEnvio;
String erroEnvio;
bool envioGravado = false;

void recusar(const String& motivo) {
    if (!erroEnvio.length()) erroEnvio = motivo;
    if (Update.isRunning()) Update.abort();
}

void atualizacaoDados() {
    esp_task_wdt_reset();
    HTTPUpload& up = servidor.upload();
    if (up.status == UPLOAD_FILE_START) {
        erroEnvio = "";
        envioGravado = false;
        leitorEnvio.reiniciar();
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) recusar("sem espaco");
    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (!Update.isRunning()) return;
        if (!leitorEnvio.achou() && leitorEnvio.alimentar(up.buf, up.currentSize) &&
            strcmp(leitorEnvio.placa(), SIIR_PLACA) != 0)
            return recusar(String("o arquivo e da placa \"") + leitorEnvio.placa() + "\"");
        if (Update.write(up.buf, up.currentSize) != up.currentSize) recusar("erro ao gravar");
    } else if (up.status == UPLOAD_FILE_END) {
        if (!Update.isRunning()) return;
        if (!leitorEnvio.achou()) return recusar("o arquivo nao e firmware do SIIR");
        if (Update.end(true)) envioGravado = true;
        else recusar("arquivo incompleto ou com defeito");
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        recusar("envio interrompido");
    }
}

void atualizacaoFim() {
    servidor.sendHeader("Connection", "close");
    if (envioGravado) {
        servidor.send(200, "text/plain; charset=utf-8", String("Versao ") + leitorEnvio.versao() + " gravada. Reiniciando...");
        reiniciarPendente = true;
        reiniciarEm = millis() + 1500;
    } else {
        servidor.send(400, "text/plain; charset=utf-8", String("Atualizacao recusada: ") + erroEnvio);
    }
}

void naoEncontrado() {
    const String u = servidor.uri();
    if (u.startsWith("/c/")) {  // tela de um controlador (a mesma página do controlador)
        servidor.sendHeader("Cache-Control", "no-store");
        servidor.send_P(200, "text/html; charset=utf-8", PAGINA_HTML);
        return;
    }
    servidor.sendHeader("Location", "/", true);
    servidor.send(302, "text/plain", "");
}

// ------------------------------------------------------------------ MQTT

void aoReceberMqtt(char* topico, uint8_t* dados, unsigned int n) {
    // <base>/c/<id>/pedido  {"id":"...","m":"GET","p":"/api/estado","corpo":{...}}
    const String t(topico);
    const String prefixo = base + "/c/";
    if (!t.startsWith(prefixo) || !t.endsWith("/pedido")) return;
    const int ctrl = t.substring(prefixo.length(), t.length() - 7).toInt();
    JsonDocument d;
    if (deserializeJson(d, dados, n)) return;
    const char* id = d["id"] | "";
    const char* m = d["m"] | "GET";
    const char* caminho = d["p"] | "";
    String corpo;
    if (!d["corpo"].isNull()) serializeJson(d["corpo"], corpo);
    if (!id[0] || ctrl <= 0) return;
    if (!novoPedido(Origem::Mqtt, id, static_cast<uint16_t>(ctrl), m[0] == 'P' ? 'P' : 'G', caminho, corpo.c_str(),
                    corpo.length())) {
        String env;
        montarEnvelope(env, id, 503, 0, String(), "fila de pedidos cheia na ponte");
        publicarResposta(id, static_cast<uint16_t>(ctrl), env);
    }
}

void publicar(const String& topico, const String& msg, bool retido) {
    if (!mqtt.connected()) return;
    mqtt.beginPublish(topico.c_str(), msg.length(), retido);
    mqtt.write(reinterpret_cast<const uint8_t*>(msg.c_str()), msg.length());
    mqtt.endPublish();
}

void publicarEstadoPonte() {
    JsonDocument d;
    d["online"] = true;
    d["versao"] = SIIR_VERSAO;
    d["nome"] = op.nome;
    d["hora"] = horaInternet();
    JsonArray a = d["controladores"].to<JsonArray>();
    for (int i = 0; i < MAX_CONTROLADORES; ++i)
        if (const Controlador* c = controlador(i)) a.add(c->id);
    String s;
    serializeJson(d, s);
    publicar(base + "/ponte", s, true);
    ultimoEstadoMqttMs = millis();
}

void conectarMqtt() {
    if (!op.mqttHost[0] || WiFi.status() != WL_CONNECTED) return;
    if (!horaInternet()) {
        erroMqtt = "aguardando a hora da internet";
        return;
    }
    const bool tls = op.mqttPorta != 1883;
    if (tls) {
        clienteTls.setCACert(RAIZES_TLS);
        clienteTls.setHandshakeTimeout(12);
        mqtt.setClient(clienteTls);
    } else {
        mqtt.setClient(clienteSimples);
    }
    mqtt.setServer(op.mqttHost, op.mqttPorta);
    mqtt.setBufferSize(16384);
    mqtt.setKeepAlive(60);
    mqtt.setSocketTimeout(12);
    mqtt.setCallback(aoReceberMqtt);
    esp_task_wdt_reset();
    const String id = String("siir-ponte-") + op.fazenda;
    const String lwt = base + "/ponte";
    if (mqtt.connect(id.c_str(), op.mqttUsuario, op.mqttSenha, lwt.c_str(), 1, true, "{\"online\":false}")) {
        erroMqtt = "";
        mqtt.subscribe((base + "/c/+/pedido").c_str(), 1);
        publicarEstadoPonte();
        for (int i = 0; i < MAX_CONTROLADORES; ++i)
            if (const Controlador* c = controlador(i))
                if (c->sinalMs) publicarSinal(*c);
    } else {
        erroMqtt = String("falha ao conectar (codigo ") + mqtt.state() + ")";
    }
    esp_task_wdt_reset();
}

}  // namespace

// ------------------------------------------------------------------ interface

bool wifiConectado() { return WiFi.status() == WL_CONNECTED; }
bool mqttConectado() { return mqtt.connected(); }

uint32_t horaInternet() {
    const time_t t = time(nullptr);
    return t > 1700000000 ? static_cast<uint32_t>(t) : 0;
}

void publicarSinal(const Controlador& c) {
    JsonDocument d;
    sinalJson(c, d);
    String s;
    serializeJson(d, s);
    publicar(base + "/c/" + c.id + "/sinal", s, true);
}

void publicarEvento(uint16_t ctrl, const char* json, size_t n) {
    String s = String("{\"controlador\":") + ctrl + ",\"recebido\":" + horaInternet() + ",\"evento\":";
    s.concat(json, n);
    s += "}";
    publicar(base + "/c/" + ctrl + "/evento", s, false);
}

void publicarResposta(const char* idMqtt, uint16_t ctrl, const String& envelope) {
    (void)idMqtt;
    publicar(base + "/c/" + ctrl + "/resposta", envelope, false);
}

void iniciarRede() {
    base = String(op.prefixo) + "/" + op.fazenda;
    WiFi.mode(WIFI_AP_STA);
    WiFi.setHostname("siir-ponte");
    uint8_t mac[6];
    WiFi.macAddress(mac);
    snprintf(apSsid, sizeof(apSsid), "SIIR-Ponte-%02X%02X", mac[4], mac[5]);
    senhaDeFabrica(apSenha, sizeof(apSenha));
    WiFi.softAP(apSsid, apSenha);
    conectarWifi();
    configTime(0, 0, "pool.ntp.org", "time.google.com");
    MDNS.begin("siir-ponte");
    MDNS.addService("http", "tcp", 80);

    servidor.on("/", HTTP_GET, paginaPonte);
    servidor.on("/modo.js", HTTP_GET, [] { servidor.send_P(200, "application/javascript", MODO_PONTE_JS); });
    servidor.on("/ponte/estado", HTTP_GET, apiEstado);
    servidor.on("/ponte/config", HTTP_GET, apiConfigLer);
    servidor.on("/ponte/config", HTTP_POST, apiConfigSalvar);
    servidor.on("/ponte/rede", HTTP_GET, apiRede);
    servidor.on("/ponte/rede/nova", HTTP_POST, apiRedeNova);
    servidor.on("/ponte/pedido", HTTP_POST, apiPedido);
    servidor.on("/ponte/resposta", HTTP_GET, apiResposta);
    servidor.on("/ponte/reiniciar", HTTP_POST, apiReiniciar);
    servidor.on("/update", HTTP_POST, atualizacaoFim, atualizacaoDados);
    servidor.onNotFound(naoEncontrado);
    servidor.begin();
    Serial.printf("Ponte: Wi-Fi proprio %s (senha %s) -> http://192.168.4.1\n", apSsid, apSenha);
}

void atenderRede() {
    servidor.handleClient();
    const uint32_t agora = millis();
    // Wi-Fi da casa caiu: tenta de novo a cada minuto (o Wi-Fi próprio continua no ar)
    if (op.wifiSsid[0] && WiFi.status() != WL_CONNECTED && agora - ultimaWifiMs > 60000) {
        ultimaWifiMs = agora;
        conectarWifi();
    }
    if (mqtt.connected()) {
        mqtt.loop();
        if (agora - ultimoEstadoMqttMs > 300000) publicarEstadoPonte();
    } else if (static_cast<int32_t>(agora - proximoMqttMs) >= 0) {
        proximoMqttMs = agora + 15000;
        conectarMqtt();
    }
    if (reiniciarPendente && static_cast<int32_t>(agora - reiniciarEm) >= 0) {
        mqtt.disconnect();
        delay(100);
        ESP.restart();
    }
}

}  // namespace ponte
