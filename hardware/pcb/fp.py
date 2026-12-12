"""Footprints da biblioteca do KiCad: leitura, pads e geometria na placa."""
import math
import os

from sexpr import Sym, filho, filhos, ler

# Pasta de footprints do KiCad 10. No Windows é a padrão da instalação; em outro lugar,
# defina KICAD10_FOOTPRINT_DIR.
PADRAO_WIN = r"C:\Program Files\KiCad\10.0\share\kicad\footprints"
DIR_FP = os.environ.get("KICAD10_FOOTPRINT_DIR", PADRAO_WIN)

_cache = {}


class Pad:
    def __init__(self, e):
        self.raw = e
        self.num = str(e[1])
        self.tipo = str(e[2])        # smd, thru_hole, np_thru_hole, connect
        self.forma = str(e[3])       # rect, roundrect, circle, oval, custom, trapezoid
        at = filho(e, "at")
        self.lx, self.ly = float(at[1]), float(at[2])
        self.lrot = float(at[3]) if len(at) > 3 else 0.0
        sz = filho(e, "size")
        self.w, self.h = float(sz[1]), float(sz[2])
        dr = filho(e, "drill")
        self.drill = 0.0
        if dr is not None:
            nums = [x for x in dr[1:] if not isinstance(x, list)]
            nums = [x for x in nums if x != "oval"]
            self.drill = float(nums[0]) if nums else 0.0
        lay = filho(e, "layers")
        self.camadas = [str(x) for x in lay[1:]] if lay else []
        if self.forma == "custom":
            self._caixa_custom(e)

    def _caixa_custom(self, e):
        """Pad customizado: usa a caixa envolvente das primitivas (conservador)."""
        xs = [-self.w / 2, self.w / 2]
        ys = [-self.h / 2, self.h / 2]
        prim = filho(e, "primitives")
        for g in (prim or [])[1:]:
            if not isinstance(g, list):
                continue
            if g[0] == "gr_circle":
                c, f = filho(g, "center"), filho(g, "end")
                cx, cy = float(c[1]), float(c[2])
                r = math.hypot(float(f[1]) - cx, float(f[2]) - cy)
                xs += [cx - r, cx + r]
                ys += [cy - r, cy + r]
            pts = filho(g, "pts")
            if pts:
                for xy in filhos(pts, "xy"):
                    xs.append(float(xy[1]))
                    ys.append(float(xy[2]))
        # caixa em coordenadas do pad (sem rotação própria: lrot = 0 nos usados)
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        self.ancora_l = (self.lx, self.ly)   # a âncora sempre tem cobre
        self.lx += (x0 + x1) / 2
        self.ly += (y0 + y1) / 2
        self.w, self.h = x1 - x0, y1 - y0
        self.forma = "rect"

    def cobre(self):
        """Camadas de cobre (F.Cu / B.Cu) em que o pad existe."""
        c = set()
        for l in self.camadas:
            if l in ("*.Cu", "F&B.Cu"):
                c |= {"F.Cu", "B.Cu"}
            elif l in ("F.Cu", "B.Cu"):
                c.add(l)
        return c


class Footprint:
    def __init__(self, lib_nome):
        self.lib_nome = lib_nome
        lib, nome = lib_nome.split(":", 1)
        caminho = os.path.join(DIR_FP, lib + ".pretty", nome + ".kicad_mod")
        self.raw = ler(open(caminho, encoding="utf-8").read())
        self.pads = [Pad(p) for p in filhos(self.raw, "pad")]
        self.crt = self._courtyard()

    def _courtyard(self):
        xs, ys = [], []
        for g in self.raw:
            if not (isinstance(g, list) and g and str(g[0]).startswith("fp_")):
                continue
            lay = filho(g, "layer")
            if not lay or lay[1] != "F.CrtYd":
                continue
            if g[0] == "fp_circle":
                c, f = filho(g, "center"), filho(g, "end")
                cx, cy = float(c[1]), float(c[2])
                r = math.hypot(float(f[1]) - cx, float(f[2]) - cy)
                xs += [cx - r, cx + r]
                ys += [cy - r, cy + r]
                continue
            for k in ("start", "end", "mid", "center"):
                p = filho(g, k)
                if p:
                    xs.append(float(p[1]))
                    ys.append(float(p[2]))
            pts = filho(g, "pts")
            if pts:
                for xy in filhos(pts, "xy"):
                    xs.append(float(xy[1]))
                    ys.append(float(xy[2]))
        if not xs:  # sem courtyard: usa os pads
            for p in self.pads:
                xs += [p.lx - p.w / 2, p.lx + p.w / 2]
                ys += [p.ly - p.h / 2, p.ly + p.h / 2]
        return (min(xs), min(ys), max(xs), max(ys))


def carregar(lib_nome):
    if lib_nome not in _cache:
        _cache[lib_nome] = Footprint(lib_nome)
    return _cache[lib_nome]


def girar(px, py, rot):
    """Rotação do KiCad (graus, anti-horária na tela com Y para baixo)."""
    r = math.radians(rot)
    c, s = round(math.cos(r), 12), round(math.sin(r), 12)
    return px * c + py * s, -px * s + py * c


class PadPlaca:
    """Pad já posicionado na placa (retângulo alinhado aos eixos ou círculo/oval)."""

    def __init__(self, ref, pad, X, Y, rot, rede):
        self.ref = ref
        self.pad = pad
        self.num = pad.num
        dx, dy = girar(pad.lx, pad.ly, rot)
        self.x, self.y = X + dx, Y + dy
        if getattr(pad, "ancora_l", None):
            ax, ay = girar(pad.ancora_l[0], pad.ancora_l[1], rot)
            self.ancora = (X + ax, Y + ay)
        ang = (pad.lrot + rot) % 180
        if abs(ang - 90) < 1e-6:
            self.w, self.h = pad.h, pad.w
        else:
            self.w, self.h = pad.w, pad.h
        self.forma = pad.forma
        self.camadas = pad.cobre()
        self.drill = pad.drill
        self.rede = rede
        self.tht = pad.tipo == "thru_hole"
        self.npth = pad.tipo == "np_thru_hole"
        if self.npth:
            self.rede = None

    def caixa(self):
        return (self.x - self.w / 2, self.y - self.h / 2, self.x + self.w / 2, self.y + self.h / 2)

    def contem(self, px, py, folga=0.0):
        """Ponto dentro do cobre do pad (com folga extra)."""
        dx, dy = abs(px - self.x), abs(py - self.y)
        hw, hh = self.w / 2 + folga, self.h / 2 + folga
        if self.forma == "circle":
            return math.hypot(dx, dy) <= self.w / 2 + folga
        if self.forma == "oval":
            if self.w >= self.h:
                r = self.h / 2
                ex = max(0.0, dx - (self.w / 2 - r))
                return math.hypot(ex, dy) <= r + folga
            r = self.w / 2
            ey = max(0.0, dy - (self.h / 2 - r))
            return math.hypot(dx, ey) <= r + folga
        return dx <= hw and dy <= hh

    def como_capsula(self):
        """Forma para medir distâncias: ('ret', x0,y0,x1,y1) ou ('cap', ax,ay,bx,by,r)."""
        if self.forma == "circle":
            return ("cap", self.x, self.y, self.x, self.y, self.w / 2)
        if self.forma == "oval":
            if self.w >= self.h:
                r = self.h / 2
                return ("cap", self.x - (self.w / 2 - r), self.y, self.x + (self.w / 2 - r), self.y, r)
            r = self.w / 2
            return ("cap", self.x, self.y - (self.h / 2 - r), self.x, self.y + (self.h / 2 - r), r)
        return ("ret",) + self.caixa()


def caixa_courtyard(fp, X, Y, rot):
    x0, y0, x1, y1 = fp.crt
    pts = [girar(x, y, rot) for x, y in ((x0, y0), (x1, y0), (x0, y1), (x1, y1))]
    xs = [X + p[0] for p in pts]
    ys = [Y + p[1] for p in pts]
    return (min(xs), min(ys), max(xs), max(ys))


# ------------------------------------------------------------------ distâncias
def _dist_ponto_seg(px, py, ax, ay, bx, by):
    vx, vy = bx - ax, by - ay
    L = vx * vx + vy * vy
    t = 0.0 if L == 0 else max(0.0, min(1.0, ((px - ax) * vx + (py - ay) * vy) / L))
    return math.hypot(px - (ax + t * vx), py - (ay + t * vy))


def _segs_cruzam(a, b, c, d):
    def orient(p, q, r):
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    o1, o2, o3, o4 = orient(a, b, c), orient(a, b, d), orient(c, d, a), orient(c, d, b)
    return (o1 * o2 < 0) and (o3 * o4 < 0)


def _dist_seg_seg(a, b, c, d):
    if _segs_cruzam(a, b, c, d):
        return 0.0
    return min(_dist_ponto_seg(a[0], a[1], c[0], c[1], d[0], d[1]),
               _dist_ponto_seg(b[0], b[1], c[0], c[1], d[0], d[1]),
               _dist_ponto_seg(c[0], c[1], a[0], a[1], b[0], b[1]),
               _dist_ponto_seg(d[0], d[1], a[0], a[1], b[0], b[1]))


def _dist_seg_ret(a, b, r):
    x0, y0, x1, y1 = r
    dentro = lambda p: x0 <= p[0] <= x1 and y0 <= p[1] <= y1
    if dentro(a) or dentro(b):
        return 0.0
    cantos = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    m = float("inf")
    for i in range(4):
        m = min(m, _dist_seg_seg(a, b, cantos[i], cantos[(i + 1) % 4]))
    return m


def distancia(f1, f2):
    """Distância entre bordas de duas formas ('ret' ou 'cap'). 0 se tocam."""
    if f1[0] == "ret" and f2[0] == "ret":
        dx = max(0.0, max(f1[1], f2[1]) - min(f1[3], f2[3]))
        dy = max(0.0, max(f1[2], f2[2]) - min(f1[4], f2[4]))
        return math.hypot(dx, dy)
    if f1[0] == "ret":
        f1, f2 = f2, f1
    if f2[0] == "ret":
        _, ax, ay, bx, by, r = f1
        return max(0.0, _dist_seg_ret((ax, ay), (bx, by), f2[1:]) - r)
    _, ax, ay, bx, by, r1 = f1
    _, cx, cy, dx_, dy_, r2 = f2
    return max(0.0, _dist_seg_seg((ax, ay), (bx, by), (cx, cy), (dx_, dy_)) - r1 - r2)
