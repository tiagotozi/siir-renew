// Nome da propriedade nos tópicos MQTT (siir/<nome>/...): a ponte e a página remota precisam
// chegar ao mesmo texto a partir do que a pessoa digitou ("Sítio Boa Vista" -> "sitio-boa-vista").
// Fica só a-z, 0-9, '-' e '_': nada de '/', '+', '#' nem espaço, que quebram os tópicos.
#pragma once
#include <stddef.h>

namespace siir {

// Minúsculas, acentos do português tirados, espaço e ponto viram '-', o resto sai; sem '-'
// repetido nem nas pontas. Grava sempre terminado em '\0' (n >= 1); se não couber, corta antes
// de um '-'. A página remota faz o mesmo em JavaScript (nomeTopico, com n = 33).
void normalizarNomeTopico(const char* entrada, char* saida, size_t n);

}  // namespace siir
