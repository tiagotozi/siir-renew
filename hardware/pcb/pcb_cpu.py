"""Posicionamento da placa CPU (140 x 110 mm)."""
import gerar_kicad as G

from placa import PlacaPCB

W, H = 140.0, 110.0
Y_BARREIRA = 76.0      # linha da isolação: abaixo dela, à direita de X_BARREIRA, é o lado do campo
X_BARREIRA = 96.9


def montar():
    P = PlacaPCB("placa_cpu", G.placa_cpu().partes, W, H)

    # furos de fixação nos cantos
    for ref, (x, y) in zip(["H1", "H2", "H3", "H4"], [(4.5, 4.5), (135.5, 4.5), (4.5, 105.5), (135.5, 105.5)]):
        P.por(ref, x, y)

    # bornes de campo na borda de baixo (corpo do borne até a borda)
    x = 9.0
    for ref, n in [("J1", 2), ("J5", 4), ("J6", 3), ("J3", 2), ("J4", 2), ("J7", 2), ("J8", 3)]:
        P.por_caixa(ref, x, H - 13.0, 0)
        x += (n - 1) * 5.08 + 8.09 + 1.5
    # painel da porta na borda de cima
    P.por_caixa("J9", 10.0, 0.0, 180)
    # ESP32 no alto, no meio: pinos para os dois lados; U.FL para cima
    P.por_caixa("U3", 78.0, 1.0, 0)
    P.por_caixa("SW1", 101.0, 1.5, 0)
    P.por_caixa("SW2", 112.5, 1.5, 0)
    # placas de relés e gravação na borda direita
    P.por_caixa("J10", W - 7.1, 24.0, 90)
    P.por_caixa("J2", W - 4.0, 52.0, 0)
    # bateria do relógio no meio
    P.por_caixa("BT1", 50.0, 34.0, 0)
    # fonte: regulador e indutor
    P.por_caixa("U1", 3.0, 30.0, 0)
    P.por_caixa("L1", 22.5, 28.5, 0)
    # isolação: conversor e optoacopladores atravessando a barreira
    P.por("PS1", 99.6, Y_BARREIRA - 3.81, 0)
    for k, ref in enumerate(["U7", "U8", "U9"]):
        P.por(ref, 108.0 + 8.0 * k, Y_BARREIRA + 4.0, 90)

    # ------------------------------------------------------------ regiões dos demais
    P.regiao(["F1", "D1", "D2", "C1"], 1, 60, 24, 94.0)
    P.regiao(["D3", "C2", "U2", "C3", "C4", "R1", "D4", "F2", "F3", "F4", "F5", "F6", "F7"], 1, 14, 49, 66)
    P.regiao(["R6", "R7", "R8", "JP1", "D5", "D20"], 24, 64, 48, 94.0)
    P.regiao(["U6", "C10"], 100, 11, 131.5, 40)
    P.regiao(["R44", "R45", "R15", "D9", "D23", "D24"], 48, 62, 67, 94.0)
    P.regiao(["R42", "Q1", "Q2", "R43", "D21", "R9", "D6", "R10", "C11", "D7",
              "D22", "R11", "R12", "C12", "R13", "R14", "C13", "D8"], 66, 58, X_BARREIRA - 1.2, 94.0)
    P.regiao(["U4", "C8", "U5", "C9", "R4", "R5"], 75, 22, 104, 58)
    P.regiao(["U12", "C30", "R40", "R41"], 104, 20, 132.5, 50)
    P.regiao(["C5", "C6", "R2", "C7", "R3"], 66, 13, 100, 32)
    P.regiao(["R22", "R23", "R24", "R25", "R26", "R27", "R28", "R29", "C17", "C18", "C19",
              "D26", "D27", "D28", "R30", "R31", "R32", "R33", "R34", "R35", "Q3", "Q4", "Q5"], 1, 15.0, 77, 30)
    # lado lógico da isolação (acima da barreira)
    P.regiao(["C31", "R17", "R19", "R21", "C14", "C15", "C16"], 100, 50, 139.4, Y_BARREIRA - 1.3)
    # lado do campo (abaixo da barreira)
    P.regiao(["C32", "R46", "D25", "R16", "R18", "R20", "D10", "D11", "D12", "D13", "D14", "D15"],
             X_BARREIRA + 1.2, Y_BARREIRA + 1.2, 139.4, 94.0)

    ordem = ["F1", "D1", "D2", "C1", "D3", "C2", "U2", "C3", "C4", "R1", "D4",
             "C5", "C6", "R2", "C7", "R3",
             "U4", "C8", "U5", "C9", "R4", "R5",
             "U12", "C30", "R40", "R41",
             "U6", "C10", "R6", "R7", "R8", "JP1", "D5", "D20",
             "R42", "Q1", "Q2", "R43", "D21", "R9", "D6", "R10", "C11", "D7",
             "D22", "R11", "R12", "C12", "R13", "R14", "C13", "D8",
             "R44", "R45", "R15", "D9", "D23", "D24",
             "C31", "C32", "R46", "D25", "R16", "R18", "R20", "D10", "D11", "D12", "D13", "D14", "D15",
             "R17", "R19", "R21", "C14", "C15", "C16",
             "Q3", "Q4", "Q5", "R30", "R31", "R32", "R33", "R34", "R35",
             "R24", "R25", "R26", "R27", "R28", "R29", "C17", "C18", "C19", "D26", "D27", "D28", "R22", "R23",
             "F2", "F3", "F4", "F5", "F6", "F7"]
    P.auto(ordem)
    _rotulos(P)
    return P


ROTULOS = {
    "J1": ["+24V", "0V"], "J5": ["+24V", "0V", "A", "B"], "J6": ["3V3", "DQ", "0V"], "J3": ["+24V", "4-20"],
    "J4": ["TC", "TC"], "J7": ["+24i", "CHUVA"], "J8": ["+24i", "CONT", "EMERG"],
    "J9": ["5V", "0V", "SDA", "SCL", "PARAR", "PULAR", "TELA", "0V", "+24V", "VERDE", "AZUL", "VERM"],
}
NOMES = {"J1": "24 Vcc", "J5": "RS485 clima", "J6": "DS18B20", "J3": "pressao", "J4": "corrente",
         "J7": "pluviometro", "J8": "contator/emerg.", "J9": "painel da porta"}


def _rotulos(P):
    """Nome de cada pino ao lado do borne (serigrafia)."""
    for ref, nomes in ROTULOS.items():
        i = P.inst[ref]
        pads = sorted([p for p in i.pads()], key=lambda p: int(p.num))
        y = pads[0].y - 4.3 if ref != "J9" else pads[0].y + 4.3
        for p, t in zip(pads, nomes):
            P.textos.append((p.x, y, t, 0.9 if len(t) < 5 else 0.75, "F.SilkS", 0))
        x0, _, x1, _ = i.caixa()
        if ref == "J9":
            P.textos.append(((x0 + x1) / 2, y + 1.6, f"{ref} {NOMES[ref]}", 0.9, "F.SilkS", 0))
        else:
            P.textos.append(((x0 + x1) / 2, y - 1.4, f"{ref} {NOMES[ref]}", 0.9, "F.SilkS", 0))


if __name__ == "__main__":
    import os
    import previa
    P = montar()
    erros, fora, nao = P.conferir_sobreposicao()
    print("sobreposições:", erros)
    print("fora da placa:", fora)
    print("sem lugar:", nao)
    previa.desenhar(P, os.environ.get("SAIDA", "/tmp/cpu_pos.png"), titulo="placa CPU - posicionamento")


# ================================================================ roteamento
ILHA = {"/+24V_ISO", "/0V_ISO", "/DI_CHUVA", "/DI_CONT", "/DI_EMERG", "/OPT1_A", "/OPT2_A", "/OPT3_A"}

LARGURAS = {
    "/+24V_IN": 1.0, "/+24V_F": 1.0, "/+24V": 1.0, "/SW_5V": 1.2, "/+5V": 1.0,
    "/+3V3": 0.5, "/+24V_REL": 0.8, "/+24V_SENS": 0.5, "/+24V_LOOP_F": 0.5, "/+24V_LOOP": 0.5,
    "/LIM_E": 0.5, "/+24V_DCDC": 0.5, "/+24V_ISO": 0.5, "/0V_ISO": 0.5, "/+24V_PAINEL": 0.6,
    "/+5V_PAINEL": 0.5, "/AI_LOOP": 0.4, "/TC_A": 0.3, "/TC_BIAS": 0.3, "/+3V3_1W": 0.4,
    "/SIN_VERDE_K": 0.4, "/SIN_AZUL_K": 0.4, "/SIN_VERM_K": 0.4,
}


def mapa_regioes(W_, H_, g):
    import numpy as np
    nx, ny = int(round(W_ / g)), int(round(H_ / g))
    x = (np.arange(nx) + 0.5) * g
    y = (np.arange(ny) + 0.5) * g
    X, Y = np.meshgrid(x, y)
    reg = np.zeros((ny, nx), np.int8)
    ilha = (X >= X_BARREIRA) & (Y >= Y_BARREIRA)
    reg[ilha] = 1
    faixa = ((np.abs(X - X_BARREIRA) <= 1.0) & (Y >= Y_BARREIRA - 1.0)) | \
            ((np.abs(Y - Y_BARREIRA) <= 1.0) & (X >= X_BARREIRA - 1.0))
    reg[faixa] = 2
    return reg


def rotear(P, log=True):
    import numpy as np
    from rotear import Regras, Roteador, rotear_com_plano
    reg = mapa_regioes(P.W, P.H, 0.1)

    def fazer(grupos):
        regras = Regras(folga=0.15, padrao=0.2, larguras=dict(LARGURAS, **({"/GND": 0.4} if grupos else {})))
        R = Roteador(P, regras, regiao_de=lambda r: 1 if r in ILHA else 0, mapa_regioes=reg)
        _proibir(P, R)
        n = R.fanout_gnd()
        if log:
            print(f"  vias de GND: {n}; falhas de GND: {[f[1] for f in R.falhas]}")
        redes = [r for r in R.id if r != "/GND" and not r.startswith("unconnected")]
        ordem = _ordem(R, regras, redes, [])
        if grupos:
            R.grupos["/GND"] = grupos
            ordem = ["/GND"] + ordem
        R.rotear(ordem, log=log)
        return R

    def area(R):
        # plano de GND nas duas faces, fora da ilha isolada (zona proibida até 1 mm da barreira)
        X, Y = np.meshgrid((np.arange(R.nx) + 0.5) * R.g, (np.arange(R.ny) + 0.5) * R.g)
        fora = ~((X >= X_BARREIRA - 1.0) & (Y >= Y_BARREIRA - 1.0)).ravel()
        return [fora, fora]
    return rotear_com_plano(fazer, "/GND", area, extra=[(ILHA, 1.5)], log=log)


def _proibir(P, R):
    """Áreas sem trilha na camada de cima: miolo do módulo ESP32 e entre os pads do indutor."""
    from fp import girar
    for ref, (lx0, ly0, lx1, ly1) in [("U3", (-7.6, -9.85, 7.6, 8.1)), ("L1", (-3.3, -6.0, 3.3, 6.0))]:
        i = P.inst[ref]
        pts = [girar(a, b, i.rot) for a, b in ((lx0, ly0), (lx1, ly1))]
        xs = [i.x + p[0] for p in pts]
        ys = [i.y + p[1] for p in pts]
        R.bloquear("F.Cu", min(xs), min(ys), max(xs), max(ys))


def _ordem(R, regras, redes, prior):
    def hpwl(r):
        ps = [p for p in R.pads if p.rede == r]
        return (max(p.x for p in ps) - min(p.x for p in ps)) + (max(p.y for p in ps) - min(p.y for p in ps))
    resto = [r for r in redes if r not in prior]
    largas = sorted([r for r in resto if regras.largura(r) >= 0.8], key=hpwl)
    outras = sorted([r for r in resto if regras.largura(r) < 0.8], key=hpwl)
    return [r for r in prior if r in redes] + largas + outras
