"""Placa de 16 relés (160 x 120 mm): duas fileiras de 8 relés com os bornes de 220 V nas
bordas de cima e de baixo e a baixa tensão (MCP23017, ULN2803, LEDs) numa faixa no meio.

Folgas: 220 V x baixa tensão 5 mm (isolação reforçada, grau de poluição 2); entre saídas de
220 V 2,5 mm; nos pinos do próprio relé vale o espaçamento do relé (3,5 mm). As trilhas de 220 V
e as derivações das bobinas são desenhadas aqui, por geometria; o roteador só trabalha na faixa
de baixa tensão.
"""
import math
import os
import time

import gerar_kicad as G

from placa import PlacaPCB

W, H = 160.0, 128.0
FAIXA = (44.0, H - 44.0)      # faixa de baixa tensão (y): 40 mm entre as duas fileiras de relés
YC = H / 2
PASSO = 17.6
X0 = 17.5
Y_COM_A = 36.75               # fileira de cima: pino COM do relé
Y_COM_B = H - 36.75
W_220 = 2.0                   # largura das trilhas de 220 V (nas duas camadas)
W_BOB = 0.5
FRESA = 1.5                   # largura das fresas entre o COM e os pinos da bobina


def x_canal(k):
    return X0 + PASSO * k


def montar():
    P = PlacaPCB("placa_reles", G.placa_reles().partes, W, H)
    for k in range(8):
        X = x_canal(k)
        a, b = k + 1, k + 9          # relés da fileira de cima e de baixo
        P.por(f"K{a}", X, Y_COM_A, 90)
        P.por(f"J{2 + a}", X + 5.08, 10.5, 180)
        P.por(f"RV{a}", X, 14.7, 0)
        P.por(f"K{b}", X, Y_COM_B, 270)
        P.por(f"J{2 + b}", X - 5.08, H - 10.5, 0)
        P.por(f"RV{b}", X, H - 14.7, 180)
        P.textos.append((X + 11.0, 6.5, f"S{a} COM/NA", 1.0, "F.SilkS", 90))
        P.textos.append((X - 11.0, H - 6.5, f"S{b} NA/COM", 1.0, "F.SilkS", 90))
        # fresas (rasgos) entre o COM (220 V) e os pinos da bobina (24 V): a distância pela
        # superfície da placa passa de ~3,6 mm para mais de 9 mm (isolação reforçada com folga)
        for s in (-1, 1):
            xc = X + s * 3.1
            P.furos_borda.append((xc - FRESA / 2, 31.5, xc + FRESA / 2, 40.0))
            P.furos_borda.append((xc - FRESA / 2, H - 40.0, xc + FRESA / 2, H - 31.5))
    # furos sem cobre nos cantos (parafuso ou espaçador de nylon)
    for ref, (x, y) in zip(["H1", "H2", "H3", "H4"], [(4.5, 4.5), (W - 4.5, 4.5), (4.5, H - 4.5), (W - 4.5, H - 4.5)]):
        P.por(ref, x, y)
    # marcas de alinhamento na faixa de baixa tensão (longe do 220 V)
    P.por("FID1", 4.0, 47.0)
    P.por("FID2", W - 4.0, 47.0)
    P.por("FID3", 4.0, H - 47.0)
    # conectores das placas no meio da faixa, nas pontas
    P.por_caixa("J1", 1.0, YC - 3.4, 0)
    P.por_caixa("J2", W - 1.0 - 23.4, YC - 3.4, 0)
    P.por("U1", W / 2, YC, 90)
    # LED e resistor de cada saída ao lado da derivação da bobina
    for k in range(8):
        X = x_canal(k)
        a, b = k + 1, k + 9
        P.por(f"D{1 + a}", X + 8.55, 47.6, 90)
        P.por(f"R{4 + a}", X + 8.55, 51.6, 90)
        P.por(f"D{1 + b}", X - 8.55, H - 47.6, 270)
        P.por(f"R{4 + b}", X - 8.55, H - 51.6, 270)
    y0, y1 = FAIXA[0] + 0.3, FAIXA[1] - 0.3
    P.regiao(["U4"], 3.0, 45.0, 24.5, YC - 3.8)    # proteção ESD colada no conector de entrada
    P.margem["U4"] = 1.2
    P.regiao(["U2", "U3", "C1", "D1", "C2", "C3", "C4", "R1", "R2", "R3", "R4", "JP1", "JP2", "JP3",
              "TP1", "TP2", "TP3", "TP4"], 25, YC - 10.0, W - 25, YC + 10.0)
    P.auto(["U4", "U2", "U3", "C2", "C3", "C4", "R1", "R2", "R3", "R4", "JP1", "JP2", "JP3", "C1", "D1",
            "TP1", "TP2", "TP3", "TP4"])
    P.textos.append((12.7, YC - 5.4, "J1 entrada", 0.9, "F.SilkS", 0))
    P.textos.append((W - 12.7, YC - 5.4, "J2 saida", 0.9, "F.SilkS", 0))
    P.textos.append((W / 2, YC + 11.5, "JP1 = 0x21   JP2 = 0x22   (abertos = 0x20)", 0.9, "F.SilkS", 0))
    return P


class PadVirtual:
    """Ponta de uma derivação fixa: o roteador liga aqui (camada de cima). Tem a forma da ponta
    arredondada da trilha fixa, para a trilha roteada entrar inteira nela."""

    def __init__(self, ref, num, x, y, rede):
        self.ref, self.num, self.x, self.y, self.rede = ref, num, x, y, rede
        self.w = self.h = W_BOB
        self.forma = "circle"
        self.camadas = {"F.Cu"}
        self.drill = 0.0
        self.tht = False

    def caixa(self):
        r = self.w / 2
        return (self.x - r, self.y - r, self.x + r, self.y + r)

    def contem(self, px, py, folga=0.0):
        return math.hypot(px - self.x, py - self.y) <= self.w / 2 + folga


def cobre_fixo(P):
    """Trilhas de 220 V (duas camadas) e derivações das bobinas até a faixa de baixa tensão."""
    tr = []
    virt = []

    def seg(rede, pts, w, camadas):
        for c in camadas:
            for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
                tr.append(dict(x0=round(x0, 4), y0=round(y0, 4), x1=round(x1, 4), y1=round(y1, 4), w=w,
                               camada=c, rede=rede, fixo=True))

    ambas = ("F.Cu", "B.Cu")
    for k in range(8):
        X = x_canal(k)
        a, b = k + 1, k + 9
        # fileira de cima (NA à direita do COM)
        seg(f"/COM{a}", [(X, Y_COM_A), (X, 10.5)], W_220, ambas)
        seg(f"/NA{a}", [(X + 6.05, Y_COM_A - 14.15), (X + 5.0, Y_COM_A - 15.2), (X + 5.0, 14.7), (X + 5.08, 10.5)],
            W_220, ambas)
        seg(f"/BOB{a}", [(X + 6.7, Y_COM_A - 1.95), (X + 7.3, Y_COM_A - 1.35), (X + 7.3, FAIXA[0] + 1.0)], W_BOB,
            ("F.Cu",))
        seg("/+24V", [(X - 6.6, Y_COM_A - 1.95), (X - 7.2, Y_COM_A - 1.35), (X - 7.2, FAIXA[0] + 1.0)], W_BOB,
            ("F.Cu",))
        virt += [PadVirtual(f"K{a}", "2v", X + 7.3, FAIXA[0] + 1.0, f"/BOB{a}"),
                 PadVirtual(f"K{a}", "5v", X - 7.2, FAIXA[0] + 1.0, "/+24V")]
        # fileira de baixo (espelhada: NA à esquerda)
        seg(f"/COM{b}", [(X, Y_COM_B), (X, H - 10.5)], W_220, ambas)
        seg(f"/NA{b}", [(X - 6.05, Y_COM_B + 14.15), (X - 5.0, Y_COM_B + 15.2), (X - 5.0, H - 14.7),
                        (X - 5.08, H - 10.5)], W_220, ambas)
        seg(f"/BOB{b}", [(X - 6.7, Y_COM_B + 1.95), (X - 7.3, Y_COM_B + 1.35), (X - 7.3, FAIXA[1] - 1.0)], W_BOB,
            ("F.Cu",))
        seg("/+24V", [(X + 6.6, Y_COM_B + 1.95), (X + 7.2, Y_COM_B + 1.35), (X + 7.2, FAIXA[1] - 1.0)], W_BOB,
            ("F.Cu",))
        virt += [PadVirtual(f"K{b}", "2v", X - 7.3, FAIXA[1] - 1.0, f"/BOB{b}"),
                 PadVirtual(f"K{b}", "5v", X + 7.2, FAIXA[1] - 1.0, "/+24V")]
    return tr, virt


def eh_220(rede):
    return bool(rede) and (rede.startswith(("/COM", "/NA")) or rede.startswith("unconnected-(K"))


def folga(a, b, A, B):
    ha, hb = eh_220(a), eh_220(b)
    if ha and hb:
        return 2.5
    if ha != hb:
        pad_rele = (A.desc.startswith("K") and "." in A.desc and not A.desc.startswith("trilha")) or \
                   (B.desc.startswith("K") and "." in B.desc and not B.desc.startswith("trilha"))
        return 3.5 if pad_rele else 5.0
    return 0.2


def mapa_regioes(g=0.1):
    import numpy as np
    nx, ny = int(round(W / g)), int(round(H / g))
    y = (np.arange(ny) + 0.5) * g
    reg = np.full((ny, nx), 2, np.int8)
    reg[(y >= FAIXA[0]) & (y <= FAIXA[1]), :] = 0
    return reg


def rotear(P, log=True):
    import numpy as np
    from rotear import rotear_com_plano

    def area(R):
        Y = np.repeat((np.arange(R.ny) + 0.5) * R.g, R.nx)
        faixa = (Y >= FAIXA[0]) & (Y <= FAIXA[1])
        return [faixa, faixa]
    return rotear_com_plano(lambda grupos: _rotear(P, grupos, log), "/GND", area, log=log)


def _rotear(P, grupos, log=True):
    from rotear import Regras, Roteador
    fixos, virt = cobre_fixo(P)
    excluir = {(f"K{n}", "2") for n in range(1, 17)} | {(f"K{n}", "5") for n in range(1, 17)}
    regras = Regras(folga=0.2, padrao=0.25, larguras={"/+24V": 0.8, "/+3V3": 0.4, "/GND": 0.45})
    R = Roteador(P, regras, mapa_regioes=mapa_regioes(), virtuais=virt, excluir=excluir)
    for t in fixos:
        R.cobre_fixo(t["rede"], t["camada"], t["x0"], t["y0"], t["x1"], t["y1"], t["w"])
    n = R.fanout_gnd()
    if log:
        print(f"  vias de GND: {n}; falhas de GND: {[f[1] for f in R.falhas]}")
    redes = [r for r in R.id if r != "/GND" and not r.startswith("unconnected") and not eh_220(r)]

    def hpwl(r):
        ps = [p for p in R.pads if p.rede == r]
        if len(ps) < 2:
            return 0
        return (max(p.x for p in ps) - min(p.x for p in ps)) + (max(p.y for p in ps) - min(p.y for p in ps))
    # GND também vai por trilha: a faixa é estreita e o plano se parte entre tantas trilhas
    ordem = ["/GND"] + sorted([r for r in redes if regras.largura(r) >= 0.8], key=hpwl) + \
        sorted([r for r in redes if regras.largura(r) < 0.8], key=hpwl)
    R.rotear(ordem, log=log)
    return R


def gerar(reusar=False):
    import drc
    import kicad_pcb as K
    import previa
    from gerar_pcb import AQUI, REGRAS_FAB, _projeto, rotas
    t0 = time.time()
    P = montar()
    err, fora, nao = P.conferir_sobreposicao()
    assert not err and not fora and not nao, (err, fora, nao)
    print(f"Relés: {len(P.inst)} componentes posicionados ({time.time() - t0:.0f} s)")
    trilhas, vias, falhas = rotas(os.path.join(AQUI, "placa_reles"), lambda: rotear(P), reusar)
    if falhas:
        print("  ATENÇÃO, ligações sem rota:", falhas)
    import reforco
    reforco.lagrimas(P, trilhas, vias, folga, alcance=5.0)
    viol, n = drc.conferir(P, trilhas, vias, folga)
    part = drc.continuidade(P, trilhas, vias)
    print(f"  conferência própria: {n} violações de folga, {len(part)} redes partidas")
    for v in viol[:15]:
        print("    ", v)
    for r, g in list(part.items())[:10]:
        print("     partida:", r, g)
    zonas = [dict(rede="/GND", camadas=[c], pts=[(0, FAIXA[0]), (W, FAIXA[0]), (W, FAIXA[1]), (0, FAIXA[1])],
                  nome=f"GND {c}") for c in ("F.Cu", "B.Cu")]
    pasta = os.path.join(AQUI, "placa_reles")
    K.escrever_placa(P, trilhas, vias, zonas, os.path.join(pasta, "placa_reles.kicad_pcb"),
                     "Controlador de irrigacao - placa de 16 reles (I2C)")
    classes = [K.classe("Default", 0.2, 0.25), K.classe("Rede220", 2.5, W_220), K.classe("Bobinas", 0.2, 0.8)]
    padroes = [("/COM*", "Rede220"), ("/NA*", "Rede220"), ("unconnected-(K*", "Rede220"), ("/+24V", "Bobinas")]
    dru = """(version 1)
(rule "220 V x baixa tensao: isolacao reforcada"
  (condition "A.NetClass == 'Rede220' && B.NetClass != 'Rede220'")
  (constraint clearance (min 5mm)))
(rule "220 V x baixa tensao: escoamento pela superficie (as fresas aumentam o caminho no rele)"
  (condition "A.NetClass == 'Rede220' && B.NetClass != 'Rede220'")
  (constraint creepage (min 5mm)))
(rule "Pinos do proprio rele: espacamento do componente"
  (condition "A.NetClass == 'Rede220' && B.NetClass != 'Rede220' && ((A.Type == 'Pad' && A.memberOfFootprint('K*')) || (B.Type == 'Pad' && B.memberOfFootprint('K*')))")
  (constraint clearance (min 3.5mm)))
(rule "Pads PTH: um raio termico basta (o furo liga as duas faces)"
  (condition "A.Type == 'Pad' && A.Pad_Type == 'Through-hole'")
  (constraint min_resolved_spokes 1))
"""
    _projeto(pasta, "placa_reles", classes, padroes, REGRAS_FAB, dru)
    previa.desenhar(P, os.path.join(pasta, "previa_pcb.png"), trilhas=trilhas, vias=vias, ratsnest=False,
                    titulo="placa de reles v2 (vermelho: cima, azul: baixo; 220 V nas bordas)")
    print(f"  gravado: {len(trilhas)} trechos, {len(vias)} vias ({time.time() - t0:.0f} s)")
    return P, trilhas, vias, viol, part


if __name__ == "__main__":
    import previa
    P = montar()
    print(P.conferir_sobreposicao())
    fixos, virt = cobre_fixo(P)
    previa.desenhar(P, "/tmp/reles_pos.png", trilhas=fixos, titulo="placa de reles - posicionamento")
