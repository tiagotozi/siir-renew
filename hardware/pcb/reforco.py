"""Reforço mecânico das ligações: "gotas" (teardrops) na entrada das trilhas nos pads e nas vias.

A gota alarga a trilha logo na entrada do pad. Sem ela, a junção trilha-pad é o ponto mais fraco
da placa: com vibração (bomba, contator), dilatação térmica e furo um pouco deslocado, a trilha
fina trinca justamente ali. Cada gota é feita de trilhas extras da mesma rede, abrindo em leque a
partir da trilha até a largura do pad, e só entra se respeitar todas as folgas da placa.
"""
import math
from collections import defaultdict

import drc
from fp import distancia


def _grade(itens, passo):
    g = defaultdict(list)
    for k, it in enumerate(itens):
        x0, y0, x1, y1 = it.caixa
        for gx in range(int(x0 // passo), int(x1 // passo) + 1):
            for gy in range(int(y0 // passo), int(y1 // passo) + 1):
                g[(gx, gy)].append(k)
    return g


def lagrimas(placa, trilhas, vias, folga_de, alcance=1.5, borda=0.3, log=True):
    """Acrescenta as gotas em `trilhas` (no lugar). folga_de igual à de drc.conferir.
    alcance: maior folga exigida na placa (mm)."""
    its = drc.itens(placa, trilhas, vias)
    passo = 2.0
    grade = _grade(its, passo)
    pads_rede = defaultdict(list)
    for p in placa.todos_pads():
        if p.rede:
            pads_rede[p.rede].append(p)
    vias_rede = defaultdict(list)
    for v in vias:
        vias_rede[v["rede"]].append(v)

    def livre(t):
        item = drc.Item(("cap", t["x0"], t["y0"], t["x1"], t["y1"], t["w"] / 2), t["rede"], {t["camada"]},
                        f"trilha {t['rede']} {t['camada']} gota")
        x0, y0, x1, y1 = item.caixa
        if x0 < borda or y0 < borda or x1 > placa.W - borda or y1 > placa.H - borda:
            return False
        for (a0, b0, a1, b1) in placa.furos_borda:
            if distancia(("ret", a0, b0, a1, b1), item.forma) < borda + 0.05:
                return False
        vistos = set()
        m = alcance + 0.1
        for gx in range(int((x0 - m) // passo), int((x1 + m) // passo) + 1):
            for gy in range(int((y0 - m) // passo), int((y1 + m) // passo) + 1):
                for k in grade.get((gx, gy), ()):
                    if k in vistos:
                        continue
                    vistos.add(k)
                    o = its[k]
                    if o.rede == item.rede and o.rede is not None:
                        continue
                    if not (o.camadas & item.camadas):
                        continue
                    exig = folga_de(item.rede, o.rede, item, o)
                    if o.rede is None:
                        exig = max(exig, 0.3)
                    if distancia(item.forma, o.forma) < exig + 0.01:
                        return False
        return True

    def registrar(t):
        item = drc.Item(("cap", t["x0"], t["y0"], t["x1"], t["y1"], t["w"] / 2), t["rede"], {t["camada"]}, "gota")
        its.append(item)
        k = len(its) - 1
        x0, y0, x1, y1 = item.caixa
        for gx in range(int(x0 // passo), int(x1 // passo) + 1):
            for gy in range(int(y0 // passo), int(y1 // passo) + 1):
                grade[(gx, gy)].append(k)

    novas = []
    n_gotas = 0
    for t in list(trilhas):
        w = t["w"]
        for (ex, ey, ox, oy) in ((t["x0"], t["y0"], t["x1"], t["y1"]), (t["x1"], t["y1"], t["x0"], t["y0"])):
            comp = math.hypot(ox - ex, oy - ey)
            if comp < 0.1:
                continue
            ux, uy = (ox - ex) / comp, (oy - ey) / comp
            nx_, ny_ = -uy, ux
            alvo = None
            for p in pads_rede.get(t["rede"], ()):
                if t["camada"] in p.camadas and p.contem(ex, ey) and not p.contem(ox, oy):
                    alvo = p
                    break
            if alvo is not None:
                p = alvo
                # ponto onde a trilha sai do pad (bisseção)
                a, b = 0.0, comp
                for _ in range(30):
                    m = (a + b) / 2
                    if p.contem(ex + ux * m, ey + uy * m):
                        a = m
                    else:
                        b = m
                bx, by = ex + ux * a, ey + uy * a
                if p.forma == "circle":
                    largura = p.w
                else:
                    largura = p.h if abs(ux) >= abs(uy) else p.w

                def dentro(x, y, r, p=p):
                    return p.contem(x, y, -r)
            else:
                v = next((v for v in vias_rede.get(t["rede"], ()) if math.hypot(v["x"] - ex, v["y"] - ey) < 0.02),
                         None)
                if v is None:
                    continue
                largura = v["d"]
                bx, by = v["x"] + ux * v["d"] / 2, v["y"] + uy * v["d"] / 2

                def dentro(x, y, r, v=v):
                    return math.hypot(x - v["x"], y - v["y"]) <= v["d"] / 2 - r + 1e-6
            if largura < w * 1.3:
                continue
            resto = comp - math.hypot(bx - ex, by - ey)
            L = min(max(0.5 * largura, w), 1.2, 0.8 * resto)
            if L < 0.3:
                continue
            for fator in (0.9, 0.7, 0.5):
                larg_g = min(largura, 2.5) * fator
                meia = (larg_g - w) / 2
                if meia < 0.05:
                    break
                n_pernas = int(math.ceil(2 * meia / (0.6 * w)))
                ks = [-meia + 2 * meia * i / n_pernas for i in range(n_pernas + 1)]
                pernas = []
                ok = True
                tx, ty = bx + ux * L, by + uy * L
                for k in ks:
                    if abs(k) < 1e-6:
                        continue
                    for recuo in (w / 2 + 0.05, w + 0.05, 1.5 * w):
                        sx, sy = bx - ux * recuo + nx_ * k, by - uy * recuo + ny_ * k
                        if dentro(sx, sy, w / 2):
                            break
                    else:
                        ok = False
                        break
                    pernas.append(dict(x0=round(sx, 4), y0=round(sy, 4), x1=round(tx, 4), y1=round(ty, 4), w=w,
                                       camada=t["camada"], rede=t["rede"], gota=True))
                if not ok or not pernas:
                    continue
                if all(livre(pp) for pp in pernas):
                    for pp in pernas:
                        registrar(pp)
                    novas += pernas
                    n_gotas += 1
                    break
    trilhas.extend(novas)
    if log:
        print(f"  gotas (teardrops): {n_gotas} entradas reforçadas, {len(novas)} trechos")
    return n_gotas
