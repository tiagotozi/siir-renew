// Hardware real: saídas pelos expansores I2C, pressão e corrente pelo ADC,
// clima pelo RS485 e DS18B20, pluviômetro por interrupção.
//
// Segurança das saídas:
// - a cada segundo os expansores são reconfigurados por inteiro (direção e valor): um
//   MCP23017 que reiniciou por ruído volta sozinho;
// - uma tarefa separada dá pulsos no watchdog de hardware (TPS3823) só enquanto o loop
//   está vivo e as saídas respondem. Sem pulsos, o watchdog segura o reset das placas de
//   relés e todas as saídas desligam, mesmo com o ESP32 travado ou o I2C em curto;
// - expansor necessário sem resposta por 10 s = saidasOk falso (o controlador suspende).
#pragma once

#include <stdint.h>

#include "config.h"
#include "hal.h"
#include "modbus.h"

class HardwareEsp32 : public siir::Hardware {
public:
    explicit HardwareEsp32(const siir::Config& cfg) : cfg_(cfg) {}

    void iniciar();
    // Coloca todas as saídas em repouso (chamar o quanto antes no boot).
    void saidasEmRepouso();
    // Chamar a cada volta do loop: prova de vida para o watchdog de hardware.
    static void batimento();

    void escreverSaidas(siir::Saidas s) override;
    siir::LeituraEntradas lerEntradas() override;
    siir::LeituraClima lerClima() override;
    uint32_t lerPulsosChuva() override;

    // Diagnóstico para a tela.
    int expansoresPresentes() const { return expansoresOk_; }
    int expansoresNecessarios() const { return expansoresNecessarios_; }
    bool saidasOk() const { return saidasOk_; }
    bool sensorClimaRespondeu() const { return climaRespondeu_; }
    double tensaoPressaoV() const { return ultimaTensaoPressao_; }
    double tensaoCorrenteRmsV() const { return ultimaTensaoCorrente_; }
    uint32_t recuperacoesI2c() const { return recuperacoes_; }

private:
    static const int MAX_EXP = 4;
    bool configurarExpansor(int i, uint16_t valor);
    bool expansorNecessario(int i) const;
    void recuperarBarramento();
    double medirCorrenteRms(bool& ok);

    const siir::Config& cfg_;
    ModbusRtu modbus_;
    siir::Saidas ultimas_ = ~0ULL;   // força a primeira escrita
    uint32_t ultimaEscritaMs_ = 0;
    uint32_t okDesdeMs_[MAX_EXP] = {0, 0, 0, 0};
    uint8_t falhas_[MAX_EXP] = {0, 0, 0, 0};
    int expansoresOk_ = 0;
    int expansoresNecessarios_ = 0;
    bool saidasOk_ = true;
    uint32_t ultimaRecuperacaoMs_ = 0;
    uint32_t recuperacoes_ = 0;
    bool climaRespondeu_ = false;
    bool ds18Pedido_ = false;
    double ultimaTensaoPressao_ = 0.0;
    double ultimaTensaoCorrente_ = 0.0;
    uint32_t ultimaCorrenteMs_ = 0;
    double ultimaCorrenteA_ = 0.0;
    bool ultimaCorrenteOk_ = false;
};
