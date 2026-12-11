// Painel do quadro: display OLED, 3 LEDs e 3 botões (especificação, seção "Interface").
#pragma once

#include "controlador.h"
#include "hw_esp32.h"
#include "relogio.h"

class Painel {
public:
    Painel(siir::Controlador& c, Relogio& r, HardwareEsp32& hw) : c_(c), r_(r), hw_(hw) {}
    void iniciar();
    // Chamar no loop; atualiza LEDs, lê botões e redesenha o display a cada 500 ms.
    void atualizar();

private:
    void lerBotoes();
    void desenhar();

    siir::Controlador& c_;
    Relogio& r_;
    HardwareEsp32& hw_;
    int tela_ = 0;
    uint32_t ultimoDesenho_ = 0;
    uint32_t ultimoAlarme_ = 0;
    int indiceAlarme_ = 0;
    bool estadoBotao_[3] = {false, false, false};
    uint32_t mudouEm_[3] = {0, 0, 0};
};
