"""Roteamento em grade com o roteador em C (libroteador.so)."""
import ctypes
import math
import os
import subprocess
import time

import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
_lib = None


def lib():
    global _lib
    if _lib is None:
        # compila na primeira vez (precisa de gcc: Linux, WSL ou MSYS2/MinGW no Windows)
        so = os.path.join(AQUI, "libroteador" + (".dll" if os.name == "nt" else ".so"))
        fonte = os.path.join(AQUI, "roteador.c")
        if not os.path.exists(so) or os.path.getmtime(so) < os.path.getmtime(fonte):
            subprocess.run(["gcc", "-O3", "-march=native", "-shared", "-fPIC", "-o", so, fonte, "-lm"], check=True)
        _lib = ctypes.CDLL(so)
        P = np.ctypeslib.ndpointer
        _lib.distancia.argtypes = [P(np.int32, flags="C"), P(np.int8, flags="C"), ctypes.c_int, ctypes.c_int,
                                   ctypes.c_int, ctypes.c_int, P(np.float32, flags="C")]
        _lib.astar.argtypes = [ctypes.c_int, ctypes.c_int, P(np.uint8, flags="C"), P(np.uint8, flags="C"),
                               P(np.uint8, flags="C"), P(np.int32, flags="C"), ctypes.c_int,
                               P(np.float32, flags="C"), ctypes.c_int, ctypes.c_float, ctypes.c_float,
                               ctypes.c_float, ctypes.c_float, ctypes.c_long, ctypes.c_int,
                               P(np.int32, flags="C"), ctypes.c_int, ctypes.POINTER(ctypes.c_float),
                               ctypes.c_void_p, ctypes.c_void_p]
        _lib.astar.restype = ctypes.c_int
        _lib.fanout.argtypes = [ctypes.c_int, ctypes.c_int, P(np.uint8, flags="C"), P(np.uint8, flags="C"),
                                P(np.int32, flags="C"), ctypes.c_int, ctypes.c_float, ctypes.c_float,
                                ctypes.c_float, P(np.int32, flags="C"), ctypes.c_int]
        _lib.fanout.restype = ctypes.c_int
    return _lib


CAMADAS = ["F.Cu", "B.Cu"]


class Regras:
    def __init__(self, folga=0.2, via_d=0.6, via_furo=0.3, larguras=None, padrao=0.25):
        self.folga = folga
        self.via_d = via_d
        self.via_furo = via_furo
        self.larguras = larguras or {}
        self.padrao = padrao

    def largura(self, rede):
        return self.larguras.get(rede, self.padrao)


class Roteador:
    def __init__(self, placa, regras, g=0.1, regiao_de=None, mapa_regioes=None,
                 custo_b=1.8, custo_via=14.0, custo_45=0.4, custo_90=2.0, virtuais=(), excluir=()):
        self.P = placa
        self.R = regras
        self.g = g
        self.nx = int(round(placa.W / g))
        self.ny = int(round(placa.H / g))
        self.N = self.nx * self.ny
        self.custos = (custo_b, custo_via, custo_45, custo_90)
        self.regiao_de = regiao_de or (lambda rede: 0)
        self.reg = mapa_regioes if mapa_regioes is not None else np.zeros((self.ny, self.nx), np.int8)
        self.trilhas = []   # dict(x0,y0,x1,y1,w,camada,rede)
        self.vias = []      # dict(x,y,d,furo,rede)
        self.falhas = []
        self.grupos = {}   # rede -> [[(ref, num), ...], ...]: liga só esses pads, cada grupo uma árvore
        self.virtuais = list(virtuais)   # pads de mentira na ponta de trilhas fixas (alvos do roteador)
        self.excluir = set(excluir)      # (ref, num): pads que não são alvo (ligados por trilha fixa)
        self._montar()

    # ------------------------------------------------------------ grade
    def _xy(self):
        if not hasattr(self, "_cx"):
            self._cx = (np.arange(self.nx) + 0.5) * self.g
            self._cy = (np.arange(self.ny) + 0.5) * self.g
        return self._cx, self._cy

    def _janela(self, x0, y0, x1, y1):
        g = self.g
        i0 = max(0, int(math.floor(x0 / g - 0.5)))
        i1 = min(self.nx - 1, int(math.ceil(x1 / g - 0.5)))
        j0 = max(0, int(math.floor(y0 / g - 0.5)))
        j1 = min(self.ny - 1, int(math.ceil(y1 / g - 0.5)))
        return i0, i1, j0, j1

    def celulas_pad(self, p, folga=0.0):
        x0, y0, x1, y1 = p.caixa()
        i0, i1, j0, j1 = self._janela(x0 - folga, y0 - folga, x1 + folga, y1 + folga)
        cx, cy = self._xy()
        X, Y = np.meshgrid(cx[i0:i1 + 1], cy[j0:j1 + 1])
        dx, dy = np.abs(X - p.x), np.abs(Y - p.y)
        if p.forma == "circle":
            m = np.hypot(dx, dy) <= p.w / 2 + folga
        elif p.forma == "oval":
            if p.w >= p.h:
                r = p.h / 2
                m = np.hypot(np.maximum(0, dx - (p.w / 2 - r)), dy) <= r + folga
            else:
                r = p.w / 2
                m = np.hypot(dx, np.maximum(0, dy - (p.h / 2 - r))) <= r + folga
        else:
            m = (dx <= p.w / 2 + folga) & (dy <= p.h / 2 + folga)
        jj, ii = np.nonzero(m)
        return (jj + j0) * self.nx + (ii + i0)

    def celulas_seg(self, x0, y0, x1, y1, r):
        i0, i1, j0, j1 = self._janela(min(x0, x1) - r, min(y0, y1) - r, max(x0, x1) + r, max(y0, y1) + r)
        cx, cy = self._xy()
        X, Y = np.meshgrid(cx[i0:i1 + 1], cy[j0:j1 + 1])
        vx, vy = x1 - x0, y1 - y0
        L2 = vx * vx + vy * vy
        if L2 == 0:
            d = np.hypot(X - x0, Y - y0)
        else:
            t = np.clip(((X - x0) * vx + (Y - y0) * vy) / L2, 0, 1)
            d = np.hypot(X - (x0 + t * vx), Y - (y0 + t * vy))
        jj, ii = np.nonzero(d <= r)
        return (jj + j0) * self.nx + (ii + i0)

    def _montar(self):
        P = self.P
        todos = [p for p in P.todos_pads()] + self.virtuais
        nomes = sorted({p.rede for p in todos if p.rede})
        self.id = {n: k + 1 for k, n in enumerate(nomes)}
        self.nome = {v: k for k, v in self.id.items()}
        self.occ = np.zeros((2, self.N), np.int32)
        self.eh_pad = np.zeros(self.N, np.uint8)
        self.cel_pad = []
        self.pads = []
        for p in todos:
            cel = self.celulas_pad(p)
            if (p.ref, p.num) not in self.excluir:
                self.pads.append(p)
                self.cel_pad.append(cel)
            nid = self.id[p.rede] if p.rede else -1
            for L, nome in enumerate(CAMADAS):
                if nome in p.camadas:
                    self.occ[L][cel] = nid
            self.eh_pad[cel] = 1
            if p.tht and p.drill > 0:
                # o furo atravessa as duas camadas
                furo = self.celulas_pad(p)
                for L in range(2):
                    self.occ[L][furo] = np.where(self.occ[L][furo] == 0, nid, self.occ[L][furo])
        # borda da placa
        g = self.g
        b = int(math.ceil(0.5 / g))
        borda = np.zeros((self.ny, self.nx), bool)
        borda[:b, :] = borda[-b:, :] = True
        borda[:, :b] = borda[:, -b:] = True
        for (x0, y0, x1, y1) in P.furos_borda:
            i0, i1, j0, j1 = self._janela(x0 - 0.5, y0 - 0.5, x1 + 0.5, y1 + 0.5)
            borda[j0:j1 + 1, i0:i1 + 1] = True
        for L in range(2):
            o = self.occ[L].reshape(self.ny, self.nx)
            o[borda & (o == 0)] = -1
        self.bloq_via = np.zeros(self.N, np.uint8)   # perto de uma via já posta (furo a furo)
        # distância a qualquer pad (via não entra em pad)
        tmp = np.where(self.eh_pad > 0, 1, 0).astype(np.int32)
        self.dist_pad = np.zeros(self.N, np.float32)
        lib().distancia(tmp, np.zeros(self.N, np.int8), self.nx, self.ny, 0, 0, self.dist_pad)

    def bloquear(self, camada, x0, y0, x1, y1, manter_pads=True):
        """Área proibida para trilhas numa camada (ex.: embaixo do módulo ESP32). Marca -2 (a borda
        é -1): trilha não passa, mas o plano de GND preenche ali, como o KiCad faz."""
        i0, i1, j0, j1 = self._janela(x0, y0, x1, y1)
        o = self.occ[CAMADAS.index(camada)].reshape(self.ny, self.nx)
        sub = o[j0:j1 + 1, i0:i1 + 1]
        sub[sub == 0] = -2

    def via_fixa(self, rede, x, y):
        """Via já desenhada (ex.: cruzamento do D+ da USB-C)."""
        nid = self.id[rede]
        cel = self.celulas_seg(x, y, x, y, self.R.via_d / 2 + 0.5 * self.g)
        for L in range(2):
            o = self.occ[L]
            o[cel] = np.where(o[cel] == 0, nid, o[cel])
        self.vias.append(dict(x=round(x, 4), y=round(y, 4), d=self.R.via_d, furo=self.R.via_furo, rede=rede))
        self._bloquear_via(x, y)

    def cobre_fixo(self, rede, camada, x0, y0, x1, y1, w, inflar=0.0):
        """Trilha já desenhada (ex.: 220 V). inflar: área extra reservada (não vira cobre)."""
        nid = self.id[rede]
        L = CAMADAS.index(camada)
        cel = self.celulas_seg(x0, y0, x1, y1, w / 2 + 0.5 * self.g + inflar)
        o = self.occ[L]
        o[cel] = np.where(o[cel] == 0, nid, o[cel])
        self.trilhas.append(dict(x0=x0, y0=y0, x1=x1, y1=y1, w=w, camada=camada, rede=rede, fixo=True))

    # ------------------------------------------------------------ roteamento
    def _mapas(self, rede):
        nid = self.id[rede]
        rq = self.regiao_de(rede)
        d = [np.zeros(self.N, np.float32) for _ in range(2)]
        reg = self.reg.reshape(-1).astype(np.int8)
        for L in range(2):
            lib().distancia(self.occ[L], reg, self.nx, self.ny, nid, rq, d[L])
        w = self.R.largura(rede)
        # margens: 0,71 célula do caminho em diagonal + 1,42 célula do canto de um pad na grade
        Rt = (w / 2 + self.R.folga) / self.g + 2.15
        Rv = (self.R.via_d / 2 + self.R.folga) / self.g + 1.45
        passa = np.concatenate([(d[0] >= Rt), (d[1] >= Rt)]).astype(np.uint8)
        via = ((d[0] >= Rv) & (d[1] >= Rv) & (self.dist_pad >= (self.R.via_d / 2 + 0.15) / self.g + 1.45)
               & (self.bloq_via == 0)).astype(np.uint8)
        return passa, via

    def _bloquear_via(self, x, y, via=None):
        """Nenhuma outra via a menos de 0,65 mm (furo a furo >= 0,25 mm)."""
        cel = self.celulas_seg(x, y, x, y, self.R.via_furo + 0.35)
        self.bloq_via[cel] = 1
        if via is not None:
            via[cel] = 0

    def _marcar(self, rede, caminho):
        """caminho: lista (L, c) do alvo para a origem. Grava trilhas e vias."""
        g = self.g
        w = self.R.largura(rede)
        nid = self.id[rede]
        pts = [(L, (c % self.nx + 0.5) * g, (c // self.nx + 0.5) * g) for L, c in caminho]
        # vias
        for k in range(1, len(pts)):
            if pts[k][0] != pts[k - 1][0]:
                x, y = pts[k][1], pts[k][2]
                self.vias.append(dict(x=round(x, 4), y=round(y, 4), d=self.R.via_d, furo=self.R.via_furo, rede=rede))
                self._bloquear_via(x, y)
                for L in range(2):
                    cel = self.celulas_seg(x, y, x, y, self.R.via_d / 2 + 0.5 * g)
                    self.occ[L][cel] = np.where(self.occ[L][cel] == 0, nid, self.occ[L][cel])
        # ponta dentro de um pad da mesma rede: estende só o necessário para a trilha inteira
        # ficar sobre o cobre do pad (sem "pescoço" estreito no canto do pad)
        extras = []
        for i_ in (0, len(pts) - 1):
            L, x, y = pts[i_]
            for p in self.pads:
                if p.rede == rede and CAMADAS[L] in p.camadas and hasattr(p, "contem") and p.contem(x, y):
                    t = _ponto_interno(p, x, y, w / 2 + 0.02)
                    if t and math.hypot(t[0] - x, t[1] - y) > 1e-4:
                        extras.append((L, x, y, t[0], t[1]))
                    break
        for (L, x0, y0, x1, y1) in extras:
            self.trilhas.append(dict(x0=round(x0, 4), y0=round(y0, 4), x1=round(x1, 4), y1=round(y1, 4),
                                     w=w, camada=CAMADAS[L], rede=rede))
        # segmentos: junta células na mesma camada e direção
        k = 0
        while k < len(pts) - 1:
            L = pts[k][0]
            if pts[k + 1][0] != L:
                k += 1
                continue
            j = k + 1
            ddx = round((pts[j][1] - pts[k][1]) / g)
            ddy = round((pts[j][2] - pts[k][2]) / g)
            while j + 1 < len(pts) and pts[j + 1][0] == L and \
                    round((pts[j + 1][1] - pts[j][1]) / g) == ddx and round((pts[j + 1][2] - pts[j][2]) / g) == ddy:
                j += 1
            x0, y0, x1, y1 = pts[k][1], pts[k][2], pts[j][1], pts[j][2]
            self.trilhas.append(dict(x0=round(x0, 4), y0=round(y0, 4), x1=round(x1, 4), y1=round(y1, 4),
                                     w=w, camada=CAMADAS[L], rede=rede))
            cel = self.celulas_seg(x0, y0, x1, y1, w / 2 + 0.5 * g)
            self.occ[L][cel] = np.where(self.occ[L][cel] == 0, nid, self.occ[L][cel])
            k = j

    def fanout_gnd(self, rede="/GND", w=0.4, max_mm=3.0):
        """Via perto de cada pad SMD de GND para ligar ao plano de baixo."""
        nid = self.id[rede]
        g = self.g
        larg = self.R.larguras.get(rede)
        self.R.larguras[rede] = w
        passa, via = self._mapas(rede)
        saida = np.zeros(2 * 200000, np.int32)
        feitos = 0
        for p, cel in zip(self.pads, self.cel_pad):
            if p.rede != rede or p.tht or "F.Cu" not in p.camadas:
                continue
            if p.ref.startswith("U3") and p.num == "39":
                continue  # já tem vias no footprint
            fontes = np.stack([np.zeros(len(cel), np.int32), cel.astype(np.int32)], 1).reshape(-1)
            n = lib().fanout(self.nx, self.ny, passa, via, np.ascontiguousarray(fontes), len(cel),
                             self.custos[2], self.custos[3], max_mm / g, saida, 200000)
            if n <= 0:
                self.falhas.append((rede, f"{p.ref}.{p.num} sem via de GND"))
                continue
            cam = [(int(saida[2 * i]), int(saida[2 * i + 1])) for i in range(n)]
            # termina numa via: acrescenta a troca de camada
            cam = [(1, cam[0][1])] + cam
            self._marcar(rede, cam)
            feitos += 1
            passa, via = self._mapas(rede)
        if larg is None:
            del self.R.larguras[rede]
        else:
            self.R.larguras[rede] = larg
        return feitos

    # ------------------------------------------------------------ PathFinder
    def _mapas_duros(self, rede):
        """Obstáculos fixos (pads, bordas, regiões, cobre fixo): calculados uma vez por rede."""
        if not hasattr(self, "_cache_duro"):
            self._cache_duro = {}
        if rede not in self._cache_duro:
            self._cache_duro[rede] = self._mapas(rede)
        return self._cache_duro[rede]

    def _pegada(self, rede, caminho):
        """Células ocupadas (com meia folga) pelo trajeto de uma rede, por camada."""
        g = self.g
        w = self.R.largura(rede)
        f = w / 2 + self.R.folga / 2 + 0.71 * g
        fv = self.R.via_d / 2 + self.R.folga / 2 + 0.5 * g
        cel = [[], []]
        pts = [(L, (c % self.nx + 0.5) * g, (c // self.nx + 0.5) * g) for L, c in caminho]
        for k in range(1, len(pts)):
            L0, x0, y0 = pts[k - 1]
            L1, x1, y1 = pts[k]
            if L0 != L1:
                for L in range(2):
                    cel[L].append(self.celulas_seg(x1, y1, x1, y1, fv))
            else:
                cel[L0].append(self.celulas_seg(x0, y0, x1, y1, f))
        if len(pts) == 1:
            cel[pts[0][0]].append(self.celulas_seg(pts[0][1], pts[0][2], pts[0][1], pts[0][2], f))
        return [np.unique(np.concatenate(c)) if c else np.zeros(0, np.int64) for c in cel]

    def _uso(self, rede, sinal):
        for L in range(2):
            for cel in self._pegadas.get(rede, ([], []))[L]:
                np.add.at(self.U[L], cel, sinal)

    def _penalidades(self, rede):
        """Custo extra onde a trilha encostaria na pegada de outra rede."""
        g = self.g
        w = self.R.largura(rede)
        Rs = (w / 2 + self.R.folga / 2) / g + 1.6
        Rsv = (self.R.via_d / 2 + self.R.folga / 2) / g + 1.2
        pen = np.zeros(2 * self.N, np.float32)
        pv = np.zeros(self.N, np.float32)
        zero = np.zeros(self.N, np.int8)
        for L in range(2):
            ocup = (self.U[L] > 0).astype(np.int32)
            d = np.zeros(self.N, np.float32)
            lib().distancia(ocup, zero, self.nx, self.ny, 0, 0, d)
            conflito = d < Rs
            pen[L * self.N:(L + 1) * self.N] = self.hist[L] + np.where(conflito, self.pres, 0.0)
            pv += self.hist[L] + np.where(d < Rsv, self.pres, 0.0)
        return pen, pv

    def _rotear_rede_pf(self, rede, max_exp):
        if rede in self.grupos:
            chave = {(p.ref, p.num): k for k, p in enumerate(self.pads)}
            todos, ok = [], True
            for grupo in self.grupos[rede]:
                c, o = self._rotear_grupo(rede, [chave[x] for x in grupo if x in chave], max_exp)
                todos += c
                ok = ok and o
            return todos, ok
        return self._rotear_grupo(rede, [k for k, p in enumerate(self.pads) if p.rede == rede], max_exp)

    def _rotear_grupo(self, rede, idx, max_exp):
        if len(idx) < 2:
            return [], True
        passa, via = self._mapas_duros(rede)
        pen, pv = self._penalidades(rede)
        N = self.N
        g = self.g
        cx = sum(self.pads[k].x for k in idx) / len(idx)
        cy = sum(self.pads[k].y for k in idx) / len(idx)
        idx.sort(key=lambda k: math.hypot(self.pads[k].x - cx, self.pads[k].y - cy))
        arvore = []
        caminhos = []

        def add_fontes(k):
            p = self.pads[k]
            for L, nome in enumerate(CAMADAS):
                if nome in p.camadas:
                    arvore.append(np.stack([np.full(len(self.cel_pad[k]), L, np.int32),
                                            self.cel_pad[k].astype(np.int32)], 1))

        add_fontes(idx[0])
        faltam = idx[1:]
        ok = True
        saida = np.zeros(2 * 400000, np.int32)
        while faltam:
            alvo = np.zeros(2 * N, np.uint8)
            dono = {}
            for k in faltam:
                p = self.pads[k]
                for L, nome in enumerate(CAMADAS):
                    if nome in p.camadas:
                        alvo[L * N + self.cel_pad[k]] = 1
                for c in self.cel_pad[k]:
                    dono[int(c)] = k
            centros = np.array([[self.pads[k].x / g - 0.5, self.pads[k].y / g - 0.5] for k in faltam],
                               np.float32).reshape(-1)
            fontes = np.ascontiguousarray(np.concatenate(arvore).reshape(-1).astype(np.int32))
            custo = ctypes.c_float(0)
            n = lib().astar(self.nx, self.ny, passa, via, alvo, fontes, len(fontes) // 2, centros, len(faltam),
                            self.custos[0], self.custos[1], self.custos[2], self.custos[3], max_exp, -1,
                            saida, 400000, ctypes.byref(custo),
                            pen.ctypes.data_as(ctypes.c_void_p), pv.ctypes.data_as(ctypes.c_void_p))
            if n <= 0:
                ok = False
                for k in faltam:
                    self.falhas.append((rede, f"{self.pads[k].ref}.{self.pads[k].num}"))
                break
            cam = [(int(saida[2 * i]), int(saida[2 * i + 1])) for i in range(n)]
            caminhos.append(cam)
            arvore.append(np.array(cam, np.int32))
            via = via.copy()
            for i in range(1, len(cam)):
                if cam[i][0] != cam[i - 1][0]:
                    c = cam[i][1]
                    self._bloquear_via((c % self.nx + 0.5) * g, (c // self.nx + 0.5) * g, via)
            k_alvo = dono.get(cam[0][1])
            if k_alvo is None:
                break
            add_fontes(k_alvo)
            faltam.remove(k_alvo)
        return caminhos, ok

    def rotear(self, ordem, max_exp=3_000_000, iteracoes=30, log=True):
        """Congestionamento negociado: todas as redes, várias rodadas, até não haver disputa."""
        t0 = time.time()
        self.U = [np.zeros(self.N, np.int16), np.zeros(self.N, np.int16)]
        self.hist = [np.zeros(self.N, np.float32), np.zeros(self.N, np.float32)]
        self._pegadas = {}
        self.rotas = {}
        self.pres = 0.6
        melhor = None
        fixas = list(self.falhas)     # de antes (vias de GND): não entram na nota
        for it in range(iteracoes):
            self.falhas = list(fixas)
            for rede in ordem:
                self._uso(rede, -1)
                n_antes = len(self.falhas)
                caminhos, ok = self._rotear_rede_pf(rede, max_exp)
                if not ok:
                    # tenta de novo com mais orçamento de busca
                    self.falhas = self.falhas[:n_antes]
                    caminhos, ok = self._rotear_rede_pf(rede, max_exp * 6)
                self.rotas[rede] = caminhos
                peg = [self._pegada(rede, c) for c in caminhos]
                # união das pegadas da rede: uma derivação da própria trilha não é disputa
                uni = []
                for L in range(2):
                    partes = [p[L] for p in peg if len(p[L])]
                    uni.append([np.unique(np.concatenate(partes))] if partes else [])
                self._pegadas[rede] = (uni[0], uni[1])
                self._uso(rede, +1)
            disputa = [(self.U[L] >= 2) for L in range(2)]
            n_disp = int(disputa[0].sum() + disputa[1].sum())
            redes_disp = set()
            for rede, (p0, p1) in self._pegadas.items():
                for L, pl in enumerate((p0, p1)):
                    for cel in pl:
                        if disputa[L][cel].any():
                            redes_disp.add(rede)
                            break
            n_falhas = len(self.falhas) - len(fixas)
            if log:
                print(f"  rodada {it + 1}: células disputadas {n_disp}, redes em disputa {len(redes_disp)}, "
                      f"falhas {n_falhas}, {time.time() - t0:.0f} s")
            nota = (n_falhas + len(redes_disp), n_disp, n_falhas)
            self.ultimas_disputas = sorted(redes_disp)
            if melhor is None or nota < melhor[0]:
                melhor = (nota, {r: list(c) for r, c in self.rotas.items()}, list(self.falhas))
                self.disputa_mapa = [d.copy() for d in disputa]
            if log and it % 5 == 4:
                print("     em disputa:", sorted(redes_disp), "falhas:", self.falhas[len(fixas):])
            if n_disp == 0 and n_falhas == 0:
                break
            for L in range(2):
                self.hist[L][disputa[L]] += 0.4
            self.pres = min(self.pres * 1.5, 40.0)
            # quem falhou ou está em disputa roteia primeiro na rodada seguinte
            falhou = {f[0] for f in self.falhas[len(fixas):]}
            frente = [r for r in ordem if r in falhou] + [r for r in ordem if r in redes_disp and r not in falhou]
            ordem = frente + [r for r in ordem if r not in frente]
        nota, rotas, falhas = melhor
        self.falhas = falhas
        self.disputa_final = nota
        for rede, caminhos in rotas.items():
            for cam in caminhos:
                self._marcar(rede, cam)
        if log:
            print(f"  melhor: redes com problema {nota[0]}, células disputadas {nota[1]}; "
                  f"{len(self.trilhas)} trechos, {len(self.vias)} vias, {time.time() - t0:.0f} s")
        return nota[0] == 0


# ================================================================ pontas de trilhas fixas
class PontaFixa:
    """Ponta redonda de uma trilha já desenhada: o roteador liga aqui."""

    def __init__(self, ref, num, x, y, rede, w=0.4, camadas=("F.Cu",)):
        self.ref, self.num, self.x, self.y, self.rede = ref, num, x, y, rede
        self.w = self.h = w
        self.forma = "circle"
        self.camadas = set(camadas)
        self.drill = 0.0
        self.tht = False

    def caixa(self):
        r = self.w / 2
        return (self.x - r, self.y - r, self.x + r, self.y + r)

    def contem(self, px, py, folga=0.0):
        return math.hypot(px - self.x, py - self.y) <= self.w / 2 + folga


# ================================================================ entrada nos pads
def _ponto_interno(p, x, y, r):
    """Ponto mais perto de (x, y) onde um círculo de raio r cabe inteiro no pad."""
    hw, hh = p.w / 2, p.h / 2
    if getattr(p, "ancora", None):
        return p.ancora      # pad de forma livre (jumper de solda): vai até a âncora
    if p.forma == "circle":
        R = hw - r
        dx, dy = x - p.x, y - p.y
        d = math.hypot(dx, dy)
        if R <= 0 or d == 0:
            return (p.x, p.y)
        k = min(1.0, R / d)
        return (p.x + dx * k, p.y + dy * k)
    if p.forma == "oval":
        if hw >= hh:
            a, rr = hw - hh, hh
            qx, qy = p.x + max(-a, min(a, x - p.x)), p.y
        else:
            a, rr = hh - hw, hw
            qx, qy = p.x, p.y + max(-a, min(a, y - p.y))
        R = rr - r
        dx, dy = x - qx, y - qy
        d = math.hypot(dx, dy)
        if R <= 0:
            return (qx, qy)
        k = min(1.0, R / d) if d else 0.0
        return (qx + dx * k, qy + dy * k)
    if p.forma in ("rect", "roundrect", "trapezoid"):
        m = max(r, 0.25 * min(p.w, p.h)) if p.forma == "roundrect" else r
        ax, ay = max(0.0, hw - m), max(0.0, hh - m)
        return (p.x + max(-ax, min(ax, x - p.x)), p.y + max(-ay, min(ay, y - p.y)))
    return None   # pad de forma livre: fica como está


# ================================================================ plano de GND
def _disco(r):
    k = int(math.ceil(r))
    y, x = np.mgrid[-k:k + 1, -k:k + 1]
    return (x * x + y * y) <= r * r


def ligar_plano(R, rede, area, folga_zona=0.3, w=0.4, extra=(), log=True):
    """Simula o preenchimento das zonas de `rede` (area: duas máscaras booleanas, uma por
    camada) e liga com trilha os pads que ficariam fora da ilha principal.
    extra: [(conjunto de redes, folga mm)] folgas maiores da zona para essas redes."""
    from scipy import ndimage
    nid = R.id[rede]
    g = R.g
    ids_extra = [(np.array(sorted(R.id[r] for r in redes if r in R.id), np.int32), f) for redes, f in extra]
    larg = R.R.larguras.get(rede)
    R.R.larguras[rede] = w
    idx = [k for k, p in enumerate(R.pads) if p.rede == rede]
    ligados = 0
    presos = []
    no_plano = []
    for volta in range(60):
        lab = []
        n_lab = []
        zero = np.zeros(R.N, np.int8)
        for L in range(2):
            d = np.zeros(R.N, np.float32)
            # área só sem trilha (-2, ex.: embaixo do ESP32) recebe o plano, como no KiCad
            occ_plano = np.ascontiguousarray(np.where(R.occ[L] == -2, 0, R.occ[L]).astype(np.int32))
            lib().distancia(occ_plano, zero, R.nx, R.ny, nid, 0, d)
            pour = (d >= folga_zona / g + 1.45) & area[L]
            for ids, f in ids_extra:
                tmp = np.isin(R.occ[L], ids).astype(np.int32)
                d2 = np.zeros(R.N, np.float32)
                lib().distancia(tmp, zero, R.nx, R.ny, 0, 0, d2)
                pour &= d2 >= f / g + 1.45
            pour = ndimage.binary_opening(pour.reshape(R.ny, R.nx), structure=_disco(1.3)).ravel()
            m = pour | (R.occ[L] == nid)
            lb, n = ndimage.label(m.reshape(R.ny, R.nx), structure=np.ones((3, 3)))
            lab.append(lb.ravel())
            n_lab.append(n)
        pai = list(range(n_lab[0] + n_lab[1] + 1))

        def acha(a):
            while pai[a] != a:
                pai[a] = pai[pai[a]]
                a = pai[a]
            return a
        ambos = (R.occ[0] == nid) & (R.occ[1] == nid)
        pares = np.unique(np.stack([lab[0][ambos], lab[1][ambos] + n_lab[0]], 1), axis=0) if ambos.any() else []
        for a, b in pares:
            if a and b > n_lab[0]:
                pai[acha(a)] = acha(b)

        def comp_pad(k):
            p = R.pads[k]
            for L, nome in enumerate(CAMADAS):
                if nome in p.camadas:
                    v = lab[L][R.cel_pad[k]]
                    v = v[v > 0]
                    if len(v):
                        return acha(int(v[0]) + (n_lab[0] if L else 0))
            return -1
        comps = {k: comp_pad(k) for k in idx}
        cont = {}
        for c in comps.values():
            cont[c] = cont.get(c, 0) + 1
        principal = max(cont, key=cont.get)
        soltos = [k for k, c in comps.items() if c != principal]
        no_plano = [(R.pads[k].ref, R.pads[k].num, R.pads[k].x, R.pads[k].y) for k, c in comps.items() if c == principal]
        if not soltos:
            break
        # alvo: células da ilha principal (as duas camadas)
        alvo = np.zeros(2 * R.N, np.uint8)
        raiz0 = np.array([acha(int(v)) if v else -2 for v in range(n_lab[0] + 1)])
        raiz1 = np.array([acha(int(v) + n_lab[0]) if v else -2 for v in range(n_lab[1] + 1)])
        alvo[:R.N] = (raiz0[lab[0]] == principal)
        alvo[R.N:] = (raiz1[lab[1]] == principal)
        k = soltos[0]
        p = R.pads[k]
        passa, via = R._mapas(rede)
        fontes = []
        for L, nome in enumerate(CAMADAS):
            if nome in p.camadas:
                fontes.append(np.stack([np.full(len(R.cel_pad[k]), L, np.int32), R.cel_pad[k].astype(np.int32)], 1))
        fontes = np.ascontiguousarray(np.concatenate(fontes).reshape(-1).astype(np.int32))
        alvo[fontes[1::2] + R.N * fontes[0::2]] = 0
        saida = np.zeros(2 * 400000, np.int32)
        custo = ctypes.c_float(0)
        n = lib().astar(R.nx, R.ny, passa, via, alvo, fontes, len(fontes) // 2, np.zeros(2, np.float32), 0,
                        R.custos[0], R.custos[1], R.custos[2], R.custos[3], 4_000_000, -1, saida, 400000,
                        ctypes.byref(custo), None, None)
        if n <= 0:
            presos.append((p.ref, p.num, p.x, p.y))
            idx.remove(k)
            continue
        cam = [(int(saida[2 * i]), int(saida[2 * i + 1])) for i in range(n)]
        R._marcar(rede, cam)
        ligados += 1
    if larg is None:
        R.R.larguras.pop(rede, None)
    else:
        R.R.larguras[rede] = larg
    if log:
        print(f"  plano {rede}: {ligados} ligações extras para pads que ficariam ilhados"
              + (f"; presos (sem caminho): {[f'{a}.{b}' for a, b, _, _ in presos]}" if presos else ""))
    return ligados, presos, no_plano


def _plano(R, rede, area, folga_zona=0.3, extra=()):
    """Máscaras (uma por camada) do cobre que o preenchimento da zona de `rede` deve gerar."""
    from scipy import ndimage
    nid = R.id[rede]
    g = R.g
    zero = np.zeros(R.N, np.int8)
    saida = []
    for L in range(2):
        d = np.zeros(R.N, np.float32)
        lib().distancia(R.occ[L], zero, R.nx, R.ny, nid, 0, d)
        pour = (d >= folga_zona / g + 1.45) & area[L]
        for redes, f in extra:
            ids = np.array(sorted(R.id[r] for r in redes if r in R.id), np.int32)
            tmp = np.isin(R.occ[L], ids).astype(np.int32)
            d2 = np.zeros(R.N, np.float32)
            lib().distancia(tmp, zero, R.nx, R.ny, 0, 0, d2)
            pour &= d2 >= f / g + 1.45
        pour = ndimage.binary_opening(pour.reshape(R.ny, R.nx), structure=_disco(1.3)).ravel()
        saida.append(pour)
    return saida


def costurar(R, rede, area, extra=(), passo=6.0, borda=1.6, passo_borda=3.0, log=True):
    """Vias de costura do plano: liga os planos das duas faces em toda a placa (grade de `passo`
    mm) e faz uma cerca de vias ao longo da borda (a `borda` mm, a cada `passo_borda` mm), que
    recolhe a descarga eletrostática que chega pela borda e encurta o caminho de retorno."""
    from scipy import ndimage
    g = R.g
    p0, p1 = _plano(R, rede, area, extra=extra)
    # a via inteira (anel de 0,6 mm + folga) cabe dentro do plano nas duas faces
    r = int(math.ceil((R.R.via_d / 2 + 0.25) / g))
    ambos = ndimage.binary_erosion((p0 & p1).reshape(R.ny, R.nx), structure=_disco(r)).ravel()
    _, via = R._mapas(rede)
    ok = ambos & (via > 0)
    pontos = []
    W, H = R.P.W, R.P.H
    # cerca na borda
    for y in (borda, H - borda):
        pontos += [(x, y) for x in np.arange(borda, W - borda + 1e-6, passo_borda)]
    for x in (borda, W - borda):
        pontos += [(x, y) for y in np.arange(borda + passo_borda, H - borda - passo_borda + 1e-6, passo_borda)]
    # grade no meio
    pontos += [(x, y) for y in np.arange(passo / 2, H, passo) for x in np.arange(passo / 2, W, passo)]
    feitas = 0
    for x, y in pontos:
        i, j = int(x / g), int(y / g)
        # procura o ponto livre mais perto (até 1 mm) em volta do ponto da grade
        melhor = None
        for dj in range(-10, 11, 2):
            for di in range(-10, 11, 2):
                ii, jj = i + di, j + dj
                if 0 <= ii < R.nx and 0 <= jj < R.ny and ok[jj * R.nx + ii]:
                    dd = di * di + dj * dj
                    if melhor is None or dd < melhor[0]:
                        melhor = (dd, jj * R.nx + ii)
        if melhor is None:
            continue
        c = melhor[1]
        R._marcar(rede, [(0, c), (1, c)])
        feitas += 1
        # nenhuma outra via de costura a menos de 1,5 mm
        cx, cy = (c % R.nx + 0.5) * g, (c // R.nx + 0.5) * g
        ok[R.celulas_seg(cx, cy, cx, cy, 1.5)] = False
    if log:
        print(f"  costura do plano {rede}: {feitas} vias")
    return feitas


def rotear_com_plano(fazer, rede, area_de, extra=(), w=0.4, tentativas=3, log=True, costura=True):
    """fazer(grupos) -> Roteador já roteado. Se algum pad de `rede` ficar fora do plano e sem
    caminho até ele, roteia tudo de novo com esse pad ligado por trilha ao pad mais perto da ilha
    principal (a negociação abre espaço)."""
    grupos = []
    for t in range(tentativas):
        R = fazer(grupos)
        _, presos, no_plano = ligar_plano(R, rede, area_de(R), extra=extra, w=w, log=log)
        if not presos:
            if costura:
                costurar(R, rede, area_de(R), extra=extra, log=log)
            return R
        for ref, num, x, y in presos:
            alvo = min(no_plano, key=lambda q: math.hypot(q[2] - x, q[3] - y))
            grupos.append([(ref, num), (alvo[0], alvo[1])])
        if log:
            print(f"  nova tentativa {t + 2}: {rede} por trilha em {[f'{g[0][0]}.{g[0][1]}->{g[1][0]}.{g[1][1]}' for g in grupos]}")
    for ref, num, _, _ in presos:
        R.falhas.append((rede, f"{ref}.{num} fora do plano"))
    return R
