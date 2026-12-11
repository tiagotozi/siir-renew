// Histórico em arquivos CSV no LittleFS, com rodízio por tamanho.
// Cada arquivo tem o atual e um ".old"; juntos guardam cerca de um ano.
#pragma once

#include <stddef.h>

#include "hal.h"

class RegistroArquivos : public siir::Registro {
public:
    bool iniciar();
    void evento(const siir::Evento& e) override;
    void climaHora(uint32_t epoch, double temp, double ur, double chuvaMm, bool tempReserva,
                   bool urOk) override;
    void balancoDia(uint32_t data, int setor, double eto, siir::MetodoEto metodo, double kc, double kl,
                    const siir::ResultadoDia& r) override;
    void diaFechado(uint32_t data, const siir::ClimaDia& c, double chuvaMm, double eto,
                    siir::MetodoEto metodo) override;

    bool ok() const { return ok_; }

    // Nomes e cabeçalhos dos arquivos, para a página.
    static const char* const EVENTOS;
    static const char* const CLIMA;
    static const char* const BALANCO;
    static const char* const DIAS;

private:
    void anexar(const char* arquivo, const char* cabecalho, const char* linha, size_t limite);
    bool ok_ = false;
};
