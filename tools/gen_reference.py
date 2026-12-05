"""Gera test/test_core/reference_data.h com valores calculados pelo siir em Python.

Os testes em C++ comparam a portagem com estes valores, dia a dia.

Uso (na raiz do repositório):
    python tools/gen_reference.py

Fontes:
  - Ra e ETo da rede neural: tools/siir_ref/calcula_ra.py e neural_network_eto.py
    (cópias do siir original);
  - balanço hídrico: tools/siir_ref/manejo_irrigacao.py (Scripts Tiago);
  - clima: tools/data/JANUARIA.csv (estação usada no siir, latitude -15,45).

O setor de teste abaixo NÃO é uma recomendação agronômica: os valores só servem
para exercitar o cálculo, com Kc variando por mês.
"""
import csv
import math
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, "siir_ref"))

from calcula_ra import getRa  # noqa: E402
from manejo_irrigacao import ManejoIrrigacao  # noqa: E402
from neural_network_eto import getETo  # noqa: E402

LATITUDE = -15.45
DADOS = os.path.join(AQUI, "data", "JANUARIA.csv")
SAIDA = os.path.join(AQUI, "..", "test", "test_core", "reference_data.h")

# Setor de teste (só para exercitar o cálculo).
SOLO = dict(cc=32.0, pmp=18.0, ds=1.2, z=40.0, f=0.5)
EI = 0.9
IA_MM_H = 1.3143  # ~2,3 L/h x 2 emissores em 3,5 x 1,0 m
KC_TESTE = [1.05, 1.05, 1.0, 0.95, 0.9, 0.9, 0.9, 0.95, 1.0, 1.05, 1.1, 1.1]


def hargreaves(tmax, tmin, ra):
    amplitude = max(tmax - tmin, 0.0)
    tmed = (tmax + tmin) / 2.0
    return 0.0023 * 0.408 * ra * (tmed + 17.8) * math.sqrt(amplitude)


def main():
    manejo = ManejoIrrigacao(cc=SOLO["cc"], pmp=SOLO["pmp"], ds=SOLO["ds"], z=SOLO["z"],
                             f=SOLO["f"], ei=EI, ia=IA_MM_H, laa=0)
    linhas = []
    with open(DADOS, newline="") as f:
        leitor = csv.reader(f, delimiter=";")
        next(leitor)  # cabeçalho: Data;Tmin;Tmax;Ppt;UR_Min;UR_Max
        for data, tmin, tmax, ppt, ur_min, ur_max in leitor:
            ano, mes, dia = (int(x) for x in data.split("-"))
            tmin, tmax, ppt = float(tmin), float(tmax), float(ppt)
            ur = (float(ur_min) + float(ur_max)) / 2.0  # como em siir/io.py

            ra = float(getRa(dia, mes, LATITUDE))
            eto = float(getETo(tmax, tmin, ur, ra))
            eto_h = hargreaves(tmax, tmin, ra)
            kc = KC_TESTE[mes - 1]

            ks = float(math.log(manejo.laa + 1) / math.log(manejo.cta + 1))
            etc = eto * kc * ks
            irrigar, irn, itn, horas = manejo.balancoHidrico(eto=eto, kc=kc, ppt=ppt)
            linhas.append((ano, mes, dia, tmin, tmax, ur, ppt, ra, eto, eto_h, kc,
                           ks, etc, float(manejo.cta - irn), float(irn), float(itn),
                           float(horas) * 60.0, bool(irrigar)))

    def num(v):
        return repr(float(v))

    corpo = []
    for (ano, mes, dia, tmin, tmax, ur, ppt, ra, eto, eto_h, kc, ks, etc, laa, irn,
         itn, minutos, irrigar) in linhas:
        corpo.append(
            "    {%d, %d, %d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s},"
            % (ano, mes, dia, num(tmin), num(tmax), num(ur), num(ppt), num(ra), num(eto),
               num(eto_h), num(kc), num(ks), num(etc), num(laa), num(irn), num(itn),
               num(minutos), "true" if irrigar else "false"))

    texto = f"""// GERADO por tools/gen_reference.py. Não edite à mão.
// Referência calculada pelo siir em Python, clima de Januária-MG ({len(linhas)} dias).
#pragma once

namespace ref {{

constexpr double LATITUDE = {LATITUDE!r};
constexpr double SOLO_CC = {SOLO['cc']!r};
constexpr double SOLO_PMP = {SOLO['pmp']!r};
constexpr double SOLO_DS = {SOLO['ds']!r};
constexpr double SOLO_Z = {SOLO['z']!r};
constexpr double SOLO_F = {SOLO['f']!r};
constexpr double EI = {EI!r};
constexpr double IA_MM_H = {IA_MM_H!r};

struct Dia {{
    int ano, mes, dia;
    double tmin, tmax, ur, chuva;
    double ra, etoRedeNeural, etoHargreaves;
    double kc, ks, etc, laa, irn, itn, tempoMin;
    // Depois de irrigar, o siir enche o solo (LAA = CTA).
    // Em "laa" está o valor ANTES de encher, como o siir devolve em irn = CTA - LAA.
    bool irrigar;
}};

static const Dia DIAS[] = {{
{chr(10).join(corpo)}
}};

constexpr int N_DIAS = {len(linhas)};

}}  // namespace ref
"""
    with open(SAIDA, "w", encoding="utf-8", newline="\n") as f:
        f.write(texto)
    print("escrito:", os.path.normpath(SAIDA), "-", len(linhas), "dias")


if __name__ == "__main__":
    main()
