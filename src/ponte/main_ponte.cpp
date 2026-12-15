// Firmware da ponte LoRa -> internet (pio run -e ponte). Ver ponte.h.
#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>

#include "../versao.h"
#include "ponte.h"

namespace {

const uint32_t WATCHDOG_S = 30;  // a conexão TLS pode levar alguns segundos
const uint32_t CONFIRMAR_FIRMWARE_MS = 120000;
bool firmwareConfirmado = false;

void alimentar() { esp_task_wdt_reset(); }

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

// Firmware novo fica "em teste": se reiniciar antes de 2 min, volta para o anterior.
extern "C" bool verifyRollbackLater() { return true; }

// ponte_net.cpp: identificação gravada no .bin. Usada aqui para o ligador não descartá-la.
extern const char MARCA_FIRMWARE[];

void setup() {
    Serial.begin(115200);
    Serial.printf("\nPonte LoRa SIIR v%s (%s)\n", SIIR_VERSAO, MARCA_FIRMWARE);
    ponte::carregarOpcoes();
    iniciarWatchdog();
    ponte::iniciarRede();
    ponte::iniciarRadio(alimentar);
    Serial.printf("Radio: %s\n", ponte::radioPresente() ? "ok" : ponte::erroRadio());
}

void loop() {
    esp_task_wdt_reset();
    ponte::atenderRede();
    ponte::atenderRadio();
    if (!firmwareConfirmado && millis() > CONFIRMAR_FIRMWARE_MS) {
        esp_ota_mark_app_valid_cancel_rollback();
        firmwareConfirmado = true;
    }
    delay(2);
}
