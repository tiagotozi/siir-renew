// Ponte LoRa -> internet: fica na casa, no Wi-Fi da propriedade, com um módulo LoRaMESH
// mestre (ID 0). Recebe o resumo dos controladores, guarda cópias das telas e leva os pedidos
// da página (rede local ou internet) até eles pelo rádio.
//
// Roda numa ESP32 DevKit com o módulo ligado por 4 fios, ou numa placa CPU do próprio
// controlador sem as placas de relés (mesmos pinos do rádio). Firmware: pio run -e ponte.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "codigo_rede.h"
#include "sinal.h"

namespace ponte {

static const int MAX_CONTROLADORES = 16;

struct Opcoes {
    char nome[33] = "";
    char wifiSsid[33] = "";
    char wifiSenha[65] = "";
    char mqttHost[65] = "";
    uint16_t mqttPorta = 8883;
    char mqttUsuario[65] = "";
    char mqttSenha[65] = "";
    char prefixo[33] = "siir";
    char fazenda[33] = "";
    bool temRede = false;
    siir::lora::DadosRede rede;
};
extern Opcoes op;

struct Controlador {
    uint16_t id = 0;
    bool visto = false;
    siir::lora::Sinal sinal;
    uint32_t sinalMs = 0;      // millis() do último sinal
    uint32_t sinalEpoch = 0;   // hora da internet quando chegou (0 se ainda sem hora)
    uint32_t contatoMs = 0;    // último quadro qualquer
    uint32_t pedidosFalhos = 0;
};

// ---- opções (memória não volátil)
void carregarOpcoes();
void salvarOpcoes();
void novaRede(uint8_t perfil);  // chave e senha novas: todos os controladores pareiam de novo

// ---- rádio, pedidos e cópias (ponte_radio.cpp)
void iniciarRadio(void (*alimentar)());
void atenderRadio();
bool radioPresente();
const char* erroRadio();
uint32_t uidRadio();
const Controlador* controlador(int i);  // 0..MAX_CONTROLADORES-1 (nullptr se vazio)
void estadoRadio(JsonDocument& doc);
void sinalJson(const Controlador& c, JsonDocument& o);
void eventosRecentes(JsonArray a);

enum class Origem : uint8_t { Http, Mqtt };
// Pedido de API para um controlador. Devolve o número do pedido (0 se a fila está cheia).
uint32_t novoPedido(Origem o, const char* idMqtt, uint16_t ctrl, char metodo, const char* caminho, const char* corpo,
                    size_t nCorpo);
// Resposta de um pedido HTTP: false enquanto não chegou. `json` recebe o envelope completo.
bool respostaHttp(uint32_t numero, String& json);

// ---- internet (ponte_net.cpp)
void iniciarRede();
void atenderRede();
bool mqttConectado();
bool wifiConectado();
uint32_t horaInternet();  // epoch UTC, 0 se ainda sem hora
void publicarSinal(const Controlador& c);
void publicarEvento(uint16_t ctrl, const char* json, size_t n);
void publicarResposta(const char* idMqtt, uint16_t ctrl, const String& envelope);

// Monta o envelope {"pronto":true,"s":200,"idade":3,"corpo":<json>} (usado na web e no MQTT).
void montarEnvelope(String& saida, const char* idMqtt, int codigo, uint32_t idadeSeg, const String& corpo,
                    const char* erro);

}  // namespace ponte
