// Testes do enlace LoRa (lib/siir_lora): cifra, quadros do LoRaMESH, compressão, código de
// pareamento e a transferência confiável com perdas, repetições e chave errada.
//
// No PC:  pio test -e native -f test_lora
#include <unity.h>

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "aes128.h"
#include "ccm.h"
#include "codigo_rede.h"
#include "enlace.h"
#include "lzss.h"
#include "mensagens.h"
#include "mesh.h"
#include "perfil.h"
#include "seguranca.h"
#include "sinal.h"
#include "topico.h"

using namespace siir::lora;

void setUp() {}
void tearDown() {}

static std::vector<uint8_t> hex(const char* h) {
    std::vector<uint8_t> v;
    unsigned x;
    while (*h) {
        while (*h == ' ') ++h;
        if (!*h) break;
        sscanf(h, "%2x", &x);
        v.push_back(static_cast<uint8_t>(x));
        h += 2;
    }
    return v;
}

// ------------------------------------------------------------------ cifra

void test_aes_fips197() {
    uint8_t k[16], p[16], c[16];
    for (int i = 0; i < 16; ++i) k[i] = static_cast<uint8_t>(i);
    std::vector<uint8_t> pt = hex("00112233445566778899aabbccddeeff");
    memcpy(p, pt.data(), 16);
    Aes128 aes(k);
    aes.cifrar(p, c);
    std::vector<uint8_t> esperado = hex("69c4e0d86a7b0430d8cdb78070b4c55a");
    TEST_ASSERT_EQUAL_HEX8_ARRAY(esperado.data(), c, 16);
}

void test_ccm_rfc3610_vetor1() {
    uint8_t k[16];
    for (int i = 0; i < 16; ++i) k[i] = static_cast<uint8_t>(0xC0 + i);
    Aes128 aes(k);
    std::vector<uint8_t> nonce = hex("00000003020100A0A1A2A3A4A5");
    uint8_t aad[8], msg[23], cifra[23], tag[8];
    for (int i = 0; i < 8; ++i) aad[i] = static_cast<uint8_t>(i);
    for (int i = 0; i < 23; ++i) msg[i] = static_cast<uint8_t>(8 + i);
    ccmCifrar(aes, nonce.data(), aad, 8, msg, 23, cifra, tag);
    std::vector<uint8_t> esp = hex("588C979A61C663D2F066D0C2C0F989806D5F6B61DAC384 17E8D12CFDF926E0");
    TEST_ASSERT_EQUAL_HEX8_ARRAY(esp.data(), cifra, 23);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(esp.data() + 23, tag, 8);
    uint8_t volta[23];
    TEST_ASSERT_TRUE(ccmDecifrar(aes, nonce.data(), aad, 8, cifra, 23, tag, volta));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(msg, volta, 23);
}

void test_ccm_vetor_proprio_e_adulteracao() {
    // conferido com a biblioteca "cryptography" do Python (AESCCM, etiqueta de 8 bytes)
    std::vector<uint8_t> k = hex("2b7e151628aed2a6abf7158809cf4f3c");
    Aes128 aes(k.data());
    std::vector<uint8_t> nonce = hex("34120100000005000000000100");
    std::vector<uint8_t> aad = hex("2134120100000005000000");
    const char* texto = "{\"acao\":\"parar\",\"setor\":3,\"minutos\":12.5}";
    const size_t n = strlen(texto);
    std::vector<uint8_t> esp = hex(
        "4fb1fcdfa76dd5ff8d541323dd6da0e3555002ebecd2ad119694368b7daf63453ac69e70c409fc178ea913379cd69b6eb6");
    std::vector<uint8_t> cifra(n);
    uint8_t tag[8];
    ccmCifrar(aes, nonce.data(), aad.data(), aad.size(), reinterpret_cast<const uint8_t*>(texto), n, cifra.data(), tag);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(esp.data(), cifra.data(), n);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(esp.data() + n, tag, 8);

    std::vector<uint8_t> volta(n);
    cifra[3] ^= 0x01;  // um bit trocado no texto cifrado
    TEST_ASSERT_FALSE(ccmDecifrar(aes, nonce.data(), aad.data(), aad.size(), cifra.data(), n, tag, volta.data()));
    cifra[3] ^= 0x01;
    aad[5] ^= 0x01;  // cabeçalho alterado (outro destino)
    TEST_ASSERT_FALSE(ccmDecifrar(aes, nonce.data(), aad.data(), aad.size(), cifra.data(), n, tag, volta.data()));
    aad[5] ^= 0x01;
    TEST_ASSERT_TRUE(ccmDecifrar(aes, nonce.data(), aad.data(), aad.size(), cifra.data(), n, tag, volta.data()));
    TEST_ASSERT_EQUAL_MEMORY(texto, volta.data(), n);

    uint8_t tagVazia[8];
    ccmCifrar(aes, nonce.data(), aad.data(), aad.size(), nullptr, 0, nullptr, tagVazia);
    std::vector<uint8_t> espVazia = hex("4e13f5455a3e6a72");
    TEST_ASSERT_EQUAL_HEX8_ARRAY(espVazia.data(), tagVazia, 8);
}

// ------------------------------------------------------------------ LoRaMESH

void test_crc_dos_exemplos_do_manual() {
    std::vector<uint8_t> a = hex("06 00 CD 04 4E 61 BC 00 4E A1");  // senha 12345678 no ID 6
    TEST_ASSERT_EQUAL_HEX16(0xA14E, crcMesh(a.data(), 8));
    uint8_t q[MESH_MAX_QUADRO];
    const uint8_t dados[] = {0x04, 0x4E, 0x61, 0xBC, 0x00};
    TEST_ASSERT_EQUAL(10, montarQuadroMesh(6, 0xCD, dados, 5, q));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(a.data(), q, 10);
}

void test_leitor_mesh_pausas_e_quadros_colados() {
    LeitorMesh l(10);
    uint8_t q1[MESH_MAX_QUADRO], q2[MESH_MAX_QUADRO];
    const uint8_t d1[] = {1, 2, 3, 4};
    const uint8_t d2[] = {9, 8, 7};
    const size_t n1 = montarQuadroMesh(5, MESH_APLICACAO_SIIR, d1, 4, q1);
    const size_t n2 = montarQuadroMesh(0, 0xE2, d2, 3, q2);
    QuadroMesh r;
    uint32_t t = 1000;
    for (size_t i = 0; i < n1; ++i) l.byte(q1[i], t++);
    TEST_ASSERT_FALSE(l.quadro(t + 2, r));  // linha ainda não parou
    TEST_ASSERT_TRUE(l.quadro(t + 12, r));
    TEST_ASSERT_EQUAL(5, r.id);
    TEST_ASSERT_EQUAL_HEX8(MESH_APLICACAO_SIIR, r.comando);
    TEST_ASSERT_EQUAL(4, r.n);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(d1, r.dados, 4);
    // dois quadros sem pausa entre eles
    t += 100;
    for (size_t i = 0; i < n1; ++i) l.byte(q1[i], t++);
    for (size_t i = 0; i < n2; ++i) l.byte(q2[i], t++);
    TEST_ASSERT_TRUE(l.quadro(t + 20, r));
    TEST_ASSERT_EQUAL(5, r.id);
    TEST_ASSERT_TRUE(l.quadro(t + 21, r));
    TEST_ASSERT_EQUAL(0, r.id);
    TEST_ASSERT_EQUAL_HEX8(0xE2, r.comando);
    // ruído: descartado
    t += 100;
    for (int i = 0; i < 7; ++i) l.byte(static_cast<uint8_t>(i * 37), t++);
    TEST_ASSERT_FALSE(l.quadro(t + 20, r));
    TEST_ASSERT_TRUE(l.descartados() >= 1);
}

// ------------------------------------------------------------------ quadro seguro

void test_quadro_seguro_e_janela() {
    uint8_t k[16];
    for (int i = 0; i < 16; ++i) k[i] = static_cast<uint8_t>(i * 7 + 1);
    Aes128 aes(k);
    Cabecalho c;
    c.tipo = TipoQuadro::Fragmento;
    c.rede = 0x1234;
    c.origem = 0;
    c.destino = 5;
    c.contador = 77;
    const char* texto = "pedido de teste";
    uint8_t q[232], t[232];
    const size_t n = selarQuadro(aes, c, reinterpret_cast<const uint8_t*>(texto), strlen(texto), q, sizeof(q));
    TEST_ASSERT_EQUAL(strlen(texto) + TAM_SOBRECARGA, n);
    Cabecalho r;
    size_t nt = 0;
    TEST_ASSERT_TRUE(abrirQuadro(aes, q, n, r, t, nt));
    TEST_ASSERT_EQUAL(5, r.destino);
    TEST_ASSERT_EQUAL(77, r.contador);
    TEST_ASSERT_EQUAL_MEMORY(texto, t, nt);
    q[6] ^= 0x01;  // mudar o destino no caminho
    TEST_ASSERT_FALSE(abrirQuadro(aes, q, n, r, t, nt));
    q[6] ^= 0x01;
    uint8_t outra[16] = {0};
    Aes128 aesOutra(outra);
    TEST_ASSERT_FALSE(abrirQuadro(aesOutra, q, n, r, t, nt));

    JanelaRepeticao j;
    TEST_ASSERT_TRUE(j.aceitar(10));
    TEST_ASSERT_FALSE(j.aceitar(10));   // repetido
    TEST_ASSERT_TRUE(j.aceitar(12));
    TEST_ASSERT_TRUE(j.aceitar(11));    // atrasado, ainda não visto
    TEST_ASSERT_FALSE(j.aceitar(11));
    TEST_ASSERT_TRUE(j.aceitar(44));    // salto de 32
    TEST_ASSERT_FALSE(j.aceitar(12));   // 32 atrás e já visto
    TEST_ASSERT_FALSE(j.aceitar(11));   // fora da janela
    TEST_ASSERT_TRUE(j.aceitar(13));    // 31 atrás, nunca visto
    j.reiniciar(1000);                  // depois de reiniciar, vale o último guardado
    TEST_ASSERT_FALSE(j.aceitar(999));
    TEST_ASSERT_TRUE(j.aceitar(1001));
}

// ------------------------------------------------------------------ compressão

static std::string jsonExemplo() {
    std::string s = "{\"setores\":[";
    for (int i = 0; i < 24; ++i) {
        char b[260];
        snprintf(b, sizeof(b),
                 "%s{\"indice\":%d,\"nome\":\"Setor %d\",\"ativo\":true,\"modo\":\"gatilho\",\"tempoMaximoMin\":%d,"
                 "\"laa\":%.2f,\"cta\":42.10,\"cra\":21.05,\"intensidadeMmH\":3.21,\"diasDesdeIrrigacao\":%d}",
                 i ? "," : "", i, i + 1, 60 + i, 20.5 + i, i % 4);
        s += b;
    }
    return s + "]}";
}

void test_lzss_ida_e_volta() {
    static CompressorLzss comp;
    static uint8_t c[16384], d[16384];
    const std::string js = jsonExemplo();
    size_t nc = comp.comprimir(reinterpret_cast<const uint8_t*>(js.data()), js.size(), c, sizeof(c));
    TEST_ASSERT_TRUE(nc > 0);
    TEST_ASSERT_TRUE_MESSAGE(nc * 2 < js.size(), "JSON deveria cair a menos da metade");
    TEST_ASSERT_EQUAL(js.size(), descomprimirLzss(c, nc, d, sizeof(d)));
    TEST_ASSERT_EQUAL_MEMORY(js.data(), d, js.size());

    // dados aleatórios (não comprimem) e repetitivos, de vários tamanhos
    uint32_t x = 12345;
    for (size_t n : {0u, 1u, 2u, 3u, 50u, 700u, 5000u}) {
        std::vector<uint8_t> a(n), r(n);
        for (size_t i = 0; i < n; ++i) {
            x = x * 1103515245u + 12345u;
            a[i] = static_cast<uint8_t>(x >> 24);
        }
        nc = comp.comprimir(a.data(), n, c, sizeof(c));
        TEST_ASSERT_TRUE(nc > 0);
        TEST_ASSERT_EQUAL(n, descomprimirLzss(c, nc, d, sizeof(d)));
        if (n) TEST_ASSERT_EQUAL_MEMORY(a.data(), d, n);
        for (size_t i = 0; i < n; ++i) a[i] = static_cast<uint8_t>("abcabcabd"[i % 9]);
        nc = comp.comprimir(a.data(), n, c, sizeof(c));
        TEST_ASSERT_EQUAL(n, descomprimirLzss(c, nc, d, sizeof(d)));
        if (n) TEST_ASSERT_EQUAL_MEMORY(a.data(), d, n);
    }
    // dados truncados ou que não cabem: recusados
    nc = comp.comprimir(reinterpret_cast<const uint8_t*>(js.data()), js.size(), c, sizeof(c));
    TEST_ASSERT_EQUAL(0, descomprimirLzss(c, nc - 1, d, sizeof(d)));
    TEST_ASSERT_EQUAL(0, descomprimirLzss(c, nc, d, js.size() - 1));
    TEST_ASSERT_EQUAL(0, comp.comprimir(reinterpret_cast<const uint8_t*>(js.data()), js.size(), c, 40));
}

// ------------------------------------------------------------------ sinal, código, perfis

void test_sinal_codigo_e_perfis() {
    Sinal s;
    s.versao[0] = 0;
    s.versao[1] = 6;
    s.versao[2] = 1;
    s.estadoFila = 1;
    s.setor = 3;
    s.fase = 2;
    s.restanteMin = 315;
    s.pressaoDeciBar = 23;
    s.alarmes = 0x80000021u;
    s.versaoCadastro = 0xDEADBEEFu;
    s.epoch = 1765800000u;
    s.marcas = SINAL_RELOGIO_OK | SINAL_BOMBA;
    strcpy(s.nome, "Sitio Boa Vista");
    uint8_t b[128];
    const size_t n = codificarSinal(s, b, sizeof(b));
    Sinal r;
    TEST_ASSERT_TRUE(decodificarSinal(b, n, r));
    TEST_ASSERT_EQUAL(315, r.restanteMin);
    TEST_ASSERT_EQUAL_HEX32(0x80000021u, r.alarmes);
    TEST_ASSERT_EQUAL_HEX32(0xDEADBEEFu, r.versaoCadastro);
    TEST_ASSERT_EQUAL(1765800000u, r.epoch);
    TEST_ASSERT_EQUAL_STRING("Sitio Boa Vista", r.nome);
    TEST_ASSERT_EQUAL(26, codificarSinal(s, b, 26));  // nome cortado para caber
    TEST_ASSERT_TRUE(decodificarSinal(b, 26, r));
    TEST_ASSERT_EQUAL_STRING("Siti", r.nome);

    DadosRede d;
    d.rede = 0xBEEF;
    d.senhaMesh = 12345678;
    d.perfil = 2;
    for (int i = 0; i < 16; ++i) d.chave[i] = static_cast<uint8_t>(0xA0 + i);
    char cod[TAM_CODIGO_REDE];
    TEST_ASSERT_TRUE(gerarCodigoRede(d, cod, sizeof(cod)) > 40);
    TEST_ASSERT_EQUAL_STRING_LEN("SIIR-", cod, 5);
    DadosRede v;
    TEST_ASSERT_TRUE(lerCodigoRede(cod, v));
    TEST_ASSERT_EQUAL_HEX16(0xBEEF, v.rede);
    TEST_ASSERT_EQUAL(12345678u, v.senhaMesh);
    TEST_ASSERT_EQUAL(2, v.perfil);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(d.chave, v.chave, 16);
    // colado em minúsculas, sem traços, com espaços: vale; com um caractere trocado: não
    std::string solto;
    for (const char* p = cod; *p; ++p)
        if (*p != '-') solto += static_cast<char>(*p >= 'A' && *p <= 'Z' ? *p - 'A' + 'a' : *p);
    solto = "  " + solto + " \n";
    TEST_ASSERT_TRUE(lerCodigoRede(solto.c_str(), v));
    std::string errado(cod);
    errado[10] = errado[10] == 'A' ? 'B' : 'A';
    TEST_ASSERT_FALSE(lerCodigoRede(errado.c_str(), v));
    TEST_ASSERT_FALSE(lerCodigoRede("SIIR-123", v));

    // tempo no ar: perto do calculado à mão e crescente com o alcance
    const uint32_t r0 = tempoNoArMs(perfilRadio(0), 232), r1 = tempoNoArMs(perfilRadio(1), 232);
    TEST_ASSERT_TRUE(r0 > 80 && r0 < 120);
    TEST_ASSERT_TRUE(r1 > 270 && r1 < 340);
    TEST_ASSERT_TRUE(ritmoEnvioMs(perfilRadio(0)) < ritmoEnvioMs(perfilRadio(1)));
    TEST_ASSERT_TRUE(ritmoEnvioMs(perfilRadio(1)) < ritmoEnvioMs(perfilRadio(2)));
    TEST_ASSERT_TRUE(ritmoEnvioMs(perfilRadio(2)) < ritmoEnvioMs(perfilRadio(3)));
    TEST_ASSERT_EQUAL(136, perfilRadio(3).carga);
}

// ------------------------------------------------------------------ enlace com rádio simulado

struct Quadro {
    uint16_t de, para;
    std::vector<uint8_t> dados;
    uint32_t entregaMs;
};

struct Canal {
    std::vector<Quadro> fila;
    uint32_t sorte = 1;
    int perdaPorCento = 0;
    bool gravar = false;
    std::vector<Quadro> gravados;
    int perdidos = 0;
    bool perde() {
        sorte = sorte * 1664525u + 1013904223u;
        return static_cast<int>((sorte >> 16) % 100) < perdaPorCento;
    }
};

struct RadioSim : Radio {
    Canal* canal;
    uint16_t id;
    uint32_t* relogio;
    bool enviar(uint16_t destino, const uint8_t* d, size_t n) override {
        Quadro q{id, destino, std::vector<uint8_t>(d, d + n), *relogio + 150};
        if (canal->gravar) canal->gravados.push_back(q);
        if (canal->perde()) {
            ++canal->perdidos;
            return true;
        }
        canal->fila.push_back(q);
        return true;
    }
};

struct OuvinteSim : Ouvinte {
    std::vector<std::vector<uint8_t>> mensagens;
    std::vector<std::vector<uint8_t>> sinais;
    int terminouOk = 0, terminouFalha = 0;
    uint32_t reservado = 0;
    Enlace* responderCom = nullptr;  // controlador: responde a cada pedido
    void aoReceberMensagem(uint16_t origem, const uint8_t* d, size_t n) override {
        mensagens.emplace_back(d, d + n);
        if (responderCom) {
            std::string r = "resposta:" + std::string(reinterpret_cast<const char*>(d), n > 20 ? 20 : n);
            responderCom->enviarMensagem(origem, reinterpret_cast<const uint8_t*>(r.data()), r.size());
        }
    }
    void aoReceberSinal(uint16_t, const uint8_t* d, size_t n) override { sinais.emplace_back(d, d + n); }
    void aoTerminarEnvio(uint16_t, bool ok) override { (ok ? terminouOk : terminouFalha)++; }
    void reservarContador(uint32_t ate) override { reservado = ate; }
};

struct Cenario {
    uint32_t agora = 1000;
    Canal canal;
    RadioSim rPonte, rCtrl;
    OuvinteSim oPonte, oCtrl;
    Enlace ponte, ctrl;
    ParametrosEnlace base;

    Cenario(int perda, uint32_t semente = 7) {
        canal.perdaPorCento = perda;
        canal.sorte = semente;
        base.rede = 0x4242;
        for (int i = 0; i < 16; ++i) base.chave[i] = static_cast<uint8_t>(i + 100);
        const PerfilRadio& p = perfilRadio(1);
        base.cargaMesh = p.carga;
        base.ritmoMs = ritmoEnvioMs(p);
        base.esperaConfirmaMs = esperaConfirmaMs(p);
        rPonte.canal = rCtrl.canal = &canal;
        rPonte.relogio = rCtrl.relogio = &agora;
        rPonte.id = 0;
        rCtrl.id = 5;
        ParametrosEnlace pp = base;
        pp.idLocal = 0;
        pp.vagasRecepcao = 4;
        pp.conferirIdMesh = true;
        ponte.configurar(pp, &rPonte, &oPonte, 1);
        ParametrosEnlace pc = base;
        pc.idLocal = 5;
        pc.soDaPonte = true;
        ctrl.configurar(pc, &rCtrl, &oCtrl, 1);
    }

    void rodar(uint32_t ms) {
        const uint32_t fim = agora + ms;
        while (agora < fim) {
            agora += 10;
            for (size_t i = 0; i < canal.fila.size();) {
                if (canal.fila[i].entregaMs <= agora) {
                    Quadro q = canal.fila[i];
                    canal.fila.erase(canal.fila.begin() + static_cast<long>(i));
                    (q.para == 0 ? ponte : ctrl).receber(q.de, q.dados.data(), q.dados.size(), agora);
                } else {
                    ++i;
                }
            }
            ponte.tick(agora);
            ctrl.tick(agora);
        }
    }
};

void test_enlace_mensagem_grande_sem_perda() {
    static Cenario c(0);
    const std::string js = jsonExemplo();
    TEST_ASSERT_TRUE(c.ponte.enviarMensagem(5, reinterpret_cast<const uint8_t*>(js.data()), js.size()));
    TEST_ASSERT_FALSE(c.ponte.livre());
    c.rodar(60000);
    TEST_ASSERT_EQUAL(1, static_cast<int>(c.oCtrl.mensagens.size()));
    TEST_ASSERT_EQUAL(js.size(), c.oCtrl.mensagens[0].size());
    TEST_ASSERT_EQUAL_MEMORY(js.data(), c.oCtrl.mensagens[0].data(), js.size());
    TEST_ASSERT_EQUAL(1, c.oPonte.terminouOk);
    TEST_ASSERT_TRUE(c.ponte.livre());
    TEST_ASSERT_EQUAL(0, static_cast<int>(c.ponte.estatisticas().reenvios));
}

void test_enlace_com_perdas_entrega_uma_vez() {
    for (uint32_t semente = 1; semente <= 6; ++semente) {
        static Cenario* c = nullptr;
        delete c;
        c = new Cenario(20, semente);
        std::vector<uint8_t> grande(9000);
        uint32_t x = semente;
        for (auto& b : grande) {
            x = x * 1103515245u + 12345u;
            b = static_cast<uint8_t>(x >> 24);  // aleatório: vai sem compressão, 44 fragmentos
        }
        TEST_ASSERT_TRUE(c->ponte.enviarMensagem(5, grande.data(), grande.size()));
        c->rodar(600000);
        TEST_ASSERT_EQUAL_MESSAGE(1, c->oPonte.terminouOk, "não terminou com 20% de perda");
        TEST_ASSERT_EQUAL(1, static_cast<int>(c->oCtrl.mensagens.size()));
        TEST_ASSERT_EQUAL_MEMORY(grande.data(), c->oCtrl.mensagens[0].data(), grande.size());
        TEST_ASSERT_TRUE(c->ponte.estatisticas().reenvios > 0);
        TEST_ASSERT_TRUE(c->canal.perdidos > 0);
    }
}

void test_enlace_pedido_e_resposta_e_sinal() {
    static Cenario c(10, 3);
    c.oCtrl.responderCom = &c.ctrl;
    const char* pedido = "GET /api/estado";
    TEST_ASSERT_TRUE(c.ponte.enviarMensagem(5, reinterpret_cast<const uint8_t*>(pedido), strlen(pedido)));
    c.rodar(60000);
    TEST_ASSERT_EQUAL(1, static_cast<int>(c.oCtrl.mensagens.size()));
    TEST_ASSERT_EQUAL(1, static_cast<int>(c.oPonte.mensagens.size()));
    const std::string r(c.oPonte.mensagens[0].begin(), c.oPonte.mensagens[0].end());
    TEST_ASSERT_EQUAL_STRING("resposta:GET /api/estado", r.c_str());
    const uint8_t s[] = {1, 2, 3, 4};
    c.canal.perdaPorCento = 0;
    TEST_ASSERT_TRUE(c.ctrl.enviarSinal(0, s, sizeof(s)));
    c.rodar(5000);
    TEST_ASSERT_EQUAL(1, static_cast<int>(c.oPonte.sinais.size()));
    TEST_ASSERT_EQUAL(4, static_cast<int>(c.oPonte.sinais[0].size()));
}

void test_enlace_repeticao_chave_errada_e_destino_ausente() {
    static Cenario c(0, 9);
    c.canal.gravar = true;
    const char* cmd = "{\"acao\":\"irrigar\",\"setor\":2,\"minutos\":30}";
    TEST_ASSERT_TRUE(c.ponte.enviarMensagem(5, reinterpret_cast<const uint8_t*>(cmd), strlen(cmd)));
    c.rodar(20000);
    TEST_ASSERT_EQUAL(1, static_cast<int>(c.oCtrl.mensagens.size()));
    // alguém grava os quadros do ar e manda de novo: nada é aceito outra vez
    c.canal.gravar = false;
    const uint32_t recusados = c.ctrl.estatisticas().recusadosRepetidos;
    for (const Quadro& q : c.canal.gravados)
        if (q.para == 5) c.ctrl.receber(q.de, q.dados.data(), q.dados.size(), c.agora);
    c.rodar(20000);
    TEST_ASSERT_EQUAL(1, static_cast<int>(c.oCtrl.mensagens.size()));
    TEST_ASSERT_TRUE(c.ctrl.estatisticas().recusadosRepetidos > recusados);

    // controlador com outra chave: não aceita nada e a ponte desiste depois das rodadas
    static Cenario d(0, 11);
    ParametrosEnlace pc = d.base;
    pc.idLocal = 5;
    pc.soDaPonte = true;
    pc.chave[0] ^= 0xFF;
    d.ctrl.configurar(pc, &d.rCtrl, &d.oCtrl, 1);
    TEST_ASSERT_TRUE(d.ponte.enviarMensagem(5, reinterpret_cast<const uint8_t*>(cmd), strlen(cmd)));
    d.rodar(300000);
    TEST_ASSERT_EQUAL(0, static_cast<int>(d.oCtrl.mensagens.size()));
    TEST_ASSERT_TRUE(d.ctrl.estatisticas().recusadosChave > 0);
    TEST_ASSERT_EQUAL(1, d.oPonte.terminouFalha);
    TEST_ASSERT_TRUE(d.ponte.livre());
}

void test_enlace_contador_reservado_e_restaurado() {
    static Cenario c(0, 5);
    TEST_ASSERT_TRUE(c.oCtrl.reservado >= c.ctrl.contador());
    for (int i = 0; i < 300; ++i) {
        const uint8_t s[] = {static_cast<uint8_t>(i)};
        c.ctrl.enviarSinal(0, s, 1);
        c.rodar(200);
    }
    c.rodar(2000);  // o último sinal ainda estava no ar
    TEST_ASSERT_TRUE(c.oCtrl.reservado > 300);
    TEST_ASSERT_TRUE(c.oCtrl.reservado >= c.ctrl.contador());
    // depois de "reiniciar", a ponte lembra do último contador e o controlador recomeça da reserva
    const uint32_t ultimo = c.ponte.ultimoContadorDe(5);
    TEST_ASSERT_TRUE(ultimo > 250);
    ParametrosEnlace pp = c.base;
    pp.idLocal = 0;
    pp.vagasRecepcao = 2;
    c.ponte.configurar(pp, &c.rPonte, &c.oPonte, 1000);
    c.ponte.restaurarJanela(5, ultimo);
    const size_t antes = c.oPonte.sinais.size();
    const uint32_t reserva = c.oCtrl.reservado;  // o que estaria gravado na memória do controlador
    ParametrosEnlace pc = c.base;
    pc.idLocal = 5;
    pc.soDaPonte = true;
    c.ctrl.configurar(pc, &c.rCtrl, &c.oCtrl, 1);  // contador voltou a 1: recusado
    const uint8_t s[] = {9};
    c.ctrl.enviarSinal(0, s, 1);
    c.rodar(2000);
    TEST_ASSERT_EQUAL(antes, c.oPonte.sinais.size());
    c.ctrl.configurar(pc, &c.rCtrl, &c.oCtrl, reserva);  // recomeça da reserva: aceito
    c.ctrl.enviarSinal(0, s, 1);
    c.rodar(2000);
    TEST_ASSERT_EQUAL(antes + 1, c.oPonte.sinais.size());
}

// Mesmos casos de tools/testar_remoto.py: a página e a ponte chegam ao mesmo nome.
void test_nome_da_propriedade_nos_topicos() {
    char s[32];
    siir::normalizarNomeTopico("Sítio Boa Vista", s, sizeof(s));
    TEST_ASSERT_EQUAL_STRING("sitio-boa-vista", s);
    siir::normalizarNomeTopico("  FAZENDA São João / lote #2+ ", s, sizeof(s));
    TEST_ASSERT_EQUAL_STRING("fazenda-sao-joao-lote-2", s);
    siir::normalizarNomeTopico("Açaí_Ñandú.ÆØ", s, sizeof(s));
    TEST_ASSERT_EQUAL_STRING("acai_nandu", s);
    siir::normalizarNomeTopico("já-normal_1", s, sizeof(s));
    TEST_ASSERT_EQUAL_STRING("ja-normal_1", s);
    siir::normalizarNomeTopico("€ ✓", s, sizeof(s));
    TEST_ASSERT_EQUAL_STRING("", s);
    char p[6];
    siir::normalizarNomeTopico("abcdefgh", p, sizeof(p));
    TEST_ASSERT_EQUAL_STRING("abcde", p);
    siir::normalizarNomeTopico("abcd efgh", p, sizeof(p));
    TEST_ASSERT_EQUAL_STRING("abcd", p);
    char f[33];  // tamanho do campo na ponte (op.fazenda)
    siir::normalizarNomeTopico((std::string(31, 'a') + " bc").c_str(), f, sizeof(f));
    TEST_ASSERT_EQUAL_STRING(std::string(31, 'a').c_str(), f);
    siir::normalizarNomeTopico(std::string(40, 'x').c_str(), f, sizeof(f));
    TEST_ASSERT_EQUAL_STRING(std::string(32, 'x').c_str(), f);
}

void test_mensagens_pedido_e_resposta() {
    uint8_t m[256];
    const char* corpo = "{\"acao\":\"parar\"}";
    size_t n = montarPedido(7, 'P', "/api/comando", reinterpret_cast<const uint8_t*>(corpo), strlen(corpo), m, sizeof(m));
    TEST_ASSERT_TRUE(n > 0);
    Pedido p;
    TEST_ASSERT_TRUE(lerPedido(m, n, p));
    TEST_ASSERT_EQUAL(7, p.id);
    TEST_ASSERT_EQUAL('P', p.metodo);
    TEST_ASSERT_EQUAL_STRING("/api/comando", p.caminho);
    TEST_ASSERT_EQUAL(strlen(corpo), p.nCorpo);
    TEST_ASSERT_EQUAL_MEMORY(corpo, p.corpo, p.nCorpo);
    n = montarPedido(8, 'G', "/api/estado", nullptr, 0, m, sizeof(m));
    TEST_ASSERT_TRUE(lerPedido(m, n, p));
    TEST_ASSERT_EQUAL(0, p.nCorpo);
    TEST_ASSERT_FALSE(lerPedido(m, 4, p));                      // sem o fim do caminho
    m[2] = 'X';
    TEST_ASSERT_FALSE(lerPedido(m, n, p));                      // método desconhecido
    n = montarResposta(8, 403, reinterpret_cast<const uint8_t*>(corpo), strlen(corpo), m, sizeof(m));
    Resposta r;
    TEST_ASSERT_TRUE(lerResposta(m, n, r));
    TEST_ASSERT_EQUAL(8, r.id);
    TEST_ASSERT_EQUAL(403, r.codigo);
    TEST_ASSERT_EQUAL_MEMORY(corpo, r.corpo, r.nCorpo);
    TEST_ASSERT_EQUAL(0, montarResposta(1, 200, m, 300, m, 256));  // não cabe
}

int rodarTestes() {
    UNITY_BEGIN();
    RUN_TEST(test_aes_fips197);
    RUN_TEST(test_ccm_rfc3610_vetor1);
    RUN_TEST(test_ccm_vetor_proprio_e_adulteracao);
    RUN_TEST(test_crc_dos_exemplos_do_manual);
    RUN_TEST(test_leitor_mesh_pausas_e_quadros_colados);
    RUN_TEST(test_quadro_seguro_e_janela);
    RUN_TEST(test_lzss_ida_e_volta);
    RUN_TEST(test_sinal_codigo_e_perfis);
    RUN_TEST(test_mensagens_pedido_e_resposta);
    RUN_TEST(test_nome_da_propriedade_nos_topicos);
    RUN_TEST(test_enlace_mensagem_grande_sem_perda);
    RUN_TEST(test_enlace_com_perdas_entrega_uma_vez);
    RUN_TEST(test_enlace_pedido_e_resposta_e_sinal);
    RUN_TEST(test_enlace_repeticao_chave_errada_e_destino_ausente);
    RUN_TEST(test_enlace_contador_reservado_e_restaurado);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
    delay(2000);
    rodarTestes();
}
void loop() {}
#else
int main() { return rodarTestes(); }
#endif
