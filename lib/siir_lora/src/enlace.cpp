#include "enlace.h"

#include <string.h>

namespace siir {
namespace lora {

namespace {

inline uint64_t mascara(uint8_t total) { return total >= 64 ? ~0ULL : ((1ULL << total) - 1); }

int contarBits(uint64_t x) {
    int n = 0;
    while (x) {
        x &= x - 1;
        ++n;
    }
    return n;
}

const uint32_t VALIDADE_VAGA_MS = 60000;
const uint32_t LEMBRA_ENTREGUE_MS = 120000;
const uint32_t RESERVA_CONTADOR = 256;

}  // namespace

Enlace::~Enlace() {
    delete[] bufEnvio_;
    delete[] bufEntrega_;
    if (vagas_) {
        for (int i = 0; i < p_.vagasRecepcao; ++i) delete[] vagas_[i].buf;
        delete[] vagas_;
    }
    delete compressor_;
}

void Enlace::configurar(const ParametrosEnlace& p, Radio* radio, Ouvinte* ouvinte, uint32_t contadorInicial) {
    if (vagas_) {
        for (int i = 0; i < p_.vagasRecepcao; ++i) delete[] vagas_[i].buf;
        delete[] vagas_;
        vagas_ = nullptr;
    }
    p_ = p;
    if (p_.vagasRecepcao == 0) p_.vagasRecepcao = 1;
    if (p_.janela == 0 || p_.janela > MAX_FRAGMENTOS) p_.janela = 8;
    if (p_.cargaMesh > 232) p_.cargaMesh = 232;
    aes_.definirChave(p_.chave);
    radio_ = radio;
    ouvinte_ = ouvinte;
    ritmo_ = p_.ritmoMs;
    dadosPorFrag_ = p_.cargaMesh > TAM_SOBRECARGA + TAM_CAB_FRAGMENTO ? p_.cargaMesh - TAM_SOBRECARGA - TAM_CAB_FRAGMENTO : 1;
    if (!bufEnvio_) bufEnvio_ = new uint8_t[MAX_MENSAGEM];
    if (!bufEntrega_) bufEntrega_ = new uint8_t[MAX_MENSAGEM];
    if (!compressor_) compressor_ = new CompressorLzss();
    vagas_ = new Vaga[p_.vagasRecepcao];
    for (int i = 0; i < p_.vagasRecepcao; ++i) vagas_[i].buf = new uint8_t[MAX_MENSAGEM];
    for (int i = 0; i < MAX_PARES; ++i) pares_[i] = Par();
    envio_ = Envio();
    confirma_ = Confirmacao();
    sinalPendente_ = false;
    contador_ = contadorInicial ? contadorInicial : 1;
    reservado_ = contador_ + RESERVA_CONTADOR;
    if (ouvinte_) ouvinte_->reservarContador(reservado_);
}

Enlace::Par* Enlace::par(uint16_t id, bool criar) {
    for (int i = 0; i < MAX_PARES; ++i)
        if (pares_[i].id == id) return &pares_[i];
    if (!criar) return nullptr;
    for (int i = 0; i < MAX_PARES; ++i)
        if (pares_[i].id == 0xFFFF) {
            pares_[i].id = id;
            return &pares_[i];
        }
    return nullptr;
}

uint32_t Enlace::ultimoContadorDe(uint16_t id) const {
    for (int i = 0; i < MAX_PARES; ++i)
        if (pares_[i].id == id) return pares_[i].janela.ultimo();
    return 0;
}

void Enlace::restaurarJanela(uint16_t id, uint32_t ultimo) {
    Par* p = par(id, true);
    if (p) p->janela.reiniciar(ultimo);
}

bool Enlace::mandarQuadro(TipoQuadro tipo, uint16_t destino, const uint8_t* texto, size_t n, uint32_t agoraMs) {
    Cabecalho c;
    c.tipo = tipo;
    c.rede = p_.rede;
    c.origem = p_.idLocal;
    c.destino = destino;
    c.contador = contador_++;
    if (contador_ >= reservado_) {
        reservado_ = contador_ + RESERVA_CONTADOR;
        if (ouvinte_) ouvinte_->reservarContador(reservado_);
    }
    uint8_t q[232];
    const size_t nq = selarQuadro(aes_, c, texto, n, q, p_.cargaMesh);
    if (!nq) return false;
    const bool ok = radio_->enviar(destino, q, nq);
    ++est_.quadrosEnviados;
    // pausa proporcional ao tamanho: quadros curtos (confirmações) ocupam menos o ar
    uint32_t pausa = static_cast<uint32_t>(static_cast<uint64_t>(ritmo_) * (nq + 20) / (p_.cargaMesh + 20));
    if (pausa < 60) pausa = 60;
    proximoMs_ = agoraMs + pausa;
    return ok;
}

bool Enlace::enviarMensagem(uint16_t destino, const uint8_t* dados, size_t n, bool comprimir) {
    if (!radio_ || envio_.ativo || n > MAX_MENSAGEM) return false;
    size_t tam = 0;
    uint8_t marcas = 0;
    if (comprimir && n > 160) {
        tam = compressor_->comprimir(dados, n, bufEnvio_, MAX_MENSAGEM);
        if (tam && tam * 10 < n * 9) marcas = FRAG_COMPRIMIDO;
        else tam = 0;
    }
    if (!marcas) {
        memcpy(bufEnvio_, dados, n);
        tam = n;
    }
    const size_t total = tam == 0 ? 1 : (tam + dadosPorFrag_ - 1) / dadosPorFrag_;
    if (total > MAX_FRAGMENTOS) return false;
    envio_ = Envio();
    envio_.ativo = true;
    envio_.destino = destino;
    envio_.idMsg = proximoIdMsg_++;
    if (proximoIdMsg_ == 0) proximoIdMsg_ = 1;
    envio_.marcas = marcas;
    envio_.total = static_cast<uint8_t>(total);
    envio_.tamanho = tam;
    novaRodada();
    return true;
}

bool Enlace::enviarSinal(uint16_t destino, const uint8_t* dados, size_t n) {
    if (!radio_ || n > sizeof(sinal_) || n + TAM_SOBRECARGA > p_.cargaMesh) return false;
    memcpy(sinal_, dados, n);
    nSinal_ = n;
    sinalDestino_ = destino;
    sinalPendente_ = true;
    return true;
}

void Enlace::novaRodada() {
    envio_.nRodada = 0;
    envio_.posRodada = 0;
    envio_.aguardando = false;
    envio_.mandadosRodada = 0;
    const uint8_t limite = envio_.sondar ? 1 : p_.janela;
    for (uint8_t i = 0; i < envio_.total && envio_.nRodada < limite; ++i)
        if (!(envio_.confirmados & (1ULL << i))) envio_.rodada[envio_.nRodada++] = i;
}

void Enlace::mandarFragmento(uint8_t indice, bool pedeConfirma, uint32_t agoraMs) {
    uint8_t t[232];
    const size_t pos = static_cast<size_t>(indice) * dadosPorFrag_;
    size_t nd = envio_.tamanho > pos ? envio_.tamanho - pos : 0;
    if (nd > dadosPorFrag_) nd = dadosPorFrag_;
    t[0] = envio_.idMsg;
    t[1] = indice;
    t[2] = envio_.total;
    t[3] = static_cast<uint8_t>(envio_.marcas | (pedeConfirma ? FRAG_PEDE_CONFIRMA : 0));
    t[4] = static_cast<uint8_t>(pos);
    t[5] = static_cast<uint8_t>(pos >> 8);
    if (nd) memcpy(&t[TAM_CAB_FRAGMENTO], &bufEnvio_[pos], nd);
    if (envio_.enviados & (1ULL << indice)) ++est_.reenvios;
    envio_.enviados |= 1ULL << indice;
    mandarQuadro(TipoQuadro::Fragmento, envio_.destino, t, TAM_CAB_FRAGMENTO + nd, agoraMs);
    ++envio_.mandadosRodada;
}

void Enlace::pedirConfirma(uint16_t destino, uint8_t idMsg, uint8_t total, uint64_t mapa) {
    confirma_.pendente = true;
    confirma_.destino = destino;
    confirma_.idMsg = idMsg;
    confirma_.total = total;
    confirma_.mapa = mapa;
}

void Enlace::terminarEnvio(bool ok) {
    const uint16_t destino = envio_.destino;
    envio_.ativo = false;
    if (ok) ++est_.mensagensEnviadas;
    else ++est_.mensagensFalhas;
    if (ouvinte_) ouvinte_->aoTerminarEnvio(destino, ok);
}

void Enlace::tick(uint32_t agoraMs) {
    if (!radio_) return;
    for (int i = 0; i < p_.vagasRecepcao; ++i) {
        Vaga& v = vagas_[i];
        if (!v.usada) continue;
        if (agoraMs - v.ultimoMs > VALIDADE_VAGA_MS) {
            v.usada = false;
        } else if (v.novidade && !confirma_.pendente && agoraMs - v.ultimoMs > p_.esperaConfirmaMs / 2) {
            // o fragmento que pedia confirmação se perdeu: confirma o que chegou antes que o
            // remetente desista da rodada inteira
            pedirConfirma(v.origem, v.idMsg, v.total, v.recebidos);
            v.novidade = false;
        }
    }

    if (envio_.ativo && envio_.aguardando && static_cast<int32_t>(agoraMs - envio_.prazoMs) >= 0) {
        // nenhuma confirmação: perdeu-se a rajada ou a resposta
        if (++envio_.semProgresso >= p_.maxRodadasSemProgresso) {
            terminarEnvio(false);
        } else {
            ritmo_ = ritmo_ * 3 / 2 > p_.ritmoMs * 4 ? p_.ritmoMs * 4 : ritmo_ * 3 / 2;
            envio_.sondar = true;  // pergunta o que chegou antes de mandar tudo de novo
            novaRodada();
        }
    }
    if (!podeTransmitir(agoraMs)) return;
    if (confirma_.pendente) {
        uint8_t t[10];
        t[0] = confirma_.idMsg;
        t[1] = confirma_.total;
        for (int i = 0; i < 8; ++i) t[2 + i] = static_cast<uint8_t>(confirma_.mapa >> (8 * i));
        confirma_.pendente = false;
        mandarQuadro(TipoQuadro::Confirma, confirma_.destino, t, sizeof(t), agoraMs);
        return;
    }
    if (envio_.ativo && !envio_.aguardando && envio_.posRodada < envio_.nRodada) {
        const bool ultimo = envio_.posRodada + 1 == envio_.nRodada;
        mandarFragmento(envio_.rodada[envio_.posRodada++], ultimo, agoraMs);
        if (ultimo) {
            envio_.aguardando = true;
            envio_.prazoMs = proximoMs_ + p_.esperaConfirmaMs;
        }
        return;
    }
    if (sinalPendente_) {
        sinalPendente_ = false;
        mandarQuadro(TipoQuadro::Sinal, sinalDestino_, sinal_, nSinal_, agoraMs);
    }
}

void Enlace::receber(uint16_t idMesh, const uint8_t* dados, size_t n, uint32_t agoraMs) {
    if (!radio_) return;
    Cabecalho c;
    if (!lerCabecalho(dados, n, c) || n > 232) return;
    if (c.rede != p_.rede || c.destino != p_.idLocal) return;
    if (p_.soDaPonte && c.origem != ID_PONTE) return;
    if (p_.conferirIdMesh && idMesh != c.origem) return;
    Par* pr = par(c.origem, true);
    if (!pr) return;
    uint8_t t[232];
    size_t nt = 0;
    if (!abrirQuadro(aes_, dados, n, c, t, nt)) {
        ++est_.recusadosChave;
        return;
    }
    if (!pr->janela.aceitar(c.contador)) {
        ++est_.recusadosRepetidos;
        return;
    }
    ++est_.quadrosRecebidos;
    est_.ultimoContatoMs = agoraMs;
    est_.ultimoRemetente = c.origem;
    switch (c.tipo) {
        case TipoQuadro::Sinal:
            if (ouvinte_) ouvinte_->aoReceberSinal(c.origem, t, nt);
            break;
        case TipoQuadro::Fragmento:
            tratarFragmento(c.origem, t, nt, agoraMs);
            break;
        case TipoQuadro::Confirma:
            tratarConfirma(c.origem, t, nt, agoraMs);
            break;
    }
}

Enlace::Vaga* Enlace::vaga(uint16_t origem, uint8_t idMsg, uint32_t agoraMs) {
    Vaga* livre = nullptr;
    Vaga* antiga = nullptr;
    for (int i = 0; i < p_.vagasRecepcao; ++i) {
        Vaga& v = vagas_[i];
        if (v.usada && v.origem == origem) {
            if (v.idMsg != idMsg) {
                // o remetente desistiu da mensagem anterior e começou outra
                v.usada = false;
                livre = &v;
                break;
            }
            return &v;
        }
        if (!v.usada && !livre) livre = &v;
        if (v.usada && (!antiga || agoraMs - v.ultimoMs > agoraMs - antiga->ultimoMs)) antiga = &v;
    }
    Vaga* v = livre ? livre : antiga;
    if (!v) return nullptr;
    v->usada = true;
    v->origem = origem;
    v->idMsg = idMsg;
    v->total = 0;
    v->marcas = 0;
    v->recebidos = 0;
    v->tamanho = 0;
    v->ultimoMs = agoraMs;
    return v;
}

void Enlace::tratarFragmento(uint16_t origem, const uint8_t* t, size_t n, uint32_t agoraMs) {
    if (n < TAM_CAB_FRAGMENTO) return;
    const uint8_t idMsg = t[0], indice = t[1], total = t[2], marcas = t[3];
    const size_t pos = static_cast<size_t>(t[4] | (t[5] << 8));
    const size_t nd = n - TAM_CAB_FRAGMENTO;
    if (total == 0 || total > MAX_FRAGMENTOS || indice >= total || pos + nd > MAX_MENSAGEM) return;
    Par* pr = par(origem, false);
    if (pr && pr->temEntregue && pr->ultimoEntregue == idMsg && agoraMs - pr->entregueMs < LEMBRA_ENTREGUE_MS) {
        // repetição de uma mensagem já entregue: a confirmação se perdeu
        pedirConfirma(origem, idMsg, total, mascara(total));
        return;
    }
    Vaga* v = vaga(origem, idMsg, agoraMs);
    if (!v) return;
    if (v->total && v->total != total) {
        v->recebidos = 0;
        v->tamanho = 0;
    }
    v->total = total;
    v->marcas = static_cast<uint8_t>(marcas & FRAG_COMPRIMIDO);
    v->ultimoMs = agoraMs;
    if (nd) memcpy(&v->buf[pos], &t[TAM_CAB_FRAGMENTO], nd);
    v->recebidos |= 1ULL << indice;
    if (indice == total - 1) v->tamanho = pos + nd;
    if (v->recebidos == mascara(total)) {
        const uint8_t* msg = v->buf;
        size_t tam = v->tamanho;
        bool ok = true;
        if (v->marcas & FRAG_COMPRIMIDO) {
            tam = descomprimirLzss(v->buf, v->tamanho, bufEntrega_, MAX_MENSAGEM);
            msg = bufEntrega_;
            ok = tam > 0 || (v->tamanho == 2);
        } else if (tam) {
            memcpy(bufEntrega_, v->buf, tam);
            msg = bufEntrega_;
        }
        v->usada = false;
        pedirConfirma(origem, idMsg, total, mascara(total));
        if (!ok) return;
        if (pr) {
            pr->ultimoEntregue = idMsg;
            pr->temEntregue = true;
            pr->entregueMs = agoraMs;
        }
        ++est_.mensagensRecebidas;
        if (ouvinte_) ouvinte_->aoReceberMensagem(origem, msg, tam);
        return;
    }
    if (marcas & FRAG_PEDE_CONFIRMA) {
        pedirConfirma(origem, idMsg, total, v->recebidos);
        v->novidade = false;
    } else {
        v->novidade = true;
    }
}

void Enlace::tratarConfirma(uint16_t origem, const uint8_t* t, size_t n, uint32_t agoraMs) {
    (void)agoraMs;
    if (!envio_.ativo || origem != envio_.destino || n < 10 || t[0] != envio_.idMsg) return;
    uint64_t mapa = 0;
    for (int i = 0; i < 8; ++i) mapa |= static_cast<uint64_t>(t[2 + i]) << (8 * i);
    mapa &= mascara(envio_.total);
    const uint64_t novos = mapa & ~envio_.confirmados;
    envio_.confirmados |= mapa;
    const bool eraSonda = envio_.sondar;
    envio_.sondar = false;
    if (envio_.confirmados == mascara(envio_.total)) {
        if (ritmo_ > p_.ritmoMs) ritmo_ = ritmo_ * 4 / 5 < p_.ritmoMs ? p_.ritmoMs : ritmo_ * 4 / 5;
        terminarEnvio(true);
        return;
    }
    if (!envio_.aguardando) return;  // confirmação no meio da rajada: só atualiza o mapa
    const int chegaram = contarBits(novos);
    const int perdidos = envio_.mandadosRodada - chegaram;
    if (chegaram == 0 && !eraSonda) {
        if (++envio_.semProgresso >= p_.maxRodadasSemProgresso) {
            terminarEnvio(false);
            return;
        }
    } else {
        envio_.semProgresso = 0;  // a sonda respondida conta como progresso: há enlace
    }
    if (!eraSonda && perdidos * 4 > envio_.mandadosRodada) {
        ritmo_ = ritmo_ * 3 / 2 > p_.ritmoMs * 4 ? p_.ritmoMs * 4 : ritmo_ * 3 / 2;
    } else if (perdidos <= 0 && ritmo_ > p_.ritmoMs) {
        ritmo_ = ritmo_ * 4 / 5 < p_.ritmoMs ? p_.ritmoMs : ritmo_ * 4 / 5;
    }
    novaRodada();
}

}  // namespace lora
}  // namespace siir
