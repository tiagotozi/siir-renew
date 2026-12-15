// Módulo LoRaMESH da Radioenge na serial de comandos (9600 bps), para o controlador e a ponte.
//
// - configura sozinho o módulo na partida: ID na malha, senha da rede (também escolhe o canal),
//   perfil de rádio e classe C nos controladores (sempre ouvindo; repassa para os vizinhos);
// - entrega ao enlace os comandos de aplicação do SIIR e manda os do enlace;
// - confere de tempos em tempos se o módulo responde e, se não, corta a alimentação dele e
//   configura de novo (o módulo não tem pino de reset).
#pragma once

#include <Arduino.h>

#include "enlace.h"
#include "mesh.h"

class RadioMesh : public siir::lora::Radio {
public:
    // pinoLiga: saída que liga a alimentação do módulo (-1 se ele fica sempre ligado).
    void iniciar(HardwareSerial& serial, int pinoRx, int pinoTx, int pinoLiga);
    // Leva alguns segundos (bloqueia, chamando `alimentar` para os watchdogs).
    bool configurar(uint16_t id, uint32_t senha, uint8_t perfil, bool mestre, void (*alimentar)());
    // Lê a serial: comandos de aplicação vão para o enlace; respostas do módulo, para a saúde.
    void atender(siir::lora::Enlace& enlace);
    bool enviar(uint16_t destino, const uint8_t* dados, size_t n) override;

    bool presente() const { return presente_; }
    uint32_t uid() const { return uid_; }
    uint16_t idModulo() const { return idModulo_; }
    const char* erro() const { return erro_; }
    uint32_t quadrosMandados() const { return mandados_; }
    uint32_t quadrosRecebidos() const { return recebidos_; }
    uint32_t religamentos() const { return religamentos_; }
    // Precisa reconfigurar (o módulo parou de responder às consultas de saúde).
    bool precisaReconfigurar() const { return reconfigurar_; }
    void desligar();

private:
    bool comando(uint16_t id, uint8_t cmd, const uint8_t* dados, size_t n, siir::lora::QuadroMesh& resp,
                 uint32_t esperaMs, void (*alimentar)());
    bool leituraLocal(void (*alimentar)());
    void escrever(const uint8_t* q, size_t n);

    HardwareSerial* serial_ = nullptr;
    int pinoRx_ = -1, pinoTx_ = -1, pinoLiga_ = -1;
    siir::lora::LeitorMesh leitor_{12};
    bool presente_ = false;
    bool reconfigurar_ = false;
    uint32_t uid_ = 0;
    uint16_t idModulo_ = 0xFFFF;
    uint16_t senha16_ = 0;
    const char* erro_ = "nao iniciado";
    uint32_t mandados_ = 0, recebidos_ = 0, religamentos_ = 0;
    uint32_t ultimaSaudeMs_ = 0, ultimaRespostaMs_ = 0;
    uint8_t saudesSemResposta_ = 0;
};
