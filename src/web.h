// Wi-Fi próprio (ponto de acesso), página do celular e API JSON.
#pragma once

#include "config.h"
#include "controlador.h"
#include "hw_esp32.h"
#include "memoria_fram.h"
#include "registro_arquivos.h"
#include "relogio.h"

struct Sistema {
    siir::Config& cfg;
    siir::Controlador& ctrl;
    Relogio& relogio;
    HardwareEsp32& hw;
    RegistroArquivos& reg;
    MemoriaFram& fram;
};

void iniciarWeb(Sistema& s);
void atenderWeb();
const char* nomeRedeWifi();
const char* senhaRedeWifi();
const char* versaoFirmware();
// "SIIR-FW|<placa>|<versão>|": identificação gravada no .bin (src/versao.h)
const char* marcaFirmware();
// Atende um pedido da API vindo do rádio (ponte LoRa). Devolve o código HTTP e o JSON da
// resposta; recusa o que exige nível de acesso maior que `nivel` ou que é só da página local.
int executarApiRemota(char metodo, const char* caminho, const char* corpo, size_t n, uint8_t nivel,
                      String& resposta);
// Volta nome e senha da rede para os de fábrica e reinicia (botão TELA segurado 10 s).
void restaurarWifiFabrica();
