"""Conferência própria antes do DRC do KiCad: folgas exatas entre cobres de redes
diferentes, folga até a borda e continuidade de cada rede (sem contar as zonas)."""
import math
from collections import defaultdict

from fp import distancia


class Item:
    __slots__ = ("forma", "rede", "camadas", "desc", "caixa")

    def __init__(self, forma, rede, camadas, desc):
        self.forma = forma
        self.rede = rede
        self.camadas = camadas
        self.desc = desc
        if forma[0] == "ret":
            self.caixa = forma[1:]
        else:
            _, ax, ay, bx, by, r = forma
            self.caixa = (min(ax, bx) - r, min(ay, by) - r, max(ax, bx) + r, max(ay, by) + r)


def itens(placa, trilhas, vias):
    out = []
    for p in placa.todos_pads():
        out.append(Item(p.como_capsula(), p.rede, set(p.camadas), f"{p.ref}.{p.num}"))
    for t in trilhas:
        out.append(Item(("cap", t["x0"], t["y0"], t["x1"], t["y1"], t["w"] / 2), t["rede"], {t["camada"]},
                        f"trilha {t['rede']} {t['camada']} ({t['x0']:.2f},{t['y0']:.2f})-({t['x1']:.2f},{t['y1']:.2f})"))
    for v in vias:
        out.append(Item(("cap", v["x"], v["y"], v["x"], v["y"], v["d"] / 2), v["rede"], {"F.Cu", "B.Cu"},
                        f"via {v['rede']} ({v['x']:.2f},{v['y']:.2f})"))
    return out


def conferir(placa, trilhas, vias, folga_de, borda=0.3, max_rel=40, alcance=5.0):
    """folga_de(rede_a, rede_b, item_a, item_b) -> folga exigida (mm).
    alcance: maior folga exigida (as caixas são ampliadas de alcance/2 para o agrupamento)."""
    its = itens(placa, trilhas, vias)
    passo = 3.0
    m = alcance / 2 + 0.01
    grade = defaultdict(list)
    for k, it in enumerate(its):
        x0, y0, x1, y1 = it.caixa
        x0, y0, x1, y1 = x0 - m, y0 - m, x1 + m, y1 + m
        for gx in range(int(x0 // passo), int(x1 // passo) + 1):
            for gy in range(int(y0 // passo), int(y1 // passo) + 1):
                grade[(gx, gy)].append(k)
    violacoes = []
    vistos = set()
    for lista in grade.values():
        for a_i in range(len(lista)):
            for b_i in range(a_i + 1, len(lista)):
                a, b = lista[a_i], lista[b_i]
                if (a, b) in vistos:
                    continue
                vistos.add((a, b))
                A, B = its[a], its[b]
                if A.rede == B.rede and A.rede is not None:
                    continue
                if not (A.camadas & B.camadas):
                    continue
                exig = folga_de(A.rede, B.rede, A, B)
                if A.rede is None or B.rede is None:
                    exig = max(exig, 0.3)   # furo sem cobre
                if A.caixa[0] > B.caixa[2] + exig or B.caixa[0] > A.caixa[2] + exig or \
                        A.caixa[1] > B.caixa[3] + exig or B.caixa[1] > A.caixa[3] + exig:
                    continue
                d = distancia(A.forma, B.forma)
                if d < exig - 1e-3:
                    # pads do mesmo componente sem rede (furo de fixação) não contam
                    violacoes.append((round(d, 3), exig, A.desc, B.desc))
    # borda
    for it in its:
        if it.desc.startswith(("trilha", "via")):
            x0, y0, x1, y1 = it.caixa
            if x0 < borda or y0 < borda or x1 > placa.W - borda or y1 > placa.H - borda:
                violacoes.append((0, borda, it.desc, "borda"))
            for (a0, b0, a1, b1) in placa.furos_borda:
                if x0 < a1 + borda and a0 - borda < x1 and y0 < b1 + borda and b0 - borda < y1:
                    violacoes.append((0, borda, it.desc, "rasgo"))
    violacoes.sort()
    return violacoes[:max_rel], len(violacoes)


def continuidade(placa, trilhas, vias, ignorar=("/GND",)):
    """Redes partidas (cada pedaço com pelo menos um pad), sem contar zonas."""
    its = itens(placa, trilhas, vias)
    por_rede = defaultdict(list)
    for k, it in enumerate(its):
        if it.rede and it.rede not in ignorar and not it.rede.startswith("unconnected"):
            por_rede[it.rede].append(k)
    partidas = {}
    for rede, ks in por_rede.items():
        pai = {k: k for k in ks}

        def acha(k):
            while pai[k] != k:
                pai[k] = pai[pai[k]]
                k = pai[k]
            return k
        for i in range(len(ks)):
            for j in range(i + 1, len(ks)):
                A, B = its[ks[i]], its[ks[j]]
                if not (A.camadas & B.camadas):
                    continue
                if A.caixa[0] > B.caixa[2] or B.caixa[0] > A.caixa[2] or A.caixa[1] > B.caixa[3] or B.caixa[1] > A.caixa[3]:
                    continue
                if distancia(A.forma, B.forma) <= 1e-3:
                    pai[acha(ks[i])] = acha(ks[j])
        grupos = defaultdict(list)
        for k in ks:
            grupos[acha(k)].append(its[k].desc)
        com_pad = [g for g in grupos.values() if any(not d.startswith(("trilha", "via")) for d in g)]
        if len(com_pad) > 1:
            partidas[rede] = [[d for d in g if not d.startswith(("trilha", "via"))] for g in com_pad]
    return partidas
