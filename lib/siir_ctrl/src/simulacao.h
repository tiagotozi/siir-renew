// Hardware, memória e registro simulados, para os testes e o simulador no PC.
// Não são usados no firmware do ESP32.
#pragma once

#include <stdint.h>

#include "config.h"
#include "hal.h"

namespace siir {

class HardwareSimulado : public Hardware {
public:
    explicit HardwareSimulado(const Config* cfg = nullptr) : cfg_(cfg) {}

    // Condições do "campo". Pressão e corrente só aparecem com a bomba ligada.
    double pressaoBar = 2.5;
    bool sensorPressaoOk = true;
    double correnteA = 12.0;
    bool sensorCorrenteOk = true;
    bool emergencia = false;
    bool contatorObedece = true;
    bool contatorForcado = false;   // contator fechado sem comando (chave em MAN, relé colado)
    bool saidasOk = true;           // placa de relés respondendo
    LeituraClima clima;
    uint32_t pulsosPendentes = 0;

    // Gerador de clima opcional (por exemplo, a partir de um arquivo).
    typedef void (*GeradorClima)(void* ctx, LeituraClima& l);
    GeradorClima gerador = nullptr;
    void* contextoGerador = nullptr;

    // Medições para os testes.
    Saidas saidas = 0;
    uint32_t segundosLigada[MAX_SAIDAS] = {0};  // supõe um tick por segundo
    uint32_t violacoes = 0;                     // intertravamento desrespeitado
    uint32_t escritas = 0;

    void escreverSaidas(Saidas s) override;
    LeituraEntradas lerEntradas() override;
    LeituraClima lerClima() override;
    uint32_t lerPulsosChuva() override;

    bool algumSetorAberto(Saidas s) const;

private:
    const Config* cfg_;
};

class MemoriaRam : public Memoria {
public:
    static const uint32_t TAMANHO = 32768;
    bool falhar = false;
    uint8_t dados[TAMANHO];

    MemoriaRam();
    uint32_t tamanho() const override { return TAMANHO; }
    bool ler(uint32_t endereco, void* destino, uint32_t n) override;
    bool escrever(uint32_t endereco, const void* origem, uint32_t n) override;
};

class RegistroMemoria : public Registro {
public:
    static const int MAX = 4096;
    bool imprimir = false;
    Evento eventos[MAX];
    int n = 0;
    int nBalancos = 0;
    int nClimaHora = 0;

    void evento(const Evento& e) override;
    void climaHora(uint32_t epoch, double temp, double ur, double chuvaMm, bool tempReserva,
                   bool urOk) override;
    void balancoDia(uint32_t data, int setor, double eto, MetodoEto metodo, double kc, double kl,
                    const ResultadoDia& r) override;

    int contar(TipoEvento t, int setor = -2) const;
    void limpar() { n = 0; }
};

}  // namespace siir
