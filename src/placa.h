// Ligações do ESP32. A placa própria (hardware/placa_cpu) usa exatamente estes pinos;
// na bancada, os módulos são ligados nos mesmos pinos. Ajuste aqui para outra placa.
//
// Barramento I2C principal (SDA 21, SCL 22):
//   0x20, 0x21, 0x22  MCP23017: 48 saídas (S1..S48) para as placas de relé
//   0x68              DS3231 (relógio com bateria)
//   0x50              FRAM MB85RC256V (32 KB)
// Display OLED SSD1306 (0x3C): na placa própria tem barramento próprio (SDA 5, SCL 15), para
// que um cabo da porta em curto não derrube relés, relógio e memória. Na bancada fica no
// barramento principal.
#pragma once

#include <stdint.h>

// Placa própria (hardware/placa_cpu + placa_reles): 1. Bancada com módulos prontos: 0.
// O ambiente "campo" do platformio.ini compila com PLACA_PROPRIA=1.
#ifndef PLACA_PROPRIA
#define PLACA_PROPRIA 0
#endif

// ---------------------------------------------------------------- I2C
static const int PINO_SDA = 21;
static const int PINO_SCL = 22;
// 100 kHz: o cabo até as placas de relés passa ao lado de contatores. Com pull-up de 2k2,
// 100 kHz tem folga de sobra no tempo de subida.
static const uint32_t I2C_FREQ = 100000;
#if PLACA_PROPRIA
#define PAINEL_I2C_PROPRIO 1
static const int PINO_SDA_PAINEL = 5;
static const int PINO_SCL_PAINEL = 15;
// 100 kHz: o cabo da porta (1 a 2 m, ~200 pF) com pull-up de 2k2 e resistores de 100 ohm em
// série não sobe a tempo para 400 kHz. A tela inteira leva ~90 ms, redesenhada a cada 500 ms.
static const uint32_t I2C_FREQ_PAINEL = 100000;
#else
#define PAINEL_I2C_PROPRIO 0
#endif

// ---------------------------------------------------------------- watchdog das saídas
// Pulsos para o TPS3823 da placa própria. Sem pulsos por ~1 s (firmware travado, I2C sem
// resposta), ele segura o reset das placas de relés: todas as saídas desligam por hardware.
// Na DevKit da bancada é o LED azul da placa: piscando = firmware vivo e relés respondendo.
static const int PINO_WATCHDOG = 2;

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
// Os três botões da porta chegam por uma escada de resistores num pino analógico só (sobra
// pino para o rádio): solto ~3,3 V; TELA ~1,45 V; PULAR ~0,8 V; PARAR ~0,3 V. Dois apertados
// juntos leem como o de tensão menor (PARAR ganha de todos).
static const int PINO_BOTOES = 36;  // SENSOR_VP, só entrada, ADC1 (funciona com o Wi-Fi ligado)
static const int LIMITE_PARAR_MV = 550;
static const int LIMITE_PULAR_MV = 1100;
static const int LIMITE_TELA_MV = 2200;
static const int PINO_LED_VERDE = 18;
static const int PINO_LED_AZUL = 19;
static const int PINO_LED_VERMELHO = 23;

// ---------------------------------------------------------------- rádio LoRaMESH (Radioenge)
// Serial de comandos do módulo, 9600 bps. Na placa própria vai pelo conector J13, com a
// alimentação do módulo ligada por um transistor (o módulo não tem pino de reset).
static const int PINO_RADIO_TX = 25;    // ESP32 -> RX1 do módulo (pino 2)
static const int PINO_RADIO_RX = 39;    // TX1 do módulo (pino 3) -> ESP32 (SENSOR_VN, só entrada)
static const int PINO_RADIO_LIGA = 26;  // 1 = módulo alimentado

// ---------------------------------------------------------------- Wi-Fi
// A senha de fábrica é derivada do número de série (MAC) de cada controlador: cada quadro
// tem a sua, mostrada no display (botão TELA) e impressa na etiqueta da porta.
// Segurar o botão TELA por 10 s volta nome e senha da rede para os de fábrica.
