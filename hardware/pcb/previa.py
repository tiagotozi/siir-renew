"""Desenho de conferência (PNG) da placa: courtyards, pads, trilhas e ratsnest."""
import math

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.patches import Circle, Rectangle  # noqa: E402


def mst(pts):
    if len(pts) < 2:
        return []
    dentro = [0]
    fora = set(range(1, len(pts)))
    arestas = []
    while fora:
        melhor = None
        for i in dentro:
            for j in fora:
                d = math.hypot(pts[i][0] - pts[j][0], pts[i][1] - pts[j][1])
                if melhor is None or d < melhor[0]:
                    melhor = (d, i, j)
        _, i, j = melhor
        arestas.append((pts[i], pts[j]))
        dentro.append(j)
        fora.discard(j)
    return arestas


def desenhar(placa, caminho, trilhas=(), vias=(), ratsnest=True, zonas=(), escala=9, titulo=""):
    fig = plt.figure(figsize=(placa.W / 25.4 * escala / 3, placa.H / 25.4 * escala / 3), dpi=110)
    ax = fig.add_axes([0, 0, 1, 1])
    ax.set_xlim(-2, placa.W + 2)
    ax.set_ylim(placa.H + 2, -2)
    ax.set_aspect("equal")
    ax.axis("off")
    ax.add_patch(Rectangle((0, 0), placa.W, placa.H, fill=False, lw=1.5, ec="#222"))
    for (x0, y0, x1, y1) in placa.furos_borda:
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fc="#fff", ec="#222", lw=1))
    for z in zonas:
        xs = [p[0] for p in z["pts"]] + [z["pts"][0][0]]
        ys = [p[1] for p in z["pts"]] + [z["pts"][0][1]]
        ax.plot(xs, ys, color=z.get("cor", "#aaa"), lw=0.8, ls="--")
    for b in placa.bloqueios:
        ax.add_patch(Rectangle((b[0], b[1]), b[2] - b[0], b[3] - b[1], fc="#f4e0e0", ec="none"))
    for i in placa.inst.values():
        if not i.colocado:
            continue
        x0, y0, x1, y1 = i.caixa()
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fill=False, lw=0.5, ec="#999"))
        ax.text((x0 + x1) / 2, (y0 + y1) / 2, i.ref, fontsize=4.2, ha="center", va="center", color="#444")
    for t in trilhas:
        cor = "#c0392b" if t["camada"] == "F.Cu" else "#2471a3"
        ax.plot([t["x0"], t["x1"]], [t["y0"], t["y1"]], color=cor, lw=max(0.3, t["w"] * escala * 0.9),
                solid_capstyle="round", alpha=0.85)
    for v in vias:
        ax.add_patch(Circle((v["x"], v["y"]), v["d"] / 2, fc="#999", ec="#333", lw=0.3))
    for p in placa.todos_pads():
        cor = "#d4a017" if p.tht else "#e67e22"
        if p.rede and p.rede.endswith("GND"):
            cor = "#7f8c8d"
        if p.forma == "circle":
            ax.add_patch(Circle((p.x, p.y), p.w / 2, fc=cor, ec="none", alpha=0.9))
        else:
            ax.add_patch(Rectangle((p.x - p.w / 2, p.y - p.h / 2), p.w, p.h, fc=cor, ec="none", alpha=0.9))
    if ratsnest:
        for rede, pads in placa.redes().items():
            if rede.startswith("unconnected") or rede.endswith("/GND"):
                continue
            for a, b in mst([(p.x, p.y) for p in pads]):
                ax.plot([a[0], b[0]], [a[1], b[1]], color="#16a085", lw=0.3, alpha=0.6)
    for (x, y, t, tam, cam, rot) in placa.textos:
        ax.text(x, y, t, fontsize=tam * 3, color="#555", ha="center", va="center", rotation=rot)
    if titulo:
        ax.text(1, -1, titulo, fontsize=7, va="bottom")
    fig.savefig(caminho)
    plt.close(fig)
