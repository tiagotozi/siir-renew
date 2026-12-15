#include "topico.h"

namespace siir {

namespace {

// U+00C0..U+00FF (UTF-8: C3 80..C3 BF) -> letra sem acento; '_' = sai (a página faz o mesmo
// com normalize('NFD'), que não decompõe Æ, Ð, Ø, Þ, ß).
const char LATIN1[] = "aaaaaa_ceeeeiiii_nooooo__uuuuy__" "aaaaaa_ceeeeiiii_nooooo__uuuuy_y";

}  // namespace

void normalizarNomeTopico(const char* e, char* s, size_t n) {
    if (!s || n == 0) return;
    size_t k = 0;
    bool hifen = false;  // '-' pendente: só entra se vier letra depois
    for (size_t i = 0; e && e[i];) {
        const unsigned char c = static_cast<unsigned char>(e[i]);
        char saidaC = 0;
        if (c == 0xC3 && e[i + 1]) {
            const unsigned char d = static_cast<unsigned char>(e[i + 1]);
            if (d >= 0x80 && d <= 0xBF && LATIN1[d - 0x80] != '_') saidaC = LATIN1[d - 0x80];
            i += 2;
        } else if (c >= 0x80) {
            ++i;  // outro caractere UTF-8: sai inteiro
            while (e[i] && (static_cast<unsigned char>(e[i]) & 0xC0) == 0x80) ++i;
        } else {
            ++i;
            if (c >= 'A' && c <= 'Z') saidaC = static_cast<char>(c - 'A' + 'a');
            else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') saidaC = static_cast<char>(c);
            else if (c == '-' || c == ' ' || c == '.' || c == '\t') hifen = true;
        }
        if (!saidaC) continue;
        const bool comHifen = hifen && k > 0;
        hifen = false;
        if (k + (comHifen ? 2 : 1) >= n) break;  // não cabe: para (nunca termina em '-')
        if (comHifen) s[k++] = '-';
        s[k++] = saidaC;
    }
    s[k] = '\0';
}

}  // namespace siir
