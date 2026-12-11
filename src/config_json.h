// Cadastro <-> JSON (arquivo /config.json e API da página).
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "config.h"

void configParaJson(const siir::Config& c, JsonDocument& doc);
// Lê o que existir no JSON; o que faltar mantém o valor atual de "c".
void configDeJson(siir::Config& c, JsonVariantConst raiz);

bool carregarConfig(siir::Config& c);   // false se não havia arquivo (usa padrões)
bool salvarConfig(const siir::Config& c);
