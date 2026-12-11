// Ligações do ESP32. A placa própria (hardware/placa_cpu) usa exatamente estes pinos;
// na bancada, os módulos são ligados nos mesmos pinos. Ajuste aqui para outra placa.
//
// Barramento I2C (SDA 21, SCL 22):
//   0x20, 0x21, 0x22  MCP23017: 48 saídas (S1..S48) para módulos de relé
//   0x68              DS3231 (relógio com bateria)
//   0x50              FRAM MB85RC256V (32 KB)
//   0x3C              display OLED SSD1306 128x64
#pragma once

#include <stdint.h>

// ---------------------------------------------------------------- I2C
static const int PINO_SDA = 21;
static const int PINO_SCL = 22;
static const uint32_t I2C_FREQ = 400000;  // FRAM, DS3231, MCP23017 e OLED aceitam 400 kHz; reduza com fios longos

// ---------------------------------------------------------------- saídas
// Driver das saídas: MCP23017 (padrão) ou PCF8574 (placas tipo KinCony KC868-A32).
#define SAIDAS_MCP23017 1
#define SAIDAS_PCF8574 2
#define DRIVER_SAIDAS SAIDAS_MCP23017

// Endereços dos expansores, na ordem das saídas (cada MCP23017 = 16, cada PCF8574 = 8).
static const uint8_t ENDERECOS_EXPANSORES[] = {0x20, 0x21, 0x22};
static const int NUM_EXPANSORES = sizeof(ENDERECOS_EXPANSORES) / sizeof(ENDERECOS_EXPANSORES[0]);

// Placa de relés própria (hardware/placa_reles, ULN2803): 1 = liga o relé.
// Módulos de relé prontos (bancada): a maioria liga com nível baixo (0).
#define PLACA_PROPRIA 0
static const bool SAIDAS_ATIVO_BAIXO = PLACA_PROPRIA ? false : true;

// ---------------------------------------------------------------- relógio, FRAM, display
static const uint8_t ENDERECO_DS3231 = 0x68;
static const uint8_t ENDERECO_FRAM = 0x50;
static const uint32_t TAMANHO_FRAM = 32768;

// ---------------------------------------------------------------- RS485 (sensor de clima)
static const int PINO_RS485_RX = 16;
static const int PINO_RS485_TX = 17;
static const int PINO_RS485_DE = 4;  // DE e /RE juntos

// ---------------------------------------------------------------- outros sensores
static const int PINO_DS18B20 = 13;
static const int PINO_PLUVIOMETRO = 27;     // contato da báscula para o GND (pull-up interno)
static const uint32_t PLUVIOMETRO_DEBOUNCE_MS = 80;

// Transdutor 4–20 mA sobre resistor de 150 ohm: 0,6 V a 3,0 V no ADC.
static const int PINO_PRESSAO = 34;
static const double RESISTOR_PRESSAO_OHM = 150.0;

// Transformador de corrente (ex.: SCT-013-030, 30 A / 1 V) com polarização em 1,65 V.
static const int PINO_CORRENTE = 35;

// Contato auxiliar do contator: fechado (GND) = bomba ligada.
static const int PINO_RETORNO_CONTATOR = 32;
// Botão de emergência NF para o GND: aberto (ou fio rompido) = emergência.
static const int PINO_EMERGENCIA = 33;

// ---------------------------------------------------------------- painel
static const int PINO_BOTAO_PARAR = 25;     // para o GND
static const int PINO_BOTAO_PULAR = 26;
static const int PINO_BOTAO_TELA = 14;
static const int PINO_LED_VERDE = 18;
static const int PINO_LED_AZUL = 19;
static const int PINO_LED_VERMELHO = 23;

// ---------------------------------------------------------------- Wi-Fi
static const char* const WIFI_SENHA_PADRAO = "irriga1234";
