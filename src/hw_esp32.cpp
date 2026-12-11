#include "hw_esp32.h"

#include <Arduino.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include <Wire.h>
#include <math.h>

#include "placa.h"

using namespace siir;

namespace {

OneWire umFio(PINO_DS18B20);
DallasTemperature ds18(&umFio);

volatile uint32_t pulsosChuva = 0;
volatile uint32_t ultimoPulsoMs = 0;
portMUX_TYPE muxChuva = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR isrPluviometro() {
    const uint32_t agora = millis();
    portENTER_CRITICAL_ISR(&muxChuva);
    if (agora - ultimoPulsoMs >= PLUVIOMETRO_DEBOUNCE_MS) {
        ++pulsosChuva;
        ultimoPulsoMs = agora;
    }
    portEXIT_CRITICAL_ISR(&muxChuva);
}

#if DRIVER_SAIDAS == SAIDAS_MCP23017
const int SAIDAS_POR_EXPANSOR = 16;
#else
const int SAIDAS_POR_EXPANSOR = 8;
#endif

}  // namespace

void HardwareEsp32::saidasEmRepouso() {
    ultimas_ = ~0ULL;
    escreverSaidas(0);
}

void HardwareEsp32::iniciar() {
    // Expansores: todos como saída e em repouso.
    expansoresOk_ = 0;
    for (int i = 0; i < NUM_EXPANSORES; ++i) {
        const uint8_t end = ENDERECOS_EXPANSORES[i];
        Wire.beginTransmission(end);
        if (Wire.endTransmission() != 0) continue;
        ++expansoresOk_;
#if DRIVER_SAIDAS == SAIDAS_MCP23017
        // Primeiro o valor de repouso (OLAT), depois a direção (IODIR = 0 = saída).
        escreverExpansor(i, SAIDAS_ATIVO_BAIXO ? 0xFFFF : 0x0000);
        Wire.beginTransmission(end);
        Wire.write(0x00);  // IODIRA (IOCON.BANK = 0: IODIRB vem em seguida)
        Wire.write(0x00);
        Wire.write(0x00);
        Wire.endTransmission();
#endif
    }
    saidasEmRepouso();

    pinMode(PINO_RETORNO_CONTATOR, INPUT_PULLUP);
    pinMode(PINO_EMERGENCIA, INPUT_PULLUP);
    pinMode(PINO_PLUVIOMETRO, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PINO_PLUVIOMETRO), isrPluviometro, FALLING);
    analogReadResolution(12);

    ds18.begin();
    ds18.setWaitForConversion(false);
    ds18.requestTemperatures();
    ds18Pedido_ = true;

    modbus_.iniciar(Serial2, cfg_.geral.sensores.modbusBaud, PINO_RS485_RX, PINO_RS485_TX, PINO_RS485_DE);
}

bool HardwareEsp32::escreverExpansor(int i, uint16_t valor) {
    const uint8_t end = ENDERECOS_EXPANSORES[i];
    Wire.beginTransmission(end);
#if DRIVER_SAIDAS == SAIDAS_MCP23017
    Wire.write(0x14);  // OLATA, OLATB em seguida
    Wire.write(static_cast<uint8_t>(valor & 0xFF));
    Wire.write(static_cast<uint8_t>(valor >> 8));
#else
    Wire.write(static_cast<uint8_t>(valor & 0xFF));
#endif
    return Wire.endTransmission() == 0;
}

void HardwareEsp32::escreverSaidas(Saidas s) {
    // Reescreve mesmo sem mudança a cada 2 s: corrige um expansor que reiniciou por ruído.
    const uint32_t ms = millis();
    if (s == ultimas_ && ms - ultimaEscritaMs_ < 2000) return;
    ultimaEscritaMs_ = ms;
    ultimas_ = s;
    for (int i = 0; i < NUM_EXPANSORES; ++i) {
        uint16_t v = 0;
        for (int b = 0; b < SAIDAS_POR_EXPANSOR; ++b) {
            const int n = i * SAIDAS_POR_EXPANSOR + b;
            if (n < MAX_SAIDAS && saidaLigada(s, n)) v |= static_cast<uint16_t>(1u << b);
        }
        if (SAIDAS_ATIVO_BAIXO) v = static_cast<uint16_t>(~v);
        escreverExpansor(i, v);
    }
}

double HardwareEsp32::medirCorrenteRms(bool& ok) {
    // ~3 ciclos de 60 Hz. Remove o nível médio (polarização) e calcula o RMS.
    const int N = 400;
    static uint16_t amostras[N];
    const uint32_t inicio = micros();
    int n = 0;
    while (n < N && micros() - inicio < 50000UL) amostras[n++] = analogRead(PINO_CORRENTE);
    if (n < 50) {
        ok = false;
        return 0.0;
    }
    double media = 0.0;
    for (int i = 0; i < n; ++i) media += amostras[i];
    media /= n;
    double soma = 0.0;
    for (int i = 0; i < n; ++i) {
        const double d = amostras[i] - media;
        soma += d * d;
    }
    const double voltsPorConta = 3.3 / 4095.0;
    const double mediaV = media * voltsPorConta;
    // Sem o sensor ligado, a entrada não fica na polarização de ~1,65 V.
    ok = mediaV > 0.8 && mediaV < 2.5;
    const double rmsV = sqrt(soma / n) * voltsPorConta;
    ultimaTensaoCorrente_ = rmsV;
    return rmsV;
}

LeituraEntradas HardwareEsp32::lerEntradas() {
    LeituraEntradas l;
    const ConfigSensores& cs = cfg_.geral.sensores;

    // Pressão 4–20 mA.
    uint32_t mv = 0;
    for (int i = 0; i < 8; ++i) mv += analogReadMilliVolts(PINO_PRESSAO);
    const double volts = mv / 8.0 / 1000.0;
    ultimaTensaoPressao_ = volts;
    const double mA = volts / RESISTOR_PRESSAO_OHM * 1000.0;
    l.pressaoOk = mA >= 3.5 && mA <= 21.0;  // abaixo de 3,5 mA: fio rompido
    l.pressaoBar = mA <= 4.0 ? 0.0 : (mA - 4.0) / 16.0 * cs.pressaoFundoEscalaBar;

    // Corrente: medida no máximo uma vez por segundo (a medição leva ~50 ms).
    const uint32_t ms = millis();
    if (ms - ultimaCorrenteMs_ >= 1000 || ultimaCorrenteMs_ == 0) {
        ultimaCorrenteMs_ = ms;
        bool ok;
        const double rms = medirCorrenteRms(ok);
        ultimaCorrenteOk_ = ok;
        ultimaCorrenteA_ = rms * cs.correnteAmperePorVolt;
    }
    l.correnteOk = ultimaCorrenteOk_;
    l.correnteA = ultimaCorrenteA_;

    l.contatorLigado = digitalRead(PINO_RETORNO_CONTATOR) == LOW;
    l.emergenciaAtiva = digitalRead(PINO_EMERGENCIA) == HIGH;
    return l;
}

LeituraClima HardwareEsp32::lerClima() {
    LeituraClima l;
    const ConfigSensores& cs = cfg_.geral.sensores;

    uint16_t v = 0;
    if (modbus_.lerRegistros(cs.modbusEndereco, cs.modbusFuncao, cs.modbusRegistroTemp, 1, &v)) {
        l.tempOk = true;
        l.temp = static_cast<int16_t>(v) * cs.modbusEscala;
    }
    delay(20);
    if (modbus_.lerRegistros(cs.modbusEndereco, cs.modbusFuncao, cs.modbusRegistroUr, 1, &v)) {
        l.urOk = true;
        l.ur = v * cs.modbusEscala;
    }
    climaRespondeu_ = l.tempOk || l.urOk;
    if (l.tempOk && (l.temp < -10.0 || l.temp > 55.0)) l.tempOk = false;
    if (l.urOk && (l.ur < 0.0 || l.ur > 100.0)) l.urOk = false;

    // DS18B20: a conversão pedida no minuto anterior já está pronta.
    if (ds18Pedido_) {
        const float t = ds18.getTempCByIndex(0);
        l.tempReservaOk = t > -40.0f && t < 85.0f && t != 85.0f;
        l.tempReserva = t;
    }
    ds18.requestTemperatures();
    ds18Pedido_ = true;
    return l;
}

uint32_t HardwareEsp32::lerPulsosChuva() {
    portENTER_CRITICAL(&muxChuva);
    const uint32_t p = pulsosChuva;
    pulsosChuva = 0;
    portEXIT_CRITICAL(&muxChuva);
    return p;
}
