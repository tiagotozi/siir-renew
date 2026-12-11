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

    // Mensagem curta na tela por alguns segundos.
    void mensagem(const char* texto, uint32_t ms = 3000);

private:
    struct Botao {
        bool lido = false;       // última leitura crua
        bool estavel = false;    // estado depois do filtro
        bool armado = false;     // só age depois de ver o botão solto (botão preso não age)
        bool longoFeito = false;
        bool curtoAgiu = false;
        uint32_t mudouMs = 0;
        uint32_t apertouMs = 0;
    };
    void lerBotoes();
    void aoApertar(int i, Botao& b);
    void aoSegurar(int i, Botao& b, uint32_t ms);
    void desenhar();

    siir::Controlador& c_;
    Relogio& r_;
    HardwareEsp32& hw_;
    int tela_ = 0;
    uint32_t ultimoDesenho_ = 0;
    uint32_t ultimoAlarme_ = 0;
    int indiceAlarme_ = 0;
    Botao botoes_[3];
    char mensagem_[24] = "";
    uint32_t mensagemAte_ = 0;
};
