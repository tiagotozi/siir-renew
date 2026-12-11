#include "relogio.h"

#include <Arduino.h>
#include <Wire.h>

#include "datas.h"
#include "placa.h"

namespace {
uint8_t paraBcd(int v) { return static_cast<uint8_t>(((v / 10) << 4) | (v % 10)); }
int deBcd(uint8_t v) { return ((v >> 4) * 10) + (v & 0x0F); }
const uint32_t RESSINCRONIA_MS = 10UL * 60UL * 1000UL;
}  // namespace

bool Relogio::lerRtc(uint32_t& epoch, bool& parou) {
    Wire.beginTransmission(ENDERECO_DS3231);
    Wire.write(0x00);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(static_cast<uint16_t>(ENDERECO_DS3231), static_cast<size_t>(7), true) != 7)
        return false;
    uint8_t r[7];
    for (int i = 0; i < 7; ++i) r[i] = Wire.read();

    Wire.beginTransmission(ENDERECO_DS3231);
    Wire.write(0x0F);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(static_cast<uint16_t>(ENDERECO_DS3231), static_cast<size_t>(1), true) != 1)
        return false;
    const uint8_t status = Wire.read();
    parou = (status & 0x80) != 0;  // OSF: o oscilador parou, a hora não vale

    siir::DataHora d;
    d.segundo = deBcd(r[0] & 0x7F);
    d.minuto = deBcd(r[1] & 0x7F);
    d.hora = deBcd(r[2] & 0x3F);
    d.dia = deBcd(r[4] & 0x3F);
    d.mes = deBcd(r[5] & 0x1F);
    d.ano = 2000 + deBcd(r[6]);
    if (d.mes < 1 || d.mes > 12 || d.dia < 1 || d.dia > 31 || d.hora > 23 || d.minuto > 59) return false;
    epoch = siir::paraEpoch(d);
    return true;
}

bool Relogio::escreverRtc(uint32_t epoch) {
    const siir::DataHora d = siir::deEpoch(epoch);
    Wire.beginTransmission(ENDERECO_DS3231);
    Wire.write(0x00);
    Wire.write(paraBcd(d.segundo));
    Wire.write(paraBcd(d.minuto));
    Wire.write(paraBcd(d.hora));  // modo 24 h
    Wire.write(1);                // dia da semana (não usado)
    Wire.write(paraBcd(d.dia));
    Wire.write(paraBcd(d.mes));
    Wire.write(paraBcd(d.ano - 2000));
    if (Wire.endTransmission() != 0) return false;
    // Limpa o OSF.
    Wire.beginTransmission(ENDERECO_DS3231);
    Wire.write(0x0F);
    Wire.write(0x00);
    return Wire.endTransmission() == 0;
}

void Relogio::iniciar() {
    uint32_t e = 0;
    bool parou = true;
    rtcPresente_ = lerRtc(e, parou);
    valido_ = rtcPresente_ && !parou && e >= siir::EPOCH_MINIMO_VALIDO;
    base_ = rtcPresente_ ? e : 0;
    baseMillis_ = millis();
    ultimaSincronia_ = baseMillis_;
}

uint32_t Relogio::agora() {
    const uint32_t ms = millis();
    if (rtcPresente_ && ms - ultimaSincronia_ >= RESSINCRONIA_MS) {
        ultimaSincronia_ = ms;
        uint32_t e;
        bool parou;
        if (lerRtc(e, parou) && !parou && e >= siir::EPOCH_MINIMO_VALIDO) {
            base_ = e;
            baseMillis_ = ms;
            valido_ = true;
        }
    }
    // Sem RTC, rebaseia uma vez por dia para o millis() nunca dar a volta (49 dias).
    const uint32_t decorrido = ms - baseMillis_;
    if (decorrido >= 86400000UL) {
        base_ += decorrido / 1000UL;
        baseMillis_ += (decorrido / 1000UL) * 1000UL;
    }
    return base_ + (ms - baseMillis_) / 1000UL;
}

void Relogio::acertar(uint32_t epochLocal) {
    base_ = epochLocal;
    baseMillis_ = millis();
    ultimaSincronia_ = baseMillis_;
    valido_ = epochLocal >= siir::EPOCH_MINIMO_VALIDO;
    rtcPresente_ = escreverRtc(epochLocal);
}
