// FRAM I2C (MB85RC256V, 32 KB): não se desgasta com gravações frequentes.
#pragma once

#include "hal.h"

class MemoriaFram : public siir::Memoria {
public:
    bool iniciar();
    bool presente() const { return presente_; }
    uint32_t tamanho() const override;
    bool ler(uint32_t endereco, void* dados, uint32_t n) override;
    bool escrever(uint32_t endereco, const void* dados, uint32_t n) override;

private:
    bool presente_ = false;
};
