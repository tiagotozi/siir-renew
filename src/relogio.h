// Relógio: DS3231 com bateria + contagem por millis() entre as leituras.
// O DS3231 guarda a hora LOCAL do produtor (sem fuso).
#pragma once

#include <stdint.h>

class Relogio {
public:
    void iniciar();
    // Hora local em segundos (epoch local).
    uint32_t agora();
    // false se o DS3231 perdeu a hora (bateria) ou não respondeu e ninguém acertou.
    bool valido() const { return valido_; }
    bool rtcPresente() const { return rtcPresente_; }
    void acertar(uint32_t epochLocal);

private:
    bool lerRtc(uint32_t& epoch, bool& parou);
    bool escreverRtc(uint32_t epoch);

    bool rtcPresente_ = false;
    bool valido_ = false;
    uint32_t base_ = 0;
    uint32_t baseMillis_ = 0;
    uint32_t ultimaSincronia_ = 0;
};
