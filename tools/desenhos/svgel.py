"""Símbolos elétricos simples (estilo IEC) para gerar os diagramas do quadro em SVG.

Não é um CAD: são desenhos de referência, gerados por código para ficarem
consistentes e fáceis de atualizar. Unidade = 1 px no viewBox (~0,26 mm na A4).
"""
from xml.sax.saxutils import escape

FONTE = "font-family='Arial,Helvetica,sans-serif'"


class Desenho:
    def __init__(self, largura, altura, titulo, subtitulo=""):
        self.l = largura
        self.a = altura
        self.el = []
        self.titulo = titulo
        self.subtitulo = subtitulo

    # ------------------------------------------------------------ primitivas
    def linha(self, x1, y1, x2, y2, w=1.6, cor="#111", tracejado=False):
        d = " stroke-dasharray='6 4'" if tracejado else ""
        self.el.append(f"<line x1='{x1}' y1='{y1}' x2='{x2}' y2='{y2}' stroke='{cor}' stroke-width='{w}'{d}/>")

    def poli(self, pts, w=1.6, cor="#111", fechado=False, preench="none"):
        p = " ".join(f"{x},{y}" for x, y in pts)
        tag = "polygon" if fechado else "polyline"
        self.el.append(f"<{tag} points='{p}' fill='{preench}' stroke='{cor}' stroke-width='{w}'/>")

    def ret(self, x, y, l, a, w=1.6, cor="#111", preench="none", rx=0, tracejado=False):
        d = " stroke-dasharray='6 4'" if tracejado else ""
        self.el.append(f"<rect x='{x}' y='{y}' width='{l}' height='{a}' rx='{rx}' fill='{preench}' "
                       f"stroke='{cor}' stroke-width='{w}'{d}/>")

    def circ(self, x, y, r, w=1.6, cor="#111", preench="none"):
        self.el.append(f"<circle cx='{x}' cy='{y}' r='{r}' fill='{preench}' stroke='{cor}' stroke-width='{w}'/>")

    def texto(self, x, y, t, tam=12, anc="start", peso="normal", cor="#111", rot=0):
        r = f" transform='rotate({rot} {x} {y})'" if rot else ""
        self.el.append(f"<text x='{x}' y='{y}' font-size='{tam}' text-anchor='{anc}' font-weight='{peso}' "
                       f"fill='{cor}' {FONTE}{r}>{escape(t)}</text>")

    def ponto(self, x, y):
        self.circ(x, y, 3, w=0, preench="#111")

    # ------------------------------------------------------------ símbolos (verticais, de cima para baixo)
    def contato_na(self, x, y, rot="", h=40):
        """Contato NA vertical entre (x,y) e (x,y+h)."""
        self.linha(x, y, x, y + h * 0.3)
        self.linha(x, y + h * 0.7, x, y + h)
        self.linha(x, y + h * 0.7, x - h * 0.28, y + h * 0.32)
        if rot:
            self.texto(x + 10, y + h * 0.55, rot, 11)

    def contato_nf(self, x, y, rot="", h=40):
        self.linha(x, y, x, y + h * 0.3)
        self.linha(x, y + h * 0.7, x, y + h)
        self.linha(x, y + h * 0.7, x + h * 0.32, y + h * 0.28)
        self.linha(x, y + h * 0.3, x + h * 0.28, y + h * 0.3)
        if rot:
            self.texto(x + 16, y + h * 0.55, rot, 11)

    def botao(self, x, y, nf=False, rot="", h=40, cogumelo=False):
        if nf:
            self.contato_nf(x, y, "", h)
        else:
            self.contato_na(x, y, "", h)
        # atuador
        xm = x - h * 0.15
        self.linha(xm, y + h * 0.5, xm - 18, y + h * 0.5, w=1.2, tracejado=True)
        if cogumelo:
            self.poli([(xm - 18, y + h * 0.3), (xm - 24, y + h * 0.5), (xm - 18, y + h * 0.7)], w=1.6)
        else:
            self.linha(xm - 18, y + h * 0.38, xm - 18, y + h * 0.62)
        if rot:
            self.texto(x + 12 + (16 if nf else 0), y + h * 0.55, rot, 11)

    def bobina(self, x, y, rot="", h=40, l=28):
        self.linha(x, y, x, y + (h - 20) / 2)
        self.ret(x - l / 2, y + (h - 20) / 2, l, 20)
        self.linha(x, y + (h + 20) / 2, x, y + h)
        if rot:
            self.texto(x + l / 2 + 6, y + h / 2 + 4, rot, 11)

    def fusivel(self, x, y, rot="", h=40):
        self.linha(x, y, x, y + 8)
        self.ret(x - 6, y + 8, 12, h - 16)
        self.linha(x, y + 8, x, y + h - 8, w=1)
        self.linha(x, y + h - 8, x, y + h)
        if rot:
            self.texto(x + 12, y + h / 2 + 4, rot, 11)

    def disjuntor(self, x, y, rot="", h=40):
        self.linha(x, y, x, y + h * 0.3)
        self.linha(x, y + h * 0.7, x, y + h)
        self.linha(x, y + h * 0.7, x - h * 0.28, y + h * 0.32)
        self.linha(x - 5, y + h * 0.25, x + 5, y + h * 0.35, w=1.3)
        self.linha(x - 5, y + h * 0.35, x + 5, y + h * 0.25, w=1.3)
        if rot:
            self.texto(x + 10, y + h * 0.55, rot, 11)

    def termico(self, x, y, rot="", h=40):
        """Contato NF do relé térmico (95-96)."""
        self.contato_nf(x, y, "", h)
        self.poli([(x - 14, y + h * 0.42), (x - 10, y + h * 0.42), (x - 10, y + h * 0.58), (x - 6, y + h * 0.58)], w=1.2)
        if rot:
            self.texto(x + 16, y + h * 0.55, rot, 11)

    def borne(self, x, y, rot="", lado="d"):
        self.circ(x, y, 4.5, w=1.4, preench="#fff")
        if rot:
            if lado == "d":
                self.texto(x + 8, y + 4, rot, 10, cor="#1a4d8f")
            else:
                self.texto(x - 8, y + 4, rot, 10, anc="end", cor="#1a4d8f")

    def terra(self, x, y):
        self.linha(x, y, x, y + 8)
        self.linha(x - 10, y + 8, x + 10, y + 8)
        self.linha(x - 6, y + 12, x + 6, y + 12)
        self.linha(x - 2, y + 16, x + 2, y + 16)

    def motor(self, x, y, rot="M"):
        self.circ(x, y, 18)
        self.texto(x, y + 5, rot, 13, anc="middle", peso="bold")

    def solenoide(self, x, y, rot="", h=40):
        self.bobina(x, y, "", h, l=22)
        self.linha(x - 11, y + (h - 20) / 2 + 20, x + 11, y + (h - 20) / 2, w=1)
        if rot:
            self.texto(x + 18, y + h / 2 + 4, rot, 10)

    def bloco(self, x, y, l, a, titulo, linhas=(), cor="#111", preench="#f6f8f5", tam=11):
        self.ret(x, y, l, a, preench=preench, cor=cor, rx=4)
        self.texto(x + l / 2, y + 16, titulo, tam + 1, anc="middle", peso="bold")
        for i, t in enumerate(linhas):
            self.texto(x + l / 2, y + 32 + i * 14, t, tam - 1, anc="middle", cor="#333")

    def nota(self, x, y, linhas, tam=11, larg=None, cor="#333"):
        for i, t in enumerate(linhas):
            self.texto(x, y + i * (tam + 4), t, tam, cor=cor)

    # ------------------------------------------------------------ hidráulica (tubo horizontal em y)
    def seta(self, x, y, dx=1, cor="#1a4d8f", tam=7):
        """Seta do sentido do fluxo, apontando para +x (dx=1) ou -x (dx=-1) ou +y (dx=2)."""
        if dx == 2:
            self.poli([(x - tam, y - tam), (x + tam, y - tam), (x, y + tam)], w=0, fechado=True, preench=cor)
        elif dx == -2:
            self.poli([(x - tam, y + tam), (x + tam, y + tam), (x, y - tam)], w=0, fechado=True, preench=cor)
        else:
            self.poli([(x - tam * dx, y - tam), (x + tam * dx, y), (x - tam * dx, y + tam)], w=0, fechado=True,
                      preench=cor)

    def valvula(self, x, y, tipo="registro", rot="", vertical=False, tam=11, cor="#111"):
        """Válvula no tubo: registro (gaveta), retencao, solenoide, esfera."""
        t = tam
        if vertical:
            pts1 = [(x - t, y - t), (x + t, y - t), (x, y)]
            pts2 = [(x - t, y + t), (x + t, y + t), (x, y)]
        else:
            pts1 = [(x - t, y - t), (x - t, y + t), (x, y)]
            pts2 = [(x + t, y - t), (x + t, y + t), (x, y)]
        if tipo == "retencao":
            self.poli(pts1, w=1.6, cor=cor, fechado=True, preench="#fff")
            self.poli(pts2, w=1.6, cor=cor, fechado=True, preench=cor)
        else:
            self.poli(pts1, w=1.6, cor=cor, fechado=True, preench="#fff")
            self.poli(pts2, w=1.6, cor=cor, fechado=True, preench="#fff")
        if tipo == "esfera":
            self.circ(x, y, t * 0.45, w=1.4, cor=cor, preench="#fff")
        if tipo in ("registro", "solenoide"):
            hx, hy = (x + t + 2, y) if vertical else (x, y - t - 2)
            self.linha(x, y, hx, hy, w=1.4, cor=cor)
            if tipo == "registro":
                if vertical:
                    self.linha(hx, hy - 6, hx, hy + 6, w=1.6, cor=cor)
                else:
                    self.linha(hx - 6, hy, hx + 6, hy, w=1.6, cor=cor)
            else:
                if vertical:
                    self.ret(hx, hy - 7, 14, 14, w=1.4, cor=cor, preench="#e8f0fb")
                    self.texto(hx + 7, hy + 4, "S", 9, anc="middle", peso="bold", cor=cor)
                else:
                    self.ret(hx - 7, hy - 14, 14, 14, w=1.4, cor=cor, preench="#e8f0fb")
                    self.texto(hx, hy - 3, "S", 9, anc="middle", peso="bold", cor=cor)
        if rot:
            if vertical:
                self.texto(x - t - 6, y + 4, rot, 10, anc="end")
            else:
                self.texto(x, y + t + 14, rot, 10, anc="middle")

    def bomba(self, x, y, r=22, rot="", cor="#111"):
        self.circ(x, y, r, w=1.8, cor=cor, preench="#fff")
        self.poli([(x - r * 0.55, y - r * 0.75), (x + r * 0.95, y), (x - r * 0.55, y + r * 0.75)], w=1.4, cor=cor)
        if rot:
            self.texto(x, y + r + 16, rot, 11, anc="middle", peso="bold")

    def manometro(self, x, y, letra="P", cor="#111", preench="#fff", h=26):
        """Instrumento sobre o tubo em (x, y): haste e círculo com a letra."""
        self.linha(x, y, x, y - h, w=1.6, cor=cor)
        self.circ(x, y - h - 11, 11, w=1.6, cor=cor, preench=preench)
        self.texto(x, y - h - 7, letra, 11, anc="middle", peso="bold", cor=cor)

    def etiqueta(self, x, y, t, cor="#1a4d8f", preench="#e8f0fb", tam=10, anc="middle"):
        """Etiqueta arredondada (saída/entrada da placa), centrada em (x, y)."""
        l = 7 + len(t) * tam * 0.62
        x0 = x - l / 2 if anc == "middle" else (x if anc == "start" else x - l)
        self.ret(x0, y - tam + 1, l, tam + 7, w=1.1, cor=cor, preench=preench, rx=6)
        self.texto(x0 + l / 2, y + 3, t, tam, anc="middle", peso="bold", cor=cor)

    def tanque(self, x, y, l, a, rot="", sub="", agitador=True, nivel=0.55):
        """Tanque com calda (x,y canto superior esquerdo) e agitador por cima."""
        self.ret(x, y, l, a, w=1.8, preench="#fff", rx=6)
        yn = y + a * (1 - nivel)
        self.ret(x + 2, yn, l - 4, a - (yn - y) - 2, w=0, preench="#d9e8f7", rx=4)
        if agitador:
            xm = x + l / 2
            self.linha(xm, y - 18, xm, y + a - 22, w=1.6)
            self.poli([(xm - 14, y + a - 26), (xm, y + a - 20), (xm + 14, y + a - 26)], w=1.6)
            self.poli([(xm - 14, y + a - 14), (xm, y + a - 20), (xm + 14, y + a - 14)], w=1.6)
            self.circ(xm, y - 32, 14, w=1.6, preench="#fff")
            self.texto(xm, y - 28, "M", 11, anc="middle", peso="bold")
        if rot:
            self.texto(x + l / 2, y + a + 16, rot, 11, anc="middle", peso="bold")
        if sub:
            self.texto(x + l / 2, y + a + 30, sub, 9.5, anc="middle", cor="#333")

    def filtro(self, x, y, l, a, rot="", sub=""):
        """Filtro (caixa com tela) centrado no tubo em y."""
        self.ret(x, y - a / 2, l, a, w=1.8, preench="#fff", rx=8)
        for k in range(1, 6):
            xx = x + l * k / 6
            self.linha(xx, y - a / 2 + 6, xx, y + a / 2 - 6, w=0.8, cor="#888")
        self.linha(x + 6, y + a / 2 - 6, x + l - 6, y - a / 2 + 6, w=1.2, cor="#555")
        if rot:
            self.texto(x + l / 2, y - a / 2 - 8, rot, 10.5, anc="middle", peso="bold")
        if sub:
            self.texto(x + l / 2, y + a / 2 + 14, sub, 9.5, anc="middle", cor="#333")

    # ------------------------------------------------------------ saída
    def salvar(self, caminho, rodape=""):
        m = []
        m.append(f"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 {self.l} {self.a}' "
                 f"width='{self.l}' height='{self.a}'>")
        m.append(f"<rect x='0' y='0' width='{self.l}' height='{self.a}' fill='#ffffff'/>")
        # margem e carimbo
        m.append(f"<rect x='10' y='10' width='{self.l - 20}' height='{self.a - 20}' fill='none' stroke='#111' stroke-width='1.2'/>")
        m.append(f"<text x='24' y='38' font-size='18' font-weight='bold' {FONTE}>{escape(self.titulo)}</text>")
        if self.subtitulo:
            m.append(f"<text x='24' y='58' font-size='12' fill='#444' {FONTE}>{escape(self.subtitulo)}</text>")
        cx, cy = self.l - 330, self.a - 62
        m.append(f"<rect x='{cx}' y='{cy}' width='310' height='42' fill='#fff' stroke='#111' stroke-width='1'/>")
        m.append(f"<text x='{cx + 8}' y='{cy + 17}' font-size='11' font-weight='bold' {FONTE}>Controlador de irrigação e fertirrigação</text>")
        m.append(f"<text x='{cx + 8}' y='{cy + 33}' font-size='10' fill='#444' {FONTE}>{escape(rodape or 'siir-renew · desenho de referência, sem escala')}</text>")
        m.extend(self.el)
        m.append("</svg>")
        with open(caminho, "w", encoding="utf-8") as f:
            f.write("\n".join(m))
