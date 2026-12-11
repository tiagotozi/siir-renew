// Firmware do controlador de irrigação e fertirrigação (ESP32).
//
// Ordem do boot: saídas em repouso -> LittleFS e cadastro -> relógio e FRAM ->
// sensores -> controlador (retoma o que estava fazendo) -> Wi-Fi e página -> painel.
#include <Arduino.h>
#include <Wire.h>
#include <esp_task_wdt.h>

#include "config_json.h"
#include "controlador.h"
#include "hw_esp32.h"
#include "memoria_fram.h"
#include "painel.h"
#include "placa.h"
#include "registro_arquivos.h"
#include "relogio.h"
#include "web.h"

using namespace siir;

namespace {

// Tudo estático: o Config (~8 KB) e o Controlador (~7 KB) não cabem na pilha.
Config cfg;
HardwareEsp32 hw(cfg);
MemoriaFram fram;
RegistroArquivos registro;
Relogio relogio;
Controlador controlador(cfg, hw, &fram, &registro);
Painel painel(controlador, relogio, hw);
Sistema sistema{cfg, controlador, relogio, hw, registro, fram};

const uint32_t WATCHDOG_S = 15;
uint32_t ultimoTickMs = 0;

void iniciarWatchdog() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    esp_task_wdt_config_t c = {};
    c.timeout_ms = WATCHDOG_S * 1000;
    c.idle_core_mask = 0;
    c.trigger_panic = true;
    esp_task_wdt_reconfigure(&c);
#else
    esp_task_wdt_init(WATCHDOG_S, true);
#endif
    esp_task_wdt_add(nullptr);
}

}  // namespace

void setup() {
    Serial.begin(115200);
    Wire.begin(PINO_SDA, PINO_SCL, I2C_FREQ);

    // Primeiro de tudo: nenhuma saída ligada enquanto o resto inicia.
    configPadrao(cfg);
    hw.saidasEmRepouso();

    registro.iniciar();
    const bool temCadastro = carregarConfig(cfg);
    if (!temCadastro) salvarConfig(cfg);

    relogio.iniciar();
    fram.iniciar();
    hw.iniciar();

    Serial.printf("\nControlador de irrigacao v%s\n", versaoFirmware());
    Serial.printf("Cadastro: %s | Relogio: %s | FRAM: %s | Expansores: %d\n",
                  temCadastro ? "carregado" : "padrao", relogio.valido() ? "ok" : "SEM HORA",
                  fram.presente() ? "ok" : "AUSENTE", hw.expansoresPresentes());

    controlador.iniciar(relogio.agora(), relogio.valido());
    iniciarWeb(sistema);
    painel.iniciar();
    iniciarWatchdog();
    Serial.printf("Wi-Fi: %s (senha %s) -> http://192.168.4.1\n", nomeRedeWifi(), senhaRedeWifi());
}

void loop() {
    esp_task_wdt_reset();
    atenderWeb();

    // O controlador trabalha em segundos; chamá-lo a cada 200 ms basta.
    const uint32_t ms = millis();
    if (ms - ultimoTickMs >= 200) {
        ultimoTickMs = ms;
        controlador.tick(relogio.agora(), relogio.valido());
    }
    painel.atualizar();
    delay(2);
}
