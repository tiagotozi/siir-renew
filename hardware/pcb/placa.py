"""Modelo da placa: componentes do esquemático, posições, redes e posicionamento automático."""
import math
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(AQUI))  # hardware/ (gerar_kicad)

import fp as F  # noqa: E402


def nome_rede(rede):
    """Nome da rede como o KiCad dá a um rótulo local na folha raiz."""
    return "/" + rede


def nome_desligado(ref, nome_pino, num):
    if nome_pino == "":
        return f"unconnected-({ref}-Pad{num})"
    nome_pino = nome_pino.replace("/", "{slash}")
    return f"unconnected-({ref}-{nome_pino}-Pad{num})"


class Inst:
    def __init__(self, parte):
        self.ref = parte["ref"]
        self.simb = parte["simb"]
        self.valor = parte["valor"]
        self.lib = parte["fp"]
        self.desc = parte["desc"]
        self.dnp = parte.get("dnp", False)
        self.fp = F.carregar(self.lib)
        nomes = dict(self.simb.esq + self.simb.dir)
        self.redes = {}
        for pino, rede in parte["lig"].items():
            if rede is None:
                self.redes[pino] = nome_desligado(self.ref, nomes.get(pino, ""), pino)
            else:
                self.redes[pino] = nome_rede(rede)
        self.x = self.y = None
        self.rot = 0
        self.fixo = False
        self.regiao = None

    @property
    def colocado(self):
        return self.x is not None

    def pads(self):
        out = []
        for p in self.fp.pads:
            if not p.cobre():
                continue
            rede = self.redes.get(p.num) if p.num else None
            out.append(F.PadPlaca(self.ref, p, self.x, self.y, self.rot, rede))
        return out

    def caixa(self, x=None, y=None, rot=None):
        return F.caixa_courtyard(self.fp, self.x if x is None else x, self.y if y is None else y,
                                 self.rot if rot is None else rot)


class PlacaPCB:
    def __init__(self, nome, partes, largura, altura):
        self.nome = nome
        self.W, self.H = largura, altura
        self.inst = {}
        self.ordem = []
        for p in partes:
            i = Inst(p)
            self.inst[i.ref] = i
            self.ordem.append(i.ref)
        self.bloqueios = []      # caixas onde não se põe componente
        self.textos = []         # (x, y, texto, tamanho, camada, rot)
        self.furos_borda = []    # recortes (rasgos) em Edge.Cuts: (x0,y0,x1,y1)
        self.na_borda = set()    # conectores com a boca rente à borda (o pátio pode passar da borda)
        self.margem = {}         # ref -> espaço livre extra em volta (saída das trilhas dos pinos)

    # ------------------------------------------------------------ posicionamento manual
    def por(self, ref, x, y, rot=0):
        i = self.inst[ref]
        i.x, i.y, i.rot, i.fixo = float(x), float(y), rot, True

    def por_caixa(self, ref, x0, y0, rot=0):
        """Posiciona pelo canto superior esquerdo do courtyard."""
        i = self.inst[ref]
        bx0, by0, _, _ = F.caixa_courtyard(i.fp, 0, 0, rot)
        self.por(ref, round(x0 - bx0, 3), round(y0 - by0, 3), rot)

    def regiao(self, refs, x0, y0, x1, y1):
        for r in refs:
            self.inst[r].regiao = (x0, y0, x1, y1)

    # ------------------------------------------------------------ consultas
    def todos_pads(self):
        out = []
        for r in self.ordem:
            i = self.inst[r]
            if i.colocado:
                out += i.pads()
        return out

    def redes(self):
        r = {}
        for p in self.todos_pads():
            if p.rede:
                r.setdefault(p.rede, []).append(p)
        return r

    def _inflar(self, ref, c):
        m = self.margem.get(ref, 0.0)
        return (c[0] - m, c[1] - m, c[2] + m, c[3] + m) if m else c

    def caixas_ocupadas(self, exceto=None):
        cx = [(i.ref, self._inflar(i.ref, i.caixa())) for i in self.inst.values() if i.colocado and i.ref != exceto]
        return cx + [("bloqueio", b) for b in self.bloqueios]

    # ------------------------------------------------------------ automático
    def _livre(self, caixa, ocupadas, folga=0.25):
        x0, y0, x1, y1 = caixa
        if x0 < 0.6 or y0 < 0.6 or x1 > self.W - 0.6 or y1 > self.H - 0.6:
            return False
        for _, (a0, b0, a1, b1) in ocupadas:
            if x0 < a1 + folga and a0 < x1 + folga and y0 < b1 + folga and b0 < y1 + folga:
                return False
        return True

    def _custo_fios(self, inst, x, y, rot, pos_redes, ignorar):
        custo = 0.0
        for p in inst.fp.pads:
            rede = inst.redes.get(p.num)
            if not rede or rede in ignorar or rede.startswith("unconnected"):
                continue
            outros = pos_redes.get(rede)
            if not outros:
                continue
            dx, dy = F.girar(p.lx, p.ly, rot)
            px, py = x + dx, y + dy
            custo += min(math.hypot(px - ox, py - oy) for ox, oy in outros)
        return custo

    def auto(self, refs, ignorar=("/GND",), passo=0.5, rots=(0, 90, 180, 270), voltas=2):
        """Coloca cada componente perto dos pinos a que se liga, dentro da sua região."""
        for volta in range(voltas):
            for ref in refs:
                inst = self.inst[ref]
                if inst.fixo:
                    continue
                inst.x = None
                pos_redes = {}
                for p in self.todos_pads():
                    if p.rede:
                        pos_redes.setdefault(p.rede, []).append((p.x, p.y))
                alvo = [(ox, oy) for p in inst.fp.pads for rede in [inst.redes.get(p.num)]
                        if rede and rede not in ignorar for ox, oy in pos_redes.get(rede, [])]
                rx0, ry0, rx1, ry1 = inst.regiao or (0, 0, self.W, self.H)
                if alvo:
                    tx = sum(a[0] for a in alvo) / len(alvo)
                    ty = sum(a[1] for a in alvo) / len(alvo)
                else:
                    tx, ty = (rx0 + rx1) / 2, (ry0 + ry1) / 2
                tx = min(max(tx, rx0), rx1)
                ty = min(max(ty, ry0), ry1)
                ocup = self.caixas_ocupadas(exceto=ref)
                melhor = None
                for rot in rots:
                    achou = None
                    # espiral quadrada a partir do alvo
                    for raio in range(0, 400):
                        cands = []
                        if raio == 0:
                            cands = [(0, 0)]
                        else:
                            for k in range(-raio, raio + 1):
                                cands += [(k, -raio), (k, raio), (-raio, k), (raio, k)]
                        cands.sort(key=lambda d: d[0] * d[0] + d[1] * d[1])
                        for dx, dy in cands:
                            x = round((tx + dx * passo) / 0.05) * 0.05
                            y = round((ty + dy * passo) / 0.05) * 0.05
                            cx = inst.caixa(x, y, rot)
                            if cx[0] < rx0 or cx[1] < ry0 or cx[2] > rx1 or cx[3] > ry1:
                                continue
                            if self._livre(self._inflar(ref, cx), ocup):
                                achou = (x, y)
                                break
                        if achou or raio * passo > max(rx1 - rx0, ry1 - ry0):
                            break
                    if not achou:
                        continue
                    c = self._custo_fios(inst, achou[0], achou[1], rot, pos_redes, ignorar)
                    c += 0.3 * math.hypot(achou[0] - tx, achou[1] - ty)
                    if melhor is None or c < melhor[0]:
                        melhor = (c, achou[0], achou[1], rot)
                if melhor is None:
                    raise RuntimeError(f"sem lugar para {ref} na região {inst.regiao}")
                _, inst.x, inst.y, inst.rot = melhor

    def conferir_sobreposicao(self):
        cx = [(i.ref, i.caixa()) for i in self.inst.values() if i.colocado]
        erros = []
        for a in range(len(cx)):
            for b in range(a + 1, len(cx)):
                (ra, A), (rb, B) = cx[a], cx[b]
                if A[0] < B[2] and B[0] < A[2] and A[1] < B[3] and B[1] < A[3]:
                    erros.append((ra, rb))
        tol = lambda i: 0.6 if i.ref in self.na_borda else 0.0
        fora = [i.ref for i in self.inst.values() if i.colocado and
                (i.caixa()[0] < -tol(i) or i.caixa()[1] < -tol(i) or i.caixa()[2] > self.W + tol(i)
                 or i.caixa()[3] > self.H + tol(i))]
        nao = [r for r, i in self.inst.items() if not i.colocado]
        return erros, fora, nao
