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
        pulsosChuva = pulsosChuva + 1;   // volatile: sem ++ (obsoleto no C++20)
        ultimoPulsoMs = agora;
    }
    portEXIT_CRITICAL_ISR(&muxChuva);
}

#if DRIVER_SAIDAS == SAIDAS_MCP23017
const int SAIDAS_POR_EXPANSOR = 16;
#else
const int SAIDAS_POR_EXPANSOR = 8;
#endif

const uint32_t REESCRITA_MS = 1000;        // reconfigura os expansores pelo menos 1x por segundo
const uint32_t FALHA_SAIDAS_MS = 10000;    // sem resposta por 10 s = falha das saídas
const uint32_t BATIMENTO_MAX_MS = 3000;    // loop parado por 3 s = para de alimentar o watchdog

// Watchdog de hardware: alimentado por uma tarefa à parte, mas só com o loop vivo.
volatile uint32_t ultimoBatimentoMs = 0;
volatile bool alimentarWatchdog = false;

void tarefaWatchdog(void*) {
    bool nivel = false;
    for (;;) {
        if (alimentarWatchdog && millis() - ultimoBatimentoMs < BATIMENTO_MAX_MS) {
            nivel = !nivel;
            digitalWrite(PINO_WATCHDOG, nivel ? HIGH : LOW);
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

}  // namespace

void HardwareEsp32::batimento() { ultimoBatimentoMs = millis(); }

void HardwareEsp32::saidasEmRepouso() {
    ultimas_ = ~0ULL;
    escreverSaidas(0);
}

void HardwareEsp32::iniciar() {
    const uint32_t ms = millis();
    for (int i = 0; i < MAX_EXP; ++i) okDesdeMs_[i] = ms;  // 10 s de tolerância no boot
    saidasEmRepouso();

    pinMode(PINO_WATCHDOG, OUTPUT);
    digitalWrite(PINO_WATCHDOG, LOW);
    batimento();
    xTaskCreatePinnedToCore(tarefaWatchdog, "wdt_saidas", 2048, nullptr, 2, nullptr, 0);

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

bool HardwareEsp32::configurarExpansor(int i, uint16_t valor) {
    const uint8_t end = ENDERECOS_EXPANSORES[i];
#if DRIVER_SAIDAS == SAIDAS_MCP23017
    // Sempre o valor (OLAT) antes da direção (IODIR): um MCP23017 recém-saído do reset tem
    // OLAT = 0, que nos módulos ativos em nível baixo LIGARIA todos os relés.
    Wire.beginTransmission(end);
    Wire.write(0x14);  // OLATA, OLATB em seguida (IOCON.BANK = 0)
    Wire.write(static_cast<uint8_t>(valor & 0xFF));
    Wire.write(static_cast<uint8_t>(valor >> 8));
    if (Wire.endTransmission() != 0) return false;
    Wire.beginTransmission(end);
    Wire.write(0x00);  // IODIRA, IODIRB: todos como saída
    Wire.write(0x00);
    Wire.write(0x00);
    return Wire.endTransmission() == 0;
#else
    Wire.beginTransmission(end);
    Wire.write(static_cast<uint8_t>(valor & 0xFF));
    return Wire.endTransmission() == 0;
#endif
}

bool HardwareEsp32::expansorNecessario(int i) const {
    for (int b = 0; b < SAIDAS_POR_EXPANSOR; ++b) {
        const int n = i * SAIDAS_POR_EXPANSOR + b;
        if (n < MAX_SAIDAS && saidaEmUso(cfg_, n)) return true;
    }
    return false;
}

void HardwareEsp32::recuperarBarramento() {
    // Um escravo preso com SDA em 0 trava o barramento: 9 pulsos de clock e um STOP o soltam.
    const uint32_t ms = millis();
    if (ms - ultimaRecuperacaoMs_ < 5000) return;
    ultimaRecuperacaoMs_ = ms;
    ++recuperacoes_;
    Wire.end();
    pinMode(PINO_SDA, INPUT_PULLUP);
    pinMode(PINO_SCL, OUTPUT_OPEN_DRAIN);
    for (int k = 0; k < 9; ++k) {
        digitalWrite(PINO_SCL, LOW);
        delayMicroseconds(10);
        digitalWrite(PINO_SCL, HIGH);
        delayMicroseconds(10);
    }
    pinMode(PINO_SDA, OUTPUT_OPEN_DRAIN);
    digitalWrite(PINO_SDA, LOW);
    delayMicroseconds(10);
    digitalWrite(PINO_SDA, HIGH);
    delayMicroseconds(10);
    Wire.begin(PINO_SDA, PINO_SCL, I2C_FREQ);
}

void HardwareEsp32::escreverSaidas(Saidas s) {
    const uint32_t ms = millis();
    if (s == ultimas_ && ms - ultimaEscritaMs_ < REESCRITA_MS) return;
    ultimaEscritaMs_ = ms;
    ultimas_ = s;

    bool todosOk = true;
    bool precisaRecuperar = false;
    int ok = 0, necessarios = 0;
    const int n = NUM_EXPANSORES < MAX_EXP ? NUM_EXPANSORES : MAX_EXP;
    for (int i = 0; i < n; ++i) {
        // Expansor sem nenhuma saída cadastrada: não é escrito (placa pode nem existir).
        if (!expansorNecessario(i)) {
            okDesdeMs_[i] = ms;
            continue;
        }
        ++necessarios;
        uint16_t v = 0;
        for (int b = 0; b < SAIDAS_POR_EXPANSOR; ++b) {
            const int k = i * SAIDAS_POR_EXPANSOR + b;
            if (k < MAX_SAIDAS && saidaLigada(s, k)) v |= static_cast<uint16_t>(1u << b);
        }
        if (SAIDAS_ATIVO_BAIXO) v = static_cast<uint16_t>(~v);
        if (configurarExpansor(i, v)) {
            okDesdeMs_[i] = ms;
            falhas_[i] = 0;
            ++ok;
        } else {
            todosOk = false;
            if (falhas_[i] < 255) ++falhas_[i];
            if (falhas_[i] >= 3) precisaRecuperar = true;
        }
    }
    if (precisaRecuperar) recuperarBarramento();

    expansoresOk_ = ok;
    expansoresNecessarios_ = necessarios;
    bool persistente = false;
    for (int i = 0; i < n; ++i)
        if (ms - okDesdeMs_[i] > FALHA_SAIDAS_MS) persistente = true;
    saidasOk_ = !persistente;
    // Só alimenta o watchdog com TODAS as placas confirmando a escrita. Se uma escrita falha
    // (mesmo a de desligar), não dá para saber o que a placa está segurando: o watchdog a
    // reinicia e ela volta desligada. Quando o I2C voltar, a próxima escrita dá certo
    // (reescrita a cada 1 s, entre os pulsos de reset) e a alimentação recomeça.
    alimentarWatchdog = todosOk;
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
    l.saidasOk = saidasOk_;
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
