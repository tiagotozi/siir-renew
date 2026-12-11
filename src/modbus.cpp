#include "modbus.h"

void ModbusRtu::iniciar(HardwareSerial& serial, uint32_t baud, int rx, int tx, int pinoDe) {
    serial_ = &serial;
    pinoDe_ = pinoDe;
    pinMode(pinoDe_, OUTPUT);
    digitalWrite(pinoDe_, LOW);  // recebendo
    serial_->begin(baud, SERIAL_8N1, rx, tx);
}

uint16_t ModbusRtu::crc16(const uint8_t* d, int n) {
    uint16_t crc = 0xFFFF;
    for (int i = 0; i < n; ++i) {
        crc ^= d[i];
        for (int k = 0; k < 8; ++k) crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
    }
    return crc;
}

bool ModbusRtu::lerRegistros(uint8_t endereco, uint8_t funcao, uint16_t registro, uint16_t n,
                             uint16_t* saida) {
    if (!serial_ || n == 0 || n > 16) return false;
    uint8_t q[8] = {endereco, funcao, static_cast<uint8_t>(registro >> 8),
                    static_cast<uint8_t>(registro & 0xFF), static_cast<uint8_t>(n >> 8),
                    static_cast<uint8_t>(n & 0xFF), 0, 0};
    const uint16_t c = crc16(q, 6);
    q[6] = static_cast<uint8_t>(c & 0xFF);
    q[7] = static_cast<uint8_t>(c >> 8);

    while (serial_->available()) serial_->read();
    digitalWrite(pinoDe_, HIGH);
    serial_->write(q, sizeof(q));
    serial_->flush();  // espera o último bit sair antes de voltar a receber
    digitalWrite(pinoDe_, LOW);

    const int esperado = 5 + 2 * n;
    uint8_t r[5 + 2 * 16];
    int lidos = 0;
    const uint32_t inicio = millis();
    while (lidos < esperado && millis() - inicio < 300) {
        if (serial_->available()) {
            r[lidos++] = static_cast<uint8_t>(serial_->read());
        } else {
            delay(1);
        }
    }
    if (lidos < esperado) return false;
    if (r[0] != endereco || r[1] != funcao || r[2] != 2 * n) return false;
    const uint16_t crc = static_cast<uint16_t>(r[esperado - 2] | (r[esperado - 1] << 8));
    if (crc != crc16(r, esperado - 2)) return false;
    for (int i = 0; i < n; ++i) saida[i] = static_cast<uint16_t>((r[3 + 2 * i] << 8) | r[4 + 2 * i]);
    return true;
}
