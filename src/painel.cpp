#include "painel.h"

#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "datas.h"
#include "placa.h"
#include "web.h"

using namespace siir;

namespace {

#if PAINEL_I2C_PROPRIO
// Barramento I2C só do display (Wire1): cabo da porta em curto não derruba os relés.
U8G2_SSD1306_128X64_NONAME_F_2ND_HW_I2C tela(U8G2_R0, U8X8_PIN_NONE);
#else
U8G2_SSD1306_128X64_NONAME_F_HW_I2C tela(U8G2_R0, U8X8_PIN_NONE);
#endif
const uint32_t FILTRO_MS = 80;          // leitura estável por 80 ms (ruído de contator não aperta)
const uint32_t SEGURAR_MS = 2000;       // retomar e pular setor: segurar 2 s
const uint32_t SEGURAR_WIFI_MS = 10000; // TELA por 10 s: rede Wi-Fi de fábrica
const int NUM_TELAS = 4;

const char* textoEstado(EstadoFila e) {
    switch (e) {
        case EstadoFila::Vazia: return "Nada para hoje";
        case EstadoFila::Executando: return "Irrigando";
        case EstadoFila::Parada: return "PARADA";
        case EstadoFila::Suspensa: return "SUSPENSA (falha)";
        case EstadoFila::Emergencia: return "EMERGENCIA";
        case EstadoFila::Concluida: return "Fila concluida";
        case EstadoFila::InterrompidaChuva: return "Parada p/ chuva";
        case EstadoFila::Cancelada: return "Fila encerrada";
    }
    return "";
}

const char* textoFase(uint8_t f) {
    switch (static_cast<FaseItem>(f)) {
        case FaseItem::Agua: return "agua";
        case FaseItem::Injecao: return "INJECAO";
        case FaseItem::Limpeza: return "limpeza";
        default: return "";
    }
}

// Escada de resistores: qual botão está apertado (0 parar, 1 pular, 2 tela, -1 nenhum).
int botaoApertado() {
    const uint32_t mv = analogReadMilliVolts(PINO_BOTOES);
    if (mv < LIMITE_PARAR_MV) return 0;
    if (mv < LIMITE_PULAR_MV) return 1;
    if (mv < LIMITE_TELA_MV) return 2;
    return -1;
}

}  // namespace

void Painel::iniciar() {
    pinMode(PINO_BOTOES, INPUT);  // atenuação padrão do núcleo: lê de 0 a ~3,1 V
    pinMode(PINO_LED_VERDE, OUTPUT);
    pinMode(PINO_LED_AZUL, OUTPUT);
    pinMode(PINO_LED_VERMELHO, OUTPUT);
    digitalWrite(PINO_LED_VERDE, HIGH);
    const uint32_t ms = millis();
    const int apertado = botaoApertado();
    for (int i = 0; i < 3; ++i) {
        Botao& b = botoes_[i];
        b.lido = b.estavel = apertado == i;
        b.armado = !b.lido;
        b.mudouMs = ms;
    }
#if PAINEL_I2C_PROPRIO
    Wire1.begin(PINO_SDA_PAINEL, PINO_SCL_PAINEL, I2C_FREQ_PAINEL);
    tela.setBusClock(I2C_FREQ_PAINEL);
#else
    tela.setBusClock(I2C_FREQ);  // barramento compartilhado: não pode subir o clock dos relés
#endif
    tela.begin();
    tela.setFont(u8g2_font_6x10_tf);
}

void Painel::mensagem(const char* texto, uint32_t ms) {
    snprintf(mensagem_, sizeof(mensagem_), "%s", texto);
    mensagemAte_ = millis() + ms;
    ultimoDesenho_ = 0;
}

void Painel::lerBotoes() {
    const uint32_t ms = millis();
    const int apertado = botaoApertado();
    for (int i = 0; i < 3; ++i) {
        Botao& b = botoes_[i];
        const bool lido = apertado == i;
        if (lido != b.lido) {
            b.lido = lido;
            b.mudouMs = ms;
        }
        if (ms - b.mudouMs >= FILTRO_MS && b.lido != b.estavel) {
            b.estavel = b.lido;
            if (b.estavel) {
                b.apertouMs = ms;
                b.longoFeito = false;
                b.curtoAgiu = false;
                if (b.armado) aoApertar(i, b);
            } else {
                b.armado = true;
            }
        }
        if (b.estavel && b.armado && !b.longoFeito && !b.curtoAgiu) aoSegurar(i, b, ms - b.apertouMs);
    }
}

void Painel::aoApertar(int i, Botao& b) {
    if (i == 0 && c_.estadoFila() == EstadoFila::Executando) {
        // Parar é imediato; retomar pede o botão seguro por 2 s.
        c_.pararTudo(true);
        mensagem("PARADO");
        b.curtoAgiu = true;
    } else if (i == 0) {
        mensagem("Segure 2 s: retomar", 2000);
    } else if (i == 1) {
        mensagem("Segure 2 s: pular", 2000);
    } else {
        tela_ = (tela_ + 1) % NUM_TELAS;
        ultimoDesenho_ = 0;
    }
}

void Painel::aoSegurar(int i, Botao& b, uint32_t t) {
    if (i == 0 && t >= SEGURAR_MS) {
        b.longoFeito = true;
        mensagem(c_.retomar() ? "RETOMADO" : "Nada para retomar");
    } else if (i == 1 && t >= SEGURAR_MS) {
        b.longoFeito = true;
        mensagem(c_.pularSetor(true) ? "SETOR PULADO" : "Nada para pular");
    } else if (i == 2 && t >= SEGURAR_WIFI_MS) {
        b.longoFeito = true;
        mensagem("Wi-Fi de fabrica...", 5000);
        restaurarWifiFabrica();
    }
}

void Painel::atualizar() {
    lerBotoes();

    const bool alarme = c_.alarmes().algumAtivo();
    const bool irrigando = saidaLigada(c_.saidas(), c_.config().geral.saidaBomba);
    const EstadoFila ef = c_.estadoFila();
    const bool critico = ef == EstadoFila::Suspensa || ef == EstadoFila::Emergencia;
    const bool pisca = (millis() / 500) % 2;
    digitalWrite(PINO_LED_VERDE, alarme ? LOW : HIGH);
    digitalWrite(PINO_LED_AZUL, irrigando ? HIGH : LOW);
    digitalWrite(PINO_LED_VERMELHO, alarme && (!critico || pisca) ? HIGH : LOW);

    if (millis() - ultimoDesenho_ >= 500) {
        ultimoDesenho_ = millis();
        desenhar();
    }
}

void Painel::desenhar() {
    char l[4][24];
    for (int i = 0; i < 4; ++i) l[i][0] = '\0';
    const DataHora d = deEpoch(c_.ultimoTick());

    if (tela_ == 0) {
        snprintf(l[0], sizeof(l[0]), "%02d:%02d %s", d.hora, d.minuto, r_.valido() ? "" : "SEM HORA");
        snprintf(l[1], sizeof(l[1]), "%s", textoEstado(c_.estadoFila()));
        const ItemFila* it = c_.itemAtual();
        if (it && static_cast<SituacaoItem>(it->situacao) == SituacaoItem::EmAndamento) {
            const uint32_t r = c_.restanteItemSeg();
            snprintf(l[2], sizeof(l[2]), "S%d %s", it->setor + 1, textoFase(it->fase));
            snprintf(l[3], sizeof(l[3]), "falta %lu:%02lu", static_cast<unsigned long>(r / 60),
                     static_cast<unsigned long>(r % 60));
        }
        // Alarme em rodízio na última linha, a cada 2 s.
        if (c_.alarmes().algumAtivo() && millis() - ultimoAlarme_ >= 2000) {
            ultimoAlarme_ = millis();
            for (int k = 1; k <= MAX_CODIGOS_ALARME; ++k) {
                indiceAlarme_ = indiceAlarme_ % (MAX_CODIGOS_ALARME - 1) + 1;
                if (c_.alarmes().ativo(static_cast<CodigoAlarme>(indiceAlarme_))) break;
            }
        }
        if (c_.alarmes().ativo(static_cast<CodigoAlarme>(indiceAlarme_))) {
            snprintf(l[3], sizeof(l[3]), "! %.19s", nomeAlarme(static_cast<CodigoAlarme>(indiceAlarme_)));
        }
    } else if (tela_ == 1) {
        const LeituraEntradas& e = c_.entradas();
        snprintf(l[0], sizeof(l[0]), "CABECAL");
        if (e.pressaoOk) snprintf(l[1], sizeof(l[1]), "Pressao %.2f bar", e.pressaoBar);
        else snprintf(l[1], sizeof(l[1]), "Pressao: sem sinal");
        if (e.correnteOk) snprintf(l[2], sizeof(l[2]), "Corrente %.1f A", e.correnteA);
        else snprintf(l[2], sizeof(l[2]), "Corrente: sem sinal");
        snprintf(l[3], sizeof(l[3]), "Reles: %d/%d %s", hw_.expansoresPresentes(), hw_.expansoresNecessarios(),
                 hw_.saidasOk() ? "ok" : "FALHA");
    } else if (tela_ == 2) {
        const LeituraClima& cl = c_.ultimoClima();
        const EstadoOperacao& e = c_.estado();
        snprintf(l[0], sizeof(l[0]), "CLIMA");
        if (cl.tempOk) snprintf(l[1], sizeof(l[1]), "Temp %.1f C", cl.temp);
        else if (cl.tempReservaOk) snprintf(l[1], sizeof(l[1]), "Temp %.1f C (res)", cl.tempReserva);
        else snprintf(l[1], sizeof(l[1]), "Temp: sem sensor");
        if (cl.urOk) snprintf(l[2], sizeof(l[2]), "UR %.0f %%", cl.ur);
        else snprintf(l[2], sizeof(l[2]), "UR: sem sensor");
        snprintf(l[3], sizeof(l[3]), "Chuva hoje %.1f mm", e.clima.chuvaMm);
    } else {
        snprintf(l[0], sizeof(l[0]), "WI-FI");
        snprintf(l[1], sizeof(l[1]), "%.21s", nomeRedeWifi());
        snprintf(l[2], sizeof(l[2]), "senha %.15s", senhaRedeWifi());
        snprintf(l[3], sizeof(l[3]), "192.168.4.1 v%s", versaoFirmware());
    }

    if (static_cast<int32_t>(mensagemAte_ - millis()) > 0) snprintf(l[3], sizeof(l[3]), "> %.20s", mensagem_);
    tela.clearBuffer();
    for (int i = 0; i < 4; ++i) tela.drawStr(0, 12 + i * 16, l[i]);
    tela.sendBuffer();
}
