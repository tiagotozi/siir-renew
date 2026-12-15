#include "radio_mesh.h"

#include "perfil.h"

using namespace siir::lora;

namespace {
const uint32_t SAUDE_MS = 600000;  // pergunta ao módulo se está vivo a cada 10 min
const uint8_t SAUDES_TOLERADAS = 3;
}  // namespace

void RadioMesh::iniciar(HardwareSerial& serial, int pinoRx, int pinoTx, int pinoLiga) {
    serial_ = &serial;
    pinoRx_ = pinoRx;
    pinoTx_ = pinoTx;
    pinoLiga_ = pinoLiga;
    if (pinoLiga_ >= 0) {
        pinMode(pinoLiga_, OUTPUT);
        digitalWrite(pinoLiga_, LOW);
    }
}

void RadioMesh::desligar() {
    if (serial_) serial_->end();
    // sem o pino em nível alto, o módulo desligado não é alimentado pela linha da serial
    if (pinoTx_ >= 0) {
        pinMode(pinoTx_, OUTPUT);
        digitalWrite(pinoTx_, LOW);
    }
    if (pinoLiga_ >= 0) digitalWrite(pinoLiga_, LOW);
    presente_ = false;
}

void RadioMesh::escrever(const uint8_t* q, size_t n) {
    serial_->write(q, n);
    serial_->flush();
}

bool RadioMesh::comando(uint16_t id, uint8_t cmd, const uint8_t* dados, size_t n, QuadroMesh& resp,
                        uint32_t esperaMs, void (*alimentar)()) {
    uint8_t q[MESH_MAX_QUADRO];
    const size_t nq = montarQuadroMesh(id, cmd, dados, n, q);
    if (!nq) return false;
    while (serial_->available()) serial_->read();
    leitor_.limpar();
    escrever(q, nq);
    const uint32_t ini = millis();
    while (millis() - ini < esperaMs) {
        while (serial_->available()) leitor_.byte(static_cast<uint8_t>(serial_->read()), millis());
        if (leitor_.quadro(millis(), resp) && resp.comando == cmd) {
            ultimaRespostaMs_ = millis();
            return true;
        }
        if (alimentar) alimentar();
        delay(2);
    }
    return false;
}

bool RadioMesh::leituraLocal(void (*alimentar)()) {
    const uint8_t zeros[3] = {0, 0, 0};
    QuadroMesh r;
    for (int t = 0; t < 3; ++t) {
        if (comando(0, MESH_LEITURA_LOCAL, zeros, 3, r, 1000, alimentar) && r.n >= 6) {
            idModulo_ = r.id;
            senha16_ = static_cast<uint16_t>(r.dados[0] | (r.dados[1] << 8));
            uid_ = (static_cast<uint32_t>(r.dados[2]) << 24) | (static_cast<uint32_t>(r.dados[3]) << 16) |
                   (static_cast<uint32_t>(r.dados[4]) << 8) | r.dados[5];
            return true;
        }
    }
    return false;
}

bool RadioMesh::configurar(uint16_t id, uint32_t senha, uint8_t perfil, bool mestre, void (*alimentar)()) {
    presente_ = false;
    reconfigurar_ = false;
    if (!serial_) return false;
    serial_->end();
    if (pinoLiga_ >= 0) {
        // corta e religa: começa sempre do mesmo estado
        digitalWrite(pinoLiga_, LOW);
        for (int i = 0; i < 50; ++i) {
            delay(10);
            if (alimentar) alimentar();
        }
        digitalWrite(pinoLiga_, HIGH);
    }
    serial_->setRxBufferSize(1024);
    serial_->begin(BAUD_MODULO, SERIAL_8N1, pinoRx_, pinoTx_);
    for (int i = 0; i < 100; ++i) {  // o módulo leva um tempo para partir
        delay(10);
        if (alimentar) alimentar();
    }
    if (!leituraLocal(alimentar)) {
        erro_ = "modulo nao responde";
        return false;
    }
    QuadroMesh r;
    if (idModulo_ != id) {
        // ID novo na malha: o módulo confere o número de série (UID) antes de aceitar
        const uint8_t cfg[12] = {0, 0, static_cast<uint8_t>(uid_ >> 24), static_cast<uint8_t>(uid_ >> 16),
                                 static_cast<uint8_t>(uid_ >> 8), static_cast<uint8_t>(uid_), 0, 0, 0, 0, 0, 0x04};
        if (!comando(id, MESH_ESCREVE_CONFIG, cfg, sizeof(cfg), r, 1500, alimentar) || !leituraLocal(alimentar) ||
            idModulo_ != id) {
            erro_ = "nao aceitou o ID";
            return false;
        }
    }
    if (senha16_ != static_cast<uint16_t>(senha & 0xFFFF)) {
        const uint8_t s[5] = {0x04, static_cast<uint8_t>(senha), static_cast<uint8_t>(senha >> 8),
                              static_cast<uint8_t>(senha >> 16), static_cast<uint8_t>(senha >> 24)};
        if (!comando(idModulo_, MESH_SENHA, s, sizeof(s), r, 1500, alimentar) || !leituraLocal(alimentar) ||
            senha16_ != static_cast<uint16_t>(senha & 0xFFFF)) {
            erro_ = "nao aceitou a senha da rede";
            return false;
        }
    }
    const PerfilRadio& p = perfilRadio(perfil);
    const uint8_t ler[3] = {0x00, 0x01, 0x00};
    if (!comando(idModulo_, MESH_PARAMETROS_RADIO, ler, sizeof(ler), r, 1000, alimentar) || r.n < 5) {
        erro_ = "nao leu o perfil de radio";
        return false;
    }
    if (r.dados[2] != p.bw || r.dados[3] != p.sf || r.dados[4] != p.cr) {
        const uint8_t esc[5] = {0x01, 0x14, p.bw, p.sf, p.cr};  // 20 dBm (máximo do módulo homologado)
        if (!comando(idModulo_, MESH_PARAMETROS_RADIO, esc, sizeof(esc), r, 1500, alimentar) || r.n < 5 ||
            r.dados[2] != p.bw || r.dados[3] != p.sf || r.dados[4] != p.cr) {
            erro_ = "nao aceitou o perfil de radio";
            return false;
        }
    }
    if (!mestre) {
        const uint8_t lerC[4] = {0x00, 0xFF, 0x00, 0x00};
        if (!comando(idModulo_, MESH_CLASSE, lerC, sizeof(lerC), r, 1000, alimentar) || r.n < 4) {
            erro_ = "nao leu a classe";
            return false;
        }
        if (r.dados[2] != 0x02) {
            const uint8_t escC[4] = {0x00, 0x02, 0x00, 0x00};  // classe C: sempre ouvindo e repetindo
            if (!comando(idModulo_, MESH_CLASSE, escC, sizeof(escC), r, 1500, alimentar) || r.n < 4 ||
                r.dados[2] != 0x02) {
                erro_ = "nao aceitou a classe C";
                return false;
            }
        }
    }
    presente_ = true;
    erro_ = "";
    saudesSemResposta_ = 0;
    ultimaSaudeMs_ = ultimaRespostaMs_ = millis();
    leitor_.limpar();
    return true;
}

bool RadioMesh::enviar(uint16_t destino, const uint8_t* dados, size_t n) {
    if (!presente_ || !serial_) return false;
    uint8_t q[MESH_MAX_QUADRO];
    const size_t nq = montarQuadroMesh(destino, MESH_APLICACAO_SIIR, dados, n, q);
    if (!nq) return false;
    serial_->write(q, nq);  // sem flush: o enlace já respeita o ritmo
    ++mandados_;
    return true;
}

void RadioMesh::atender(Enlace& enlace) {
    if (!presente_ || !serial_) return;
    const uint32_t agora = millis();
    while (serial_->available()) leitor_.byte(static_cast<uint8_t>(serial_->read()), millis());
    QuadroMesh q;
    while (leitor_.quadro(millis(), q)) {
        ultimaRespostaMs_ = millis();
        saudesSemResposta_ = 0;
        if (q.comando == MESH_APLICACAO_SIIR) {
            ++recebidos_;
            enlace.receber(q.id, q.dados, q.n, millis());
        }
    }
    // Saúde: uma leitura local de vez em quando (a resposta chega pelo fluxo normal acima).
    if (agora - ultimaSaudeMs_ >= SAUDE_MS && enlace.livre()) {
        ultimaSaudeMs_ = agora;
        if (agora - ultimaRespostaMs_ > SAUDE_MS) ++saudesSemResposta_;
        if (saudesSemResposta_ >= SAUDES_TOLERADAS) {
            reconfigurar_ = true;
            ++religamentos_;
            erro_ = "modulo parou de responder";
            return;
        }
        uint8_t qq[MESH_MAX_QUADRO];
        const uint8_t zeros[3] = {0, 0, 0};
        const size_t n = montarQuadroMesh(0, MESH_LEITURA_LOCAL, zeros, 3, qq);
        serial_->write(qq, n);
    }
}
