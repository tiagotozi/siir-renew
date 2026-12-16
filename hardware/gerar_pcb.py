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
import reforco  # noqa: E402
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
    # mínimos absolutos da placa (só a saída do USB-C usa 0,15/0,2); o resto vem das classes (0,2/0,25)
    "min_clearance": 0.15, "min_track_width": 0.2, "min_connection": 0.2, "min_via_diameter": 0.5,
    "min_via_annular_width": 0.1, "min_through_hole_diameter": 0.2, "min_hole_clearance": 0.25,
    "min_hole_to_hole": 0.25, "min_copper_edge_clearance": 0.3, "min_silk_clearance": 0.0,
    "min_text_height": 0.6, "min_text_thickness": 0.08, "solder_mask_to_copper_clearance": 0.0,
    "min_microvia_diameter": 0.2, "min_microvia_drill": 0.1, "max_error": 0.005,
}


def rotas(pasta, calcular, reusar=False):
    """Trilhas e vias da placa. reusar: lê rotas.json da última vez (sem rotear de novo),
    útil para mudar só zonas, textos ou regras."""
    arq = os.path.join(pasta, "rotas.json")
    if reusar and os.path.exists(arq):
        d = json.load(open(arq, encoding="utf-8"))
        print(f"  rotas reaproveitadas de {arq}")
        return d["trilhas"], d["vias"], [tuple(f) for f in d["falhas"]]
    R = calcular()
    with open(arq, "w", encoding="utf-8") as f:
        json.dump(dict(trilhas=R.trilhas, vias=R.vias, falhas=R.falhas), f)
    return R.trilhas, R.vias, R.falhas


# ===================================================================== placa CPU
def placa_cpu(reusar=False):
    import pcb_cpu as C
    t0 = time.time()
    P = C.montar()
    err, fora, nao = P.conferir_sobreposicao()
    assert not err and not fora and not nao, (err, fora, nao)
    print(f"CPU: {len(P.inst)} componentes posicionados ({time.time() - t0:.0f} s)")
    pasta = os.path.join(AQUI, "placa_cpu")
    trilhas, vias, falhas = rotas(pasta, lambda: C.rotear(P), reusar)
    if falhas:
        print("  ATENÇÃO, ligações sem rota:", falhas)

    def folga(a, b, A, B):
        ia, ib = a in C.ILHA, b in C.ILHA
        if ia != ib and (a or "").startswith("/") and (b or "").startswith("/"):
            if A.desc.startswith("PS1.") and B.desc.startswith("PS1."):
                return 0.5
            return 1.5
        if a in C.USB and b in C.USB:
            return 0.15          # pinos de passo 0,5 mm do USB-C
        return 0.2

    reforco.lagrimas(P, trilhas, vias, folga, alcance=1.5)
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
    # cobre para dissipar o limitador do 4-20 mA (Q1, SOT-223): 0,7 W com o cabo em curto
    aba = max((p for p in P.todos_pads() if p.ref == "Q1" and p.num == "2"), key=lambda p: p.w * p.h)
    x0, y0, x1, y1 = max(1.0, aba.x - 7.85), aba.y - 4.4, aba.x + 3.95, min(H - 1.0, aba.y + 6.4)
    zonas.append(dict(rede=aba.rede, camadas=["F.Cu"], pts=[(x0, y0), (x1, y0), (x1, y1), (x0, y1)],
                      nome="dissipacao Q1", prioridade=1))
    K.escrever_placa(P, trilhas, vias, zonas, os.path.join(pasta, "placa_cpu.kicad_pcb"),
                     "Controlador de irrigacao - placa CPU (ESP32)", rev="v2.1")
    classes = [K.classe("Default", 0.2, 0.25), K.classe("Potencia", 0.2, 1.2), K.classe("Isolado", 0.2, 0.5),
               K.classe("USB", 0.15, 0.2)]
    padroes = [(r, "Potencia") for r in ["/+24V_IN", "/+24V_F", "/+24V", "/SW_5V", "/+5V"]] + \
              [(r, "Isolado") for r in sorted(C.ILHA)] + [(r, "USB") for r in sorted(C.USB)]
    dru = """(version 1)
(rule "Isolacao das entradas de campo"
  (condition "A.NetClass == 'Isolado' && B.NetClass != 'Isolado'")
  (constraint clearance (min 1.5mm)))
(rule "Conversor isolado: pinagem do proprio componente"
  (condition "A.NetClass == 'Isolado' && B.NetClass != 'Isolado' && A.memberOfFootprint('PS1') && B.memberOfFootprint('PS1')")
  (constraint clearance (min 0.5mm)))
(rule "Pads PTH: um raio termico basta (o furo liga as duas faces)"
  (condition "A.Type == 'Pad' && A.Pad_Type == 'Through-hole'")
  (constraint min_resolved_spokes 1))
"""
    _projeto(pasta, "placa_cpu", classes, padroes, REGRAS_FAB, dru)
    previa.desenhar(P, os.path.join(pasta, "previa_pcb.png"), trilhas=trilhas, vias=vias, ratsnest=False,
                    titulo="placa CPU v2.1 (vermelho: cima, azul: baixo; GND em plano nas duas camadas)")
    print(f"  gravado: {len(trilhas)} trechos, {len(vias)} vias ({time.time() - t0:.0f} s)")
    return P, trilhas, vias, viol, part


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    qual = args[0] if args else "todas"
    reusar = "--reusar" in sys.argv
    if qual in ("cpu", "todas"):
        placa_cpu(reusar)
    if qual in ("reles", "todas"):
        import pcb_reles
        pcb_reles.gerar(reusar)
