// Hardware real: saídas pelos expansores I2C, pressão e corrente pelo ADC,
// clima pelo RS485 e DS18B20, pluviômetro por interrupção.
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

    void escreverSaidas(siir::Saidas s) override;
    siir::LeituraEntradas lerEntradas() override;
    siir::LeituraClima lerClima() override;
    uint32_t lerPulsosChuva() override;

    // Diagnóstico para a tela.
    int expansoresPresentes() const { return expansoresOk_; }
    bool sensorClimaRespondeu() const { return climaRespondeu_; }
    double tensaoPressaoV() const { return ultimaTensaoPressao_; }
    double tensaoCorrenteRmsV() const { return ultimaTensaoCorrente_; }

private:
    bool escreverExpansor(int i, uint16_t valor);
    double medirCorrenteRms(bool& ok);

    const siir::Config& cfg_;
    ModbusRtu modbus_;
    siir::Saidas ultimas_ = ~0ULL;   // força a primeira escrita
    uint32_t ultimaEscritaMs_ = 0;
    int expansoresOk_ = 0;
    bool climaRespondeu_ = false;
    bool ds18Pedido_ = false;
    double ultimaTensaoPressao_ = 0.0;
    double ultimaTensaoCorrente_ = 0.0;
    uint32_t ultimaCorrenteMs_ = 0;
    double ultimaCorrenteA_ = 0.0;
    bool ultimaCorrenteOk_ = false;
};
