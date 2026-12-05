# siir-renew

Controlador de irrigação e fertirrigação sem internet, para café conilon no ES.
Firmware para ESP32, feito com PlatformIO.

Especificação funcional v0: https://claude.ai/artifact/8QuyLTyeySSmuWo7CbPnDF

## Estado atual (etapa 2: portagem do cálculo)

O núcleo de cálculo do siir foi portado de Python para C++ em `lib/siir_core`, sem
dependência de Arduino, para rodar igual no ESP32 e no PC.

| Módulo | O que faz | Origem no siir |
| --- | --- | --- |
| `solar` | Radiação extraterrestre (Ra) | `RedeNeural_Lucas/calcula_ra.py` |
| `eto` | ETo pela rede neural, por Hargreaves e escolha do método conforme os sensores | `RedeNeural_Lucas/neural_network_eto.py` |
| `balanco` | Balanço hídrico por setor, intensidade de aplicação, coeficiente de localização | `lucas2/Scripts Tiago/manejo_irrigacao.py` |
| `kc` | Kc por idade da lavoura e mês | novo (tabela provisória, tudo 1,0) |

Os testes comparam o C++ com o Python do siir em 1.827 dias de clima de Januária-MG.
A diferença máxima é da ordem de 1e-14 em Ra e ETo. O balanço de cinco anos dá o mesmo
resultado dia a dia, incluindo as 180 decisões de irrigar.

### O que mudou em relação ao siir

- Kc e coeficiente de localização (Kl) entram por dia; no siir o Kc era fixo em 1.
- Intensidade de aplicação calculada pelo setor, em mm/h.
- O solo não é enchido automaticamente quando o dia pede irrigação. O controle chama
  `creditarIrrigacao()` com o tempo que foi realmente aplicado (corte por tempo máximo,
  chuva, falha ou queda de energia credita só o que foi feito).
- Tempo máximo por setor; o excedente é descartado (D9).
- Modo turno fixo, além do gatilho por CRA (D8).
- Chuva mínima efetiva (D13).
- Hargreaves quando o sensor de UR falha e média do mês quando não há temperatura (D3, H3).

### Pendências que afetam o cálculo

- Tabela de Kc do conilon (D5): `lib/siir_core/src/kc.h` está com 1,0 em tudo.
- Coeficiente de localização (D6): Keller e Karmeli, a validar com a UFV.
- Rede neural (D2): no clima de Januária, Hargreaves dá em média 0,59 mm/dia a mais
  que a rede. Falta comparar os dois com Penman-Monteith em estações do ES.

## Estrutura

```
lib/siir_core/        núcleo de cálculo (C++, sem Arduino)
src/main.cpp          firmware (por enquanto, demonstração do cálculo na serial)
test/test_core/       testes Unity + dados de referência gerados do siir
tools/                scripts Python que geram os pesos e a referência
tools/siir_ref/       cópia do código original do siir usada como referência
tools/data/           clima de Januária-MG usado nos testes
```

## Como usar

Compilar e gravar no ESP32:

```
pio run -e esp32dev
pio run -e esp32dev -t upload
pio device monitor
```

Rodar os testes no ESP32 (placa na USB):

```
pio test -e esp32dev
```

Rodar os testes no PC:

```
pio test -e native
```

No Windows, o ambiente `native` precisa de um compilador gcc/g++ no PATH
(por exemplo, MinGW-w64 pelo MSYS2 ou WinLibs). Sem ele, use os testes no ESP32.

## Regenerar pesos e referência

Só é preciso se a rede neural, o balanço de referência ou os dados mudarem.
Precisa de Python 3 com numpy.

```
python tools/export_weights.py    # lib/siir_core/src/eto_nn_weights.h
python tools/gen_reference.py     # test/test_core/reference_data.h
```
