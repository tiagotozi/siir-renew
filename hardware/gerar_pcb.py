"""Gera o desenho das placas (.kicad_pcb): posiciona, roteia, confere e grava.

Uso (na raiz do repositório):
    python hardware/gerar_pcb.py            # as duas placas
    python hardware/gerar_pcb.py cpu        # só a placa CPU
    python hardware/gerar_pcb.py reles      # só a placa de relés

Precisa de: Python 3 com numpy e matplotlib, um compilador C (gcc) para o roteador
(hardware/pcb/roteador.c) e a biblioteca de footprints do KiCad 10 (no Windows, a pasta
padrão da instalação; em outro lugar, defina KICAD10_FOOTPRINT_DIR).

O roteamento é por congestionamento negociado em grade de 0,1 mm (2 camadas). A camada de
baixo fica quase toda para o plano de GND; a de cima leva o grosso das trilhas.
"""
import json
import os
import sys
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(AQUI, "pcb"), AQUI]

import drc  # noqa: E402
import kicad_pcb as K  # noqa: E402
import previa  # noqa: E402


def _projeto(pasta, nome, classes, padroes, regras, dru):
    caminho = os.path.join(pasta, nome + ".kicad_pro")
    base = {}
    if os.path.exists(caminho):
        base = json.load(open(caminho, encoding="utf-8"))
    tmp = caminho + ".tmp"
    K.escrever_projeto(tmp, nome, classes, padroes, regras)
    novo = json.load(open(tmp, encoding="utf-8"))
    os.remove(tmp)
    if base.get("sheets"):
        novo["sheets"] = base["sheets"]
    with open(caminho, "w", encoding="utf-8", newline="\n") as f:
        json.dump(novo, f, indent=2, ensure_ascii=False)
        f.write("\n")
    with open(os.path.join(pasta, nome + ".kicad_dru"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dru)


REGRAS_FAB = {
    "min_clearance": 0.15, "min_track_width": 0.2, "min_connection": 0.2, "min_via_diameter": 0.5,
    "min_via_annular_width": 0.1, "min_through_hole_diameter": 0.2, "min_hole_clearance": 0.25,
    "min_hole_to_hole": 0.25, "min_copper_edge_clearance": 0.3, "min_silk_clearance": 0.0,
    "min_text_height": 0.6, "min_text_thickness": 0.08, "solder_mask_to_copper_clearance": 0.0,
    "min_microvia_diameter": 0.2, "min_microvia_drill": 0.1, "max_error": 0.005,
}


# ===================================================================== placa CPU
def placa_cpu(rotear=True):
    import pcb_cpu as C
    t0 = time.time()
    P = C.montar()
    err, fora, nao = P.conferir_sobreposicao()
    assert not err and not fora and not nao, (err, fora, nao)
    print(f"CPU: {len(P.inst)} componentes posicionados ({time.time() - t0:.0f} s)")
    R = C.rotear(P)
    trilhas, vias = R.trilhas, R.vias
    if R.falhas:
        print("  ATENÇÃO, ligações sem rota:", R.falhas)

    def folga(a, b, A, B):
        ia, ib = a in C.ILHA, b in C.ILHA
        if ia != ib and (a or "").startswith("/") and (b or "").startswith("/"):
            if A.desc.startswith("PS1.") and B.desc.startswith("PS1."):
                return 0.5
            return 1.5
        return 0.15

    viol, n = drc.conferir(P, trilhas, vias, folga)
    part = drc.continuidade(P, trilhas, vias)
    print(f"  conferência própria: {n} violações de folga, {len(part)} redes partidas")
    for v in viol[:15]:
        print("    ", v)
    for r, g in list(part.items())[:10]:
        print("     partida:", r, g)

    W, H = P.W, P.H
    zonas = [
        dict(rede="/GND", camadas=["B.Cu"], pts=[(0, 0), (W, 0), (W, H), (0, H)], nome="GND baixo"),
        dict(rede="/GND", camadas=["F.Cu"], pts=[(0, 0), (W, 0), (W, H), (0, H)], nome="GND cima"),
        dict(proibida={"copperpour": "not_allowed"}, camadas=["F.Cu", "B.Cu"], nome="isolacao das entradas",
             pts=[(C.X_BARREIRA - 1.0, C.Y_BARREIRA - 1.0), (W, C.Y_BARREIRA - 1.0), (W, H),
                  (C.X_BARREIRA - 1.0, H)]),
    ]
    pasta = os.path.join(AQUI, "placa_cpu")
    K.escrever_placa(P, trilhas, vias, zonas, os.path.join(pasta, "placa_cpu.kicad_pcb"),
                     "Controlador de irrigacao - placa CPU (ESP32)")
    classes = [K.classe("Default", 0.15, 0.2), K.classe("Potencia", 0.15, 1.0), K.classe("Isolado", 0.15, 0.4)]
    padroes = [(r, "Potencia") for r in ["/+24V_IN", "/+24V_F", "/+24V", "/SW_5V", "/+5V"]] + \
              [(r, "Isolado") for r in sorted(C.ILHA)]
    dru = """(version 1)
(rule "Isolacao das entradas de campo"
  (condition "A.NetClass == 'Isolado' && B.NetClass != 'Isolado'")
  (constraint clearance (min 1.5mm)))
(rule "Conversor isolado: pinagem do proprio componente"
  (condition "A.NetClass == 'Isolado' && B.NetClass != 'Isolado' && A.memberOfFootprint('PS1') && B.memberOfFootprint('PS1')")
  (constraint clearance (min 0.5mm)))
"""
    _projeto(pasta, "placa_cpu", classes, padroes, REGRAS_FAB, dru)
    previa.desenhar(P, os.path.join(pasta, "previa_pcb.png"), trilhas=trilhas, vias=vias, ratsnest=False,
                    titulo="placa CPU v2 (vermelho: cima, azul: baixo; GND em plano nas duas camadas)")
    print(f"  gravado: {len(trilhas)} trechos, {len(vias)} vias ({time.time() - t0:.0f} s)")
    return P, trilhas, vias, viol, part


if __name__ == "__main__":
    qual = sys.argv[1] if len(sys.argv) > 1 else "todas"
    if qual in ("cpu", "todas"):
        placa_cpu()
    if qual in ("reles", "todas"):
        import pcb_reles
        pcb_reles.gerar()
