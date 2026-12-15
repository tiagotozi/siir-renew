// Testes da marca de identificação do firmware (lib/siir_fw).
//
// No PC:     pio test -e native -f test_fw
#include <unity.h>

#include <string.h>

#include <string>

#include "marca_firmware.h"

using siir::LeitorMarca;

void setUp() {}
void tearDown() {}

static std::string binarioCom(const std::string& meio) {
    // Simula um firmware: cabeçalho 0xE9, lixo binário antes e depois da marca.
    std::string s;
    s.push_back(static_cast<char>(0xE9));
    for (int i = 0; i < 3000; ++i) s.push_back(static_cast<char>((i * 37 + 11) & 0xFF));
    s += meio;
    s.push_back('\0');
    for (int i = 0; i < 3000; ++i) s.push_back(static_cast<char>((i * 91 + 5) & 0xFF));
    return s;
}

static bool lerTudo(LeitorMarca& l, const std::string& s, size_t pedaco) {
    for (size_t i = 0; i < s.size(); i += pedaco) {
        const size_t n = (s.size() - i < pedaco) ? s.size() - i : pedaco;
        if (l.alimentar(reinterpret_cast<const uint8_t*>(s.data() + i), n)) return true;
    }
    return l.achou();
}

void test_acha_marca_inteira() {
    LeitorMarca l;
    TEST_ASSERT_TRUE(lerTudo(l, binarioCom("SIIR-FW|campo|0.5.0|"), 1436));
    TEST_ASSERT_EQUAL_STRING("campo", l.placa());
    TEST_ASSERT_EQUAL_STRING("0.5.0", l.versao());
}

void test_marca_partida_em_qualquer_ponto() {
    // O servidor entrega o arquivo em pedaços: a marca pode ficar dividida em qualquer letra.
    const std::string s = binarioCom("SIIR-FW|bancada|1.12.3-rc1|");
    for (size_t pedaco = 1; pedaco <= 40; ++pedaco) {
        LeitorMarca l;
        TEST_ASSERT_TRUE_MESSAGE(lerTudo(l, s, pedaco), "nao achou com este tamanho de pedaco");
        TEST_ASSERT_EQUAL_STRING("bancada", l.placa());
        TEST_ASSERT_EQUAL_STRING("1.12.3-rc1", l.versao());
    }
}

void test_ignora_prefixo_solto() {
    // O texto do prefixo aparece sozinho no programa (constante do leitor) antes da marca.
    std::string s = binarioCom("SIIR-FW|");
    s += "SIIR-FW|campo";    // corta no meio
    s.push_back('\0');
    s += "SSIIR-FW|campo|0.6.0|";
    LeitorMarca l;
    TEST_ASSERT_TRUE(lerTudo(l, s, 512));
    TEST_ASSERT_EQUAL_STRING("campo", l.placa());
    TEST_ASSERT_EQUAL_STRING("0.6.0", l.versao());
}

void test_recusa_campo_invalido_ou_longo() {
    LeitorMarca l;
    TEST_ASSERT_FALSE(lerTudo(l, binarioCom("SIIR-FW|Campo|0.5.0|"), 64));   // maiúscula na placa
    l.reiniciar();
    TEST_ASSERT_FALSE(lerTudo(l, binarioCom("SIIR-FW|campo||"), 64));        // versão vazia
    l.reiniciar();
    TEST_ASSERT_FALSE(lerTudo(l, binarioCom("SIIR-FW|campo|0.5.0"), 64));    // sem a barra final
    l.reiniciar();
    TEST_ASSERT_FALSE(lerTudo(l, binarioCom("SIIR-FW|placa_com_nome_longo|1.0|"), 64));
    l.reiniciar();
    TEST_ASSERT_FALSE(lerTudo(l, binarioCom("firmware de outro projeto"), 64));
}

void test_primeira_marca_vale() {
    LeitorMarca l;
    TEST_ASSERT_TRUE(lerTudo(l, binarioCom("SIIR-FW|campo|0.5.0|xxSIIR-FW|bancada|9.9.9|"), 100));
    TEST_ASSERT_EQUAL_STRING("campo", l.placa());
    TEST_ASSERT_EQUAL_STRING("0.5.0", l.versao());
}

void test_reiniciar_limpa() {
    LeitorMarca l;
    TEST_ASSERT_TRUE(lerTudo(l, binarioCom("SIIR-FW|campo|0.5.0|"), 100));
    l.reiniciar();
    TEST_ASSERT_FALSE(l.achou());
    TEST_ASSERT_EQUAL_STRING("", l.placa());
    TEST_ASSERT_EQUAL_STRING("", l.versao());
    TEST_ASSERT_FALSE(lerTudo(l, binarioCom("nada aqui"), 100));
}

int rodarTestes() {
    UNITY_BEGIN();
    RUN_TEST(test_acha_marca_inteira);
    RUN_TEST(test_marca_partida_em_qualquer_ponto);
    RUN_TEST(test_ignora_prefixo_solto);
    RUN_TEST(test_recusa_campo_invalido_ou_longo);
    RUN_TEST(test_primeira_marca_vale);
    RUN_TEST(test_reiniciar_limpa);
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
