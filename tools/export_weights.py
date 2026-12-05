"""Gera lib/siir_core/src/eto_nn_weights.h a partir dos pesos da rede neural do siir.

Uso (na raiz do repositório):
    python tools/export_weights.py

Os pesos vêm de tools/siir_ref/weights.py, cópia do original em
siir/siir/RedeNeural_Lucas/weights.py. Os valores são escritos com 17 dígitos
significativos, o que reproduz exatamente o double do Python.
"""
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, "siir_ref"))

import numpy as np  # noqa: E402
from weights import weights  # noqa: E402

SAIDA = os.path.join(AQUI, "..", "lib", "siir_core", "src", "eto_nn_weights.h")


def matriz(nome, m):
    m = np.asarray(m, dtype=float)
    linhas, colunas = m.shape
    corpo = []
    for linha in m:
        corpo.append("    {" + ", ".join(repr(float(v)) for v in linha) + "},")
    return (
        f"static const double {nome}[{linhas}][{colunas}] = {{\n"
        + "\n".join(corpo)
        + "\n};\n"
    )


def main():
    w0, w1, w2 = (np.asarray(w, dtype=float) for w in weights)
    assert w0.shape == (50, 5) and w1.shape == (50, 51) and w2.shape == (1, 51), (
        w0.shape, w1.shape, w2.shape)

    texto = (
        "// GERADO por tools/export_weights.py. Não edite à mão.\n"
        "// Pesos da rede neural de ETo (Lucas / UFV), copiados do siir.\n"
        "// Arquitetura: [bias, Tmax, Tmin, UR, Ra] -> 50 tanh -> 50 tanh -> 1 linear.\n"
        "#pragma once\n\n"
        "namespace siir {\nnamespace nn {\n\n"
        + matriz("W0", w0) + "\n"
        + matriz("W1", w1) + "\n"
        + matriz("W2", w2) + "\n"
        "}  // namespace nn\n}  // namespace siir\n"
    )
    with open(SAIDA, "w", encoding="utf-8", newline="\n") as f:
        f.write(texto)
    print("escrito:", os.path.normpath(SAIDA))


if __name__ == "__main__":
    main()
