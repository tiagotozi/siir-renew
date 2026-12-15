// Transferência confiável de mensagens pelo LoRaMESH (independente do hardware).
//
// Uma mensagem (pedido, resposta ou evento) é cortada em fragmentos que cabem num comando de
// aplicação do módulo. O remetente manda uma rajada de até `janela` fragmentos e o último pede
// confirmação; o destinatário responde com o mapa do que chegou e o remetente reenvia só o
// que faltou, até 5 rodadas sem progresso. Cada quadro vai cifrado e autenticado (seguranca.h).
//
// O ritmo entre quadros acompanha o tempo no ar do perfil de rádio e cresce sozinho quando
// muitos fragmentos se perdem (malha com repetidores, interferência).
//
// Tudo é guiado por `tick(agoraMs)`: nada bloqueia, e os testes simulam o rádio e o relógio.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "aes128.h"
#include "lzss.h"
#include "seguranca.h"

namespace siir {
namespace lora {

static const size_t TAM_CAB_FRAGMENTO = 6;  // idMsg, índice, total, marcas, posição (2)
static const int MAX_FRAGMENTOS = 64;
static const size_t MAX_MENSAGEM = 12288;
static const uint8_t FRAG_COMPRIMIDO = 0x01;
static const uint8_t FRAG_PEDE_CONFIRMA = 0x02;
static const uint16_t ID_PONTE = 0;

struct ParametrosEnlace {
    uint16_t idLocal = 0;
    uint16_t rede = 0;
    uint8_t chave[16] = {0};
    size_t cargaMesh = 232;          // máximo do comando de aplicação no perfil de rádio
    uint32_t ritmoMs = 400;          // intervalo mínimo entre dois quadros enviados
    uint32_t esperaConfirmaMs = 3000;
    uint8_t janela = 8;              // fragmentos por rajada
    uint8_t maxRodadasSemProgresso = 6;
    uint8_t vagasRecepcao = 1;       // mensagens montadas ao mesmo tempo (uma por remetente)
    bool soDaPonte = false;          // controlador: aceita quadros só do ID 0
    bool conferirIdMesh = false;     // ponte: a origem cifrada tem de bater com o ID da malha
};

class Radio {
public:
    virtual ~Radio() {}
    // Manda os dados num comando de aplicação para o rádio `destinoMesh`.
    virtual bool enviar(uint16_t destinoMesh, const uint8_t* dados, size_t n) = 0;
};

class Ouvinte {
public:
    virtual ~Ouvinte() {}
    virtual void aoReceberMensagem(uint16_t origem, const uint8_t* dados, size_t n) = 0;
    virtual void aoReceberSinal(uint16_t origem, const uint8_t* dados, size_t n) {
        (void)origem;
        (void)dados;
        (void)n;
    }
    virtual void aoTerminarEnvio(uint16_t destino, bool ok) {
        (void)destino;
        (void)ok;
    }
    // Guarda (na memória não volátil) que os contadores até `ate` podem ter sido usados.
    virtual void reservarContador(uint32_t ate) { (void)ate; }
};

struct EstatisticasEnlace {
    uint32_t quadrosEnviados = 0;
    uint32_t quadrosRecebidos = 0;
    uint32_t recusadosChave = 0;     // etiqueta não confere (outra rede, chave errada, ruído)
    uint32_t recusadosRepetidos = 0; // contador já visto (reenvio de quadro gravado)
    uint32_t reenvios = 0;
    uint32_t mensagensEnviadas = 0;
    uint32_t mensagensFalhas = 0;
    uint32_t mensagensRecebidas = 0;
    uint32_t ultimoContatoMs = 0;
    uint16_t ultimoRemetente = 0;
};

class Enlace {
public:
    Enlace() {}
    ~Enlace();
    Enlace(const Enlace&) = delete;
    Enlace& operator=(const Enlace&) = delete;

    void configurar(const ParametrosEnlace& p, Radio* radio, Ouvinte* ouvinte, uint32_t contadorInicial);
    bool configurado() const { return radio_ != nullptr; }

    // Começa a mandar uma mensagem confiável (só uma por vez). false: ocupado ou grande demais.
    bool enviarMensagem(uint16_t destino, const uint8_t* dados, size_t n, bool comprimir = true);
    bool livre() const { return !envio_.ativo; }
    // Resumo sem confirmação: sai quando o rádio estiver livre (o último pedido vale).
    bool enviarSinal(uint16_t destino, const uint8_t* dados, size_t n);

    // Dados de um comando de aplicação SIIR recebido do rádio `idMesh`.
    void receber(uint16_t idMesh, const uint8_t* dados, size_t n, uint32_t agoraMs);
    void tick(uint32_t agoraMs);

    uint32_t contador() const { return contador_; }
    uint32_t ultimoContadorDe(uint16_t par) const;
    void restaurarJanela(uint16_t par, uint32_t ultimo);
    const EstatisticasEnlace& estatisticas() const { return est_; }
    uint32_t ritmoAtualMs() const { return ritmo_; }
    size_t dadosPorFragmento() const { return dadosPorFrag_; }

private:
    struct Envio {
        bool ativo = false;
        uint16_t destino = 0;
        uint8_t idMsg = 0;
        uint8_t marcas = 0;
        uint8_t total = 0;
        size_t tamanho = 0;
        uint64_t confirmados = 0;
        uint64_t enviados = 0;   // já saiu ao menos uma vez (para contar reenvios)
        uint8_t rodada[MAX_FRAGMENTOS];
        uint8_t nRodada = 0;
        uint8_t posRodada = 0;
        bool aguardando = false;
        uint32_t prazoMs = 0;
        uint8_t semProgresso = 0;
        uint8_t mandadosRodada = 0;
        bool sondar = false;     // sem resposta: manda um fragmento só, pedindo o mapa
    };
    struct Vaga {
        bool usada = false;
        uint16_t origem = 0;
        uint8_t idMsg = 0;
        uint8_t total = 0;
        uint8_t marcas = 0;
        uint64_t recebidos = 0;
        size_t tamanho = 0;   // conhecido quando chega o último fragmento
        uint32_t ultimoMs = 0;
        bool novidade = false;  // chegou fragmento depois da última confirmação
        uint8_t* buf = nullptr;
    };
    struct Par {
        uint16_t id = 0xFFFF;
        JanelaRepeticao janela;
        uint8_t ultimoEntregue = 0;
        bool temEntregue = false;
        uint32_t entregueMs = 0;
    };
    struct Confirmacao {
        bool pendente = false;
        uint16_t destino = 0;
        uint8_t idMsg = 0;
        uint8_t total = 0;
        uint64_t mapa = 0;
    };

    bool podeTransmitir(uint32_t agoraMs) const { return static_cast<int32_t>(agoraMs - proximoMs_) >= 0; }
    bool mandarQuadro(TipoQuadro tipo, uint16_t destino, const uint8_t* texto, size_t n, uint32_t agoraMs);
    void novaRodada();
    void mandarFragmento(uint8_t indice, bool pedeConfirma, uint32_t agoraMs);
    void tratarFragmento(uint16_t origem, const uint8_t* t, size_t n, uint32_t agoraMs);
    void tratarConfirma(uint16_t origem, const uint8_t* t, size_t n, uint32_t agoraMs);
    void terminarEnvio(bool ok);
    void pedirConfirma(uint16_t destino, uint8_t idMsg, uint8_t total, uint64_t mapa);
    Par* par(uint16_t id, bool criar);
    Vaga* vaga(uint16_t origem, uint8_t idMsg, uint32_t agoraMs);

    ParametrosEnlace p_;
    Aes128 aes_;
    Radio* radio_ = nullptr;
    Ouvinte* ouvinte_ = nullptr;
    uint32_t contador_ = 1;
    uint32_t reservado_ = 0;
    uint32_t proximoMs_ = 0;
    uint32_t ritmo_ = 400;
    size_t dadosPorFrag_ = 0;
    uint8_t proximoIdMsg_ = 1;

    Envio envio_;
    uint8_t* bufEnvio_ = nullptr;
    uint8_t* bufEntrega_ = nullptr;
    Vaga* vagas_ = nullptr;
    static const int MAX_PARES = 16;
    Par pares_[MAX_PARES];
    Confirmacao confirma_;
    bool sinalPendente_ = false;
    uint16_t sinalDestino_ = 0;
    uint8_t sinal_[256];
    size_t nSinal_ = 0;
    CompressorLzss* compressor_ = nullptr;
    EstatisticasEnlace est_;
};

}  // namespace lora
}  // namespace siir
