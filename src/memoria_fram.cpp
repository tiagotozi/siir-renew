#include "memoria_fram.h"

#include <Arduino.h>
#include <Wire.h>

#include "placa.h"

namespace {
const uint32_t BLOCO = 64;  // cabe no buffer de 128 bytes do Wire do ESP32
}

bool MemoriaFram::iniciar() {
    Wire.beginTransmission(ENDERECO_FRAM);
    presente_ = Wire.endTransmission() == 0;
    return presente_;
}

uint32_t MemoriaFram::tamanho() const { return presente_ ? TAMANHO_FRAM : 0; }

bool MemoriaFram::ler(uint32_t endereco, void* dados, uint32_t n) {
    if (!presente_ || endereco + n > TAMANHO_FRAM) return false;
    uint8_t* p = static_cast<uint8_t*>(dados);
    while (n > 0) {
        const uint32_t k = n > BLOCO ? BLOCO : n;
        Wire.beginTransmission(ENDERECO_FRAM);
        Wire.write(static_cast<uint8_t>(endereco >> 8));
        Wire.write(static_cast<uint8_t>(endereco & 0xFF));
        if (Wire.endTransmission(false) != 0) return false;
        if (Wire.requestFrom(static_cast<uint16_t>(ENDERECO_FRAM), static_cast<size_t>(k), true) != k)
            return false;
        for (uint32_t i = 0; i < k; ++i) p[i] = Wire.read();
        p += k;
        endereco += k;
        n -= k;
    }
    return true;
}

bool MemoriaFram::escrever(uint32_t endereco, const void* dados, uint32_t n) {
    if (!presente_ || endereco + n > TAMANHO_FRAM) return false;
    const uint8_t* p = static_cast<const uint8_t*>(dados);
    while (n > 0) {
        const uint32_t k = n > BLOCO ? BLOCO : n;
        Wire.beginTransmission(ENDERECO_FRAM);
        Wire.write(static_cast<uint8_t>(endereco >> 8));
        Wire.write(static_cast<uint8_t>(endereco & 0xFF));
        Wire.write(p, k);
        if (Wire.endTransmission() != 0) return false;
        p += k;
        endereco += k;
        n -= k;
    }
    return true;
}
