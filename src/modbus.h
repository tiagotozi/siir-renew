// Mestre Modbus RTU mínimo, para o sensor de temperatura e UR no RS485.
#pragma once

#include <Arduino.h>
#include <stdint.h>

class ModbusRtu {
public:
    void iniciar(HardwareSerial& serial, uint32_t baud, int rx, int tx, int pinoDe);
    // Lê "n" registradores (função 3 ou 4). Retorna false em timeout ou CRC errado.
    bool lerRegistros(uint8_t endereco, uint8_t funcao, uint16_t registro, uint16_t n, uint16_t* saida);

private:
    static uint16_t crc16(const uint8_t* d, int n);
    HardwareSerial* serial_ = nullptr;
    int pinoDe_ = -1;
};
