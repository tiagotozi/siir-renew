"""Posicionamento da placa CPU (140 x 110 mm)."""
import json
import os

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
    # painel da porta na borda de cima: display/botões (só 3,3 V) e sinaleiros (24 V) em bornes separados
    P.por_caixa("J9", 9.0, 0.0, 180)
    P.por_caixa("J11", 54.0, 0.0, 180)
    # marcas de alinhamento (montagem automática)
    P.por("FID1", 4.5, 11.0)
    P.por("FID2", W - 4.5, 11.0)
    P.por("FID3", 4.5, H - 10.5)
    # ESP32 no alto, no meio: pinos para os dois lados; U.FL para cima
    P.por_caixa("U3", 78.0, 1.0, 0)
    # faixa livre embaixo dos pinos de baixo GND/IO13/NC (o IO13 do 1-Wire sai por ali)
    P.bloqueios.append((78.0, 21.2, 86.6, 23.8))
    # Embaixo do ESP32, tudo como na placa v2, que roteou sem disputa: as entradas isoladas
    # descem na diagonal da esquerda do ESP32 até os optoacopladores, à direita do relógio.
    for ref, x, y, rot in (("C5", 77.55, 31.0, 180), ("C6", 77.4, 28.0, 90), ("R2", 86.7, 26.0, 90),
                           ("R3", 91.4, 25.0, 90), ("C7", 99.0, 21.85, 270), ("U4", 85.8, 34.75, 0),
                           ("C8", 78.45, 36.7, 270), ("U5", 83.45, 44.25, 90), ("C9", 78.55, 40.7, 90),
                           ("R4", 76.35, 40.65, 90), ("R5", 87.35, 42.15, 90), ("TP5", 94.55, 30.25, 0),
                           ("TP6", 97.5, 29.55, 0)):
        P.por(ref, x, y, rot)
    P.por_caixa("SW1", 99.5, 1.5, 0)
    P.por_caixa("SW2", 110.5, 1.5, 0)
    # USB-C de gravação na borda de cima (boca para fora); a saída dos pinos é desenhada à mão
    P.por("J12", X_USB, Y_USB, 180)
    P.na_borda.add("J12")
    P.bloqueios.append((X_USB - 4.0, Y_USB + 5.2, X_USB + 4.0, Y_USB + 4.77 + 4.3))
    P.textos.append((X_USB, Y_USB + 4.77 + 5.0, "USB-C", 0.8, "F.SilkS", 0))
    P.por("U17", X_USB, Y_USB + 4.77 + 7.4, 0)     # proteção ESD logo depois da saída do conector
    P.por("U18", 112.5, 20.5, 0)                    # conversor USB-serial entre o conector e o ESP32
    # placas de relés e gravação na borda direita
    P.por_caixa("J10", W - 7.1, 24.0, 90)
    P.por_caixa("J2", W - 4.0, 52.0, 0)
    # bateria do relógio embaixo, à esquerda (o meio ficou para o rádio, perto do ESP32)
    P.por_caixa("BT1", 28.5, 75.3, 0)
    # fonte: regulador e indutor
    P.por_caixa("U1", 3.0, 30.0, 0)
    P.por_caixa("L1", 22.5, 28.5, 0)
    # isolação: conversor e optoacopladores atravessando a barreira
    P.por("PS1", 99.6, Y_BARREIRA - 3.81, 0)
    for k, ref in enumerate(["U7", "U8", "U9"]):
        x = 108.0 + 8.0 * k
        P.por(ref, x, Y_BARREIRA + 4.0, 90)
        # fresa sob o optoacoplador, entre o lado do campo e o da lógica: o surto que vem pelo fio
        # do pluviômetro/contator não "anda" pela superfície da placa até a lógica
        P.furos_borda.append((x - 1.6, Y_BARREIRA - 0.6, x + 2.54 + 1.6, Y_BARREIRA + 0.6))

    # CIs de passo fino: espaço livre em volta para as trilhas saírem dos pinos do meio
    for ref in ("U13", "U14", "U15", "U16", "U12", "U17", "U19"):
        P.margem[ref] = 1.2
    P.margem["U18"] = 0.8
    # ------------------------------------------------------------ regiões dos demais
    P.regiao(["F1", "D30", "D1", "D2", "C1"], 1, 60, 24, 94.0)
    P.regiao(["D3", "C2", "C33", "D37", "U2", "C3", "C4", "R1", "D4", "F2", "F3", "F4", "F5", "F6",
              "TP1", "TP2", "TP3", "TP4"], 1, 14, 49, 66)
    # USB: proteção junto do conector, conversor perto dos pinos de gravação do ESP32
    P.regiao(["R53", "R54", "F8", "C34", "D38"], 117.0, 12.2, 133.6, 26.0)
    P.regiao(["C35", "R55", "Q6", "R56", "Q7", "R57"], 98.5, 10.5, 122.0, 30.0)
    P.regiao(["R6", "R7", "R8", "JP1", "D5", "D20"], 24, 64, 48, 94.0)
    P.regiao(["U6", "C10", "R52"], 100, 22, 131.5, 44)
    P.regiao(["R44", "R45", "R15", "D9", "D23", "D24"], 48, 62, 67, 94.0)
    P.regiao(["R42", "Q1", "Q2", "R43", "D21", "R9", "D6", "R10", "C11", "D7",
              "D22", "R11", "R12", "C12", "R13", "R14", "C13", "D8"], 66, 58, X_BARREIRA - 1.2, 94.0)
    P.regiao(["U12", "C30", "R40", "R41", "TP7", "TP8"], 104, 20, 132.5, 50)
    # proteções coladas nos conectores (o surto/ESD é desviado antes de entrar na placa)
    P.regiao(["U14", "R47", "R48", "D31"], 123.0, 18, 132.6, 50)
    P.regiao(["U13"], 125, 46, 133.6, 70)
    P.regiao(["U15", "R50", "R51"], 22, 17.2, 44, 25)
    P.regiao(["U16"], 12, 17.2, 24, 25)
    P.regiao(["D32", "F7"], 42, 17.2, 56, 31)
    P.regiao(["D33", "D34", "D35", "D36"], 54.5, 15.0, 78, 30)
    P.regiao(["R22", "R23", "R24", "R25", "R26", "R27", "C17",
              "R30", "R31", "R32", "R33", "R34", "R35", "Q3", "Q4", "Q5"], 1, 17.2, 66, 36)
    # rádio LoRaMESH: conector do cabo do módulo e a chave da alimentação, onde era a bateria,
    # à esquerda do relógio (as entradas isoladas descem pela direita do relógio)
    P.por_caixa("J13", 52.0, 34.5, 0)
    P.regiao(["U19", "R61", "R62", "R63", "Q8", "Q9", "R64", "R65", "R66", "R67", "C36", "C37",
              "F9", "D39"], 50.0, 34.0, 74.0, 56.0)
    # lado lógico da isolação (acima da barreira)
    P.regiao(["C31", "R17", "R19", "R21", "C14", "C15", "C16"], 100, 50, 139.4, Y_BARREIRA - 1.3)
    # lado do campo (abaixo da barreira)
    P.regiao(["C32", "R46", "D25", "R16", "R18", "R20", "D10", "D11", "D12", "D13", "D14", "D15"],
             X_BARREIRA + 1.2, Y_BARREIRA + 1.2, 139.4, 94.0)

    ordem = ["U19", "D39", "F9", "Q8", "Q9", "C36", "C37", "R61", "R62", "R63", "R64", "R65", "R66", "R67",
             "R53", "R54", "F8", "C34", "D38", "C35", "R55", "Q6", "R56", "Q7", "R57",
             "F1", "D30", "D1", "D2", "C1", "D3", "C2", "C33", "D37", "U2", "C3", "C4", "R1", "D4",
             "U12", "C30", "R40", "R41", "U14", "R47", "R48", "D31", "U13",
             "U6", "C10", "R52", "R6", "R7", "R8", "JP1", "D5", "D20",
             "R42", "Q1", "Q2", "R43", "D21", "R9", "D6", "R10", "C11", "D7",
             "D22", "R11", "R12", "C12", "R13", "R14", "C13", "D8",
             "R44", "R45", "R15", "D9", "D23", "D24",
             "C31", "C32", "R46", "D25", "R16", "R18", "R20", "D10", "D11", "D12", "D13", "D14", "D15",
             "R17", "R19", "R21", "C14", "C15", "C16",
             "D32", "F7", "U15", "U16", "R50", "R51", "D33", "D34", "D35", "D36",
             "Q3", "Q4", "Q5", "R30", "R31", "R32", "R33", "R34", "R35",
             "R24", "R25", "R26", "R27", "C17", "R22", "R23",
             "F2", "F3", "F4", "F5", "F6", "TP1", "TP2", "TP3", "TP4", "TP7", "TP8"]
    # O que não mudou desde a placa v2 (roteada e conferida no KiCad 10) fica onde estava; o
    # posicionador automático só decide as peças novas (rádio). As colocadas acima mandam.
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "posicoes_v2.json"), encoding="utf-8") as f:
        v2 = {k: v for k, v in json.load(f).items() if not k.startswith("_")}
    for ref, (x, y, rot) in v2.items():
        if ref in P.inst and not P.inst[ref].colocado:
            P.por(ref, x, y, rot)
    P.auto([r for r in ordem if not P.inst[r].colocado])
    _rotulos(P)
    return P


ROTULOS = {
    "J1": ["+24V", "0V"], "J5": ["+24V", "0V", "A", "B"], "J6": ["3V3", "DQ", "0V"], "J3": ["+24V", "4-20"],
    "J4": ["TC", "TC"], "J7": ["+24i", "CHUVA"], "J8": ["+24i", "CONT", "EMERG"],
    "J9": ["3V3", "0V", "SDA", "SCL", "PARAR", "PULAR", "TELA", "0V"],
    "J11": ["+24V", "VERDE", "AZUL", "VERM"],
    "J13": ["VCC", "0V", "RX1", "TX1"],
}
NOMES = {"J1": "24 Vcc", "J5": "RS485 clima", "J6": "DS18B20", "J3": "pressao", "J4": "corrente",
         "J7": "pluviometro", "J8": "contator/emerg.", "J9": "display e botoes (3,3 V)",
         "J11": "sinaleiros 24 V", "J13": "radio LoRaMESH"}


def _rotulos(P):
    """Nome de cada pino ao lado do borne (serigrafia)."""
    for ref, nomes in ROTULOS.items():
        i = P.inst[ref]
        pads = sorted([p for p in i.pads()], key=lambda p: int(p.num))
        y = pads[0].y - 4.3 if ref not in ("J9", "J11") else pads[0].y + 4.3
        for p, t in zip(pads, nomes):
            P.textos.append((p.x, y, t, 0.9 if len(t) < 5 else 0.75, "F.SilkS", 0))
        x0, _, x1, _ = i.caixa()
        if ref in ("J9", "J11"):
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

# USB-C: posição do conector (girado 180°, boca na borda de cima) e nets da classe USB
X_USB, Y_USB = 126.0, 3.65
USB = {"/USB_DP", "/USB_DM", "/USB_CC1", "/USB_CC2", "/VBUS"}


def saida_usb():
    """Saída dos pinos do USB-C (passo de 0,5 mm), desenhada à mão com trilhas de 0,2 mm e folga de
    0,15 mm (classe USB). O conector tem D+ e D- dos dois lados (o cabo encaixa virado): os dois D+
    se juntam pela face de baixo e os dois D- pela de cima. Devolve trilhas, vias, pontas para o
    roteador e os pads que ficam fora do roteamento."""
    from rotear import PontaFixa
    X, ye = X_USB, Y_USB + 4.77          # ye: ponta de dentro dos pads
    tr, vias, pontas = [], [], []

    def seg(rede, pts, w=0.2, camada="F.Cu"):
        for (a, b), (c, d) in zip(pts, pts[1:]):
            tr.append(dict(x0=round(X + a, 4), y0=round(ye + b, 4), x1=round(X + c, 4), y1=round(ye + d, 4),
                           w=w, camada=camada, rede=rede, fixo=True))

    def ponta(rede, a, b, camada="F.Cu"):
        pontas.append(PontaFixa("J12", "s" + rede.strip("/"), X + a, ye + b, rede, w=0.4, camadas=(camada,)))

    seg("/USB_CC2", [(-1.75, -0.3), (-1.75, 0.5), (-2.0, 0.75), (-2.0, 3.4)])
    ponta("/USB_CC2", -2.0, 3.4)
    # D+: B6 (esquerda) e A6 descem a vias e se juntam embaixo; segue pela face de baixo
    seg("/USB_DP", [(-0.75, -0.3), (-0.75, 0.25), (-1.25, 0.75), (-1.25, 1.4)])
    seg("/USB_DP", [(0.25, -0.3), (0.25, 0.75), (0.5, 1.0), (0.5, 1.4)])
    vias += [(X - 1.25, ye + 1.4, "/USB_DP"), (X + 0.5, ye + 1.4, "/USB_DP")]
    seg("/USB_DP", [(-1.25, 1.4), (0.5, 1.4), (0.5, 3.4)], camada="B.Cu")
    ponta("/USB_DP", 0.5, 3.4, "B.Cu")
    # D-: A7 e B7 se juntam em cima, abaixo das vias do D+
    seg("/USB_DM", [(-0.25, -0.3), (-0.25, 2.2), (1.25, 2.2)])
    seg("/USB_DM", [(0.75, -0.3), (0.75, 0.25), (1.25, 0.75), (1.25, 2.2), (1.25, 3.4)])
    ponta("/USB_DM", 1.25, 3.4)
    seg("/USB_CC1", [(1.25, -0.3), (1.25, 0.25), (1.75, 0.75), (1.75, 2.6), (2.35, 3.2), (2.35, 3.4)])
    ponta("/USB_CC1", 2.35, 3.4)
    for s in (-1, 1):
        seg("/VBUS", [(s * 2.45, -0.3), (s * 2.45, 0.3), (s * 2.95, 0.8), (s * 2.95, 2.4), (s * 3.45, 2.9),
                      (s * 3.45, 3.4)], w=0.4)
        ponta("/VBUS", s * 3.45, 3.4)
        # GND do conector direto na carcaça (pernas passantes, ligadas aos planos)
        seg("/GND", [(s * 3.25, -0.7), (s * 4.32, -1.1)], w=0.4)
    excluir = {("J12", n) for n in ("A1", "A12", "B1", "B12", "A4", "A9", "B4", "B9", "A5", "B5", "A6", "B6",
                                    "A7", "B7")}
    return tr, vias, pontas, excluir


LARGURAS = {
    "/+24V_IN": 1.5, "/+24V_F": 1.5, "/+24V": 1.5, "/SW_5V": 1.5, "/+5V": 1.2,
    "/+3V3": 0.4, "/+24V_REL": 1.0, "/+24V_SENS": 0.5, "/+24V_LOOP_F": 0.5, "/+24V_LOOP": 0.5,
    "/LIM_E": 0.5, "/+24V_DCDC": 0.5, "/+24V_ISO": 0.5, "/0V_ISO": 0.5, "/+24V_PAINEL": 0.6,
    "/+3V3_PAINEL": 0.5, "/AI_LOOP": 0.4, "/TC_A": 0.4, "/TC_BIAS": 0.4, "/+3V3_1W": 0.4,
    "/SIN_VERDE_K": 0.5, "/SIN_AZUL_K": 0.5, "/SIN_VERM_K": 0.5, "/VBAT": 0.4,
    "/VBUS": 0.5, "/VBUS_F": 0.5, "/+5V_LDO": 0.8, "/RADIO_5V_SW": 0.5, "/+5V_RADIO": 0.5,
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
        # 0,4 mm é a largura máxima que entra no pino do meio dos SOT-23-6 (passo 0,95 mm) com folga de 0,2 mm
        regras = Regras(folga=0.2, padrao=0.25, larguras=dict(LARGURAS, **({"/GND": 0.45} if grupos else {})))
        fixos, vias_fixas, pontas, excl = saida_usb()
        R = Roteador(P, regras, regiao_de=lambda r: 1 if r in ILHA else 0, mapa_regioes=reg,
                     virtuais=pontas, excluir=excl)
        for t in fixos:
            R.cobre_fixo(t["rede"], t["camada"], t["x0"], t["y0"], t["x1"], t["y1"], t["w"])
        for x, y, rede in vias_fixas:
            R.via_fixa(rede, x, y)
        # GND do miolo do ESP32 (pad central com vias térmicas) até a face de baixo, pela faixa sem
        # pinos do alto do módulo: sem isso, trilhas em volta podem ilhar o pad central
        u3 = P.inst["U3"]
        for dx in (-5.75, 0.25, 6.25):
            R.via_fixa("/GND", u3.x + dx, u3.y - 9.15)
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
    """Áreas sem trilha na camada de cima: miolo do módulo ESP32, entre os pads do indutor e sob a
    carcaça metálica da USB-C (até antes dos pads de sinal)."""
    from fp import girar
    for ref, (lx0, ly0, lx1, ly1) in [("U3", (-7.6, -9.85, 7.6, 8.1)), ("L1", (-3.3, -6.0, 3.3, 6.0)),
                                      ("J12", (-4.5, -3.25, 4.5, 3.65))]:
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
