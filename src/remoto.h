// Comunicação remota do controlador pelo rádio LoRaMESH até a ponte (que tem internet).
//
// O controlador continua funcionando sozinho: o rádio só serve para ver e comandar de longe.
// Sem rádio, sem ponte ou sem internet, nada muda na irrigação.
//
// - responde aos pedidos da ponte com a mesma API da página (conforme o nível de acesso);
// - manda um resumo curto (sinal) a cada 5 min, a cada minuto durante a fila e logo que o
//   estado muda; avisa na hora quando aparece um alarme;
// - configuração (código da rede, número do controlador, nível de acesso) só pela página
//   local, no Wi-Fi do próprio controlador.
#pragma once

#include <ArduinoJson.h>

#include "web.h"

// Nível de acesso pela internet
enum : uint8_t { REMOTO_VER = 1, REMOTO_COMANDAR = 2, REMOTO_CONFIGURAR = 3 };

void iniciarRemoto(Sistema& s);
void atenderRemoto();
void estadoRemoto(JsonDocument& doc);
// Grava as opções da página (código, número, nível, ligado) e reinicia o rádio.
bool salvarRemoto(JsonVariantConst o, const char*& mensagem);
