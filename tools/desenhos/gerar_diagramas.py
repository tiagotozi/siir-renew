"""Gera os diagramas elétricos e de instalação em docs/img/*.svg.

Uso (na raiz do repositório):
    python tools/desenhos/gerar_diagramas.py
"""
import os
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)
from svgel import Desenho  # noqa: E402

SAIDA = os.path.join(AQUI, "..", "..", "docs", "img")
AZUL = "#1a4d8f"
VERM = "#b3261e"
VERDE = "#2e7d32"
CINZA = "#666"


# =====================================================================================
FASE2 = "#4e342e"


def alimentacao():
    d = Desenho(1500, 960, "01 · Alimentação e proteção do quadro de automação (rede trifásica 220 V)",
                "220 V entre duas fases (L1–L2), sem depender de neutro · fonte de controle separada da fonte das solenoides")
    L1, L2 = 200, 224

    def ramal(x, rot, y=250):
        """Derivação bipolar: L1 em x, L2 em x+24, disjuntor bipolar logo abaixo."""
        d.ponto(x, L1)
        d.ponto(x + 24, L2)
        d.linha(x, L1, x, y, cor=VERM)
        d.linha(x + 24, L2, x + 24, y, cor=FASE2)
        d.disjuntor(x, y)
        d.disjuntor(x + 24, y)
        d.linha(x - 6, y + 20, x + 30, y + 20, w=1, tracejado=True)
        d.texto(x + 34, y + 24, rot, 11)
        return y + 40

    d.texto(40, 84, "Do quadro de força da bomba: duas fases + terra (circuito exclusivo)", 12, peso="bold")
    d.borne(60, 100, "X1:L1")
    d.borne(100, 100, "X1:L2")
    d.borne(150, 100, "X1:PE")
    d.linha(60, 105, 60, 130, cor=VERM)
    d.linha(100, 105, 100, 130, cor=FASE2)
    d.disjuntor(60, 130)
    d.disjuntor(100, 130)
    d.linha(52, 150, 108, 150, w=1, tracejado=True)
    d.texto(180, 150, "Q1 · disjuntor bipolar 10 A curva C (geral)", 11)
    d.linha(60, 170, 60, L1, cor=VERM)
    d.linha(100, 170, 100, L2, cor=FASE2)
    d.linha(60, L1, 1440, L1, w=2.2, cor=VERM)
    d.texto(1440, L1 - 6, "L1 (fase)", 11, anc="end", cor=VERM, peso="bold")
    d.linha(100, L2, 1440, L2, w=2.2, cor=FASE2)
    d.texto(1250, L2 + 16, "L2 (fase) · 220 V entre L1 e L2", 11, anc="end", cor=FASE2, peso="bold")
    d.ponto(60, L1)
    d.ponto(100, L2)
    d.linha(150, 105, 150, 880, cor=VERDE)
    d.texto(160, 892, "PE · barra de terra do quadro → haste (≤ 10 Ω)", 11, cor=VERDE)
    d.terra(150, 880)

    # DPS: direto nas fases, logo depois de Q1 (o próprio Q1 protege)
    d.ponto(200, L1)
    d.ponto(224, L2)
    d.linha(200, L1, 200, 330, cor=VERM)
    d.linha(224, L2, 224, 330, cor=FASE2)
    d.bloco(170, 330, 150, 64, "F1 · DPS classe II", ["2 polos, 275 V, 20 kA", "L1–PE e L2–PE"], preench="#fff4e5")
    d.linha(245, 394, 245, 420, cor=VERDE)
    d.linha(150, 420, 245, 420, cor=VERDE)
    d.ponto(150, 420)

    # ---------- ramal A: fonte de CONTROLE
    xa = 390
    y = ramal(xa, "Q2 · 2 A")
    d.bloco(xa - 40, 330, 200, 100, "G1 · fonte de CONTROLE", ["24 Vcc 30 W, trilho DIN", "ex.: Mean Well HDR-30-24", "placa CPU + bobinas dos relés"], preench="#eef4fb")
    d.linha(xa, y, xa, 330, cor=VERM)
    d.linha(xa + 24, y, xa + 24, 330, cor=FASE2)
    d.linha(xa + 160, 360, 600, 360, cor=VERM)
    d.texto(xa + 166, 355, "+24 V", 10, cor=VERM)
    d.fusivel(600, 340, "")
    d.texto(612, 336, "F2 · 2 A", 11)
    d.linha(600, 380, 600, 470, cor=VERM)
    d.borne(600, 474, "Placa CPU · J1:1 (+24 V)", lado="d")
    d.linha(xa + 160, 410, 560, 410, cor=AZUL)
    d.texto(xa + 166, 405, "0 V", 10, cor=AZUL)
    d.linha(560, 410, 560, 520, cor=AZUL)
    d.borne(560, 524, "Placa CPU · J1:2 (0 V)", lado="d")

    # ---------- ramal B: fonte das SOLENOIDES
    xb = 860
    y = ramal(xb, "Q3 · 4 A")
    d.bloco(xb - 40, 330, 210, 100, "G2 · fonte das SOLENOIDES", ["24 Vcc 100 W, trilho DIN", "ex.: Mean Well HDR-100-24", "só as solenoides (X10)"], preench="#eef4fb")
    d.linha(xb, y, xb, 330, cor=VERM)
    d.linha(xb + 24, y, xb + 24, 330, cor=FASE2)
    d.linha(xb + 170, 360, 1090, 360, cor=VERM)
    d.fusivel(1090, 340, "")
    d.texto(1102, 336, "F3 · 4 A", 11)
    d.linha(1090, 380, 1090, 470, cor=VERM)
    d.borne(1090, 474, "X10:+ (comum das solenoides)", lado="d")
    d.linha(xb + 170, 410, 1050, 410, cor=AZUL)
    d.linha(1050, 410, 1050, 520, cor=AZUL)
    d.borne(1050, 524, "X10:− (retorno)", lado="d")
    d.nota(xb - 40, 680, ["Solenoides 24 Vca: troque G2 por T1, trafo 220/24 Vca 100 VA",
                          "(primário entre L1 e L2), com F3 no secundário.",
                          "Solenoides 12 Vcc: G2 de 12 V (HDR-100-12).",
                          "Separar as fontes: um curto nas solenoides não derruba a CPU."], tam=11)

    # 0 V único ponto de terra
    d.linha(560, 520, 560, 640, cor=AZUL, tracejado=True)
    d.linha(1050, 520, 1050, 640, cor=AZUL, tracejado=True)
    d.linha(150, 640, 1050, 640, cor=VERDE, tracejado=True)
    d.ponto(150, 640)
    d.ponto(560, 640)
    d.texto(600, 634, "0 V de G1 e G2 unidos e aterrados em UM ponto", 10, cor=VERDE)

    # ---------- motores monofásicos 220 V (injetora, agitadores)
    xm = 1290
    y = ramal(xm, "Q4..Q7", 250)
    d.texto(xm - 10, 310, "disj.-motor", 9, anc="end", cor=CINZA)
    d.linha(xm, y, xm, 360, cor=VERM)
    d.linha(xm + 24, y, xm + 24, 360, cor=FASE2)
    d.contato_na(xm, 360)
    d.contato_na(xm + 24, 360)
    d.linha(xm - 12, 380, xm + 30, 380, w=1, tracejado=True)
    d.texto(xm + 36, 384, "K2..K5", 11, peso="bold")
    d.linha(xm, 400, xm, 440, cor=VERM)
    d.linha(xm + 24, 400, xm + 24, 440, cor=FASE2)
    d.motor(xm + 12, 458, "M")
    d.texto(xm + 12, 495, "Injetora / agitadores", 10, anc="middle")
    d.texto(xm + 12, 509, "monofásicos 220 V", 10, anc="middle")
    d.nota(1180, 560, ["Os dois polos abertos pelo contator.",
                       "Motor trifásico: alimente do quadro de",
                       "força (disjuntor-motor + contator tripolar);",
                       "a BOBINA vem do diagrama 02."], tam=11)

    d.nota(170, 720, ["Cabos: 220 V em 2,5 mm² (Q1) e 1,5 mm² (ramais); 24 V em 1,0 mm².",
                      "DPS com cabo curto (≤ 50 cm somando ida e volta) até a barra de terra.",
                      "Rede 380/220 V (fase-neutro 220 V): use L1 e N no lugar de L1 e L2, e DPS L–PE e N–PE.",
                      "Nunca ligue 380 V aqui: fontes, trafo e contatos dos relés são para até 250 V."], tam=11)
    d.salvar(os.path.join(SAIDA, "01_alimentacao.svg"))


# =====================================================================================
def comando_bomba():
    d = Desenho(1500, 960, "02 · Comando da bomba, injetora e agitadores (comando 220 V entre fases)",
                "O controlador entra no comando que já existe · Manual/0/Automático · emergência, falta de fase e intertravamentos em hardware")
    L, N = 120, 820
    d.linha(120, L, 900, L, w=2.2, cor=VERM)
    d.texto(126, L - 8, "L1 comando (do quadro da bomba)", 11, cor=VERM, peso="bold")
    d.linha(120, N, 900, N, w=2.2, cor=FASE2)
    d.texto(126, N + 18, "L2 comando · 220 V entre L1 e L2 · fusível também nesta fase (F0b)", 11, cor=FASE2, peso="bold")

    x = 200
    d.ponto(x, L)
    d.fusivel(x, L, "")
    d.texto(x + 12, L + 25, "F0a · fusível de comando 2 A (L1)", 10)
    d.linha(x, L + 40, x, 170)
    d.botao(x, 170, nf=True, cogumelo=True)
    d.texto(x + 32, 190, "S0 · EMERGÊNCIA 11-12 (NF)", 10, peso="bold", cor=VERM)
    d.linha(x, 210, x, 250)
    A = 240
    d.ponto(x, A)
    d.linha(x, A, 860, A)
    d.texto(560, A - 6, "comando liberado pela emergência", 10, cor=CINZA)
    d.termico(x, 250)
    d.texto(x + 32, 275, "F1 · relé térmico 95-96 (existente)", 10)
    d.linha(x, 290, x, 300)
    d.contato_na(x, 300, "")
    d.texto(x + 14, 318, "RF · relé de falta/sequência", 10, peso="bold", cor="#b26a00")
    d.texto(x + 14, 332, "de fase (contato NA)", 10, cor="#b26a00")
    d.linha(x, 340, x, 350)
    d.ponto(x, 350)
    d.linha(x, 350, 400, 350)
    # MAN
    d.contato_na(x, 360, "")
    d.linha(x, 350, x, 360)
    d.texto(x - 70, 386, "S1 MAN", 11, peso="bold")
    d.botao(x, 410, nf=True)
    d.linha(x, 400, x, 410)
    d.texto(x - 104, 436, "S2 desliga (exist.)", 10)
    d.linha(x, 450, x, 460)
    d.ponto(x, 460)
    d.botao(x, 460)
    d.texto(x - 92, 486, "S3 liga (exist.)", 10)
    d.linha(x, 460, 270, 460)
    d.contato_na(270, 460, "")
    d.texto(282, 486, "K1 13-14 (selo)", 10)
    d.linha(270, 500, 270, 520)
    d.linha(x, 500, x, 520)
    d.linha(x, 520, 270, 520)
    d.ponto(x, 520)
    # AUT
    d.linha(400, 350, 400, 360)
    d.contato_na(400, 360, "")
    d.texto(412, 386, "S1 AUT", 11, peso="bold")
    d.linha(400, 400, 400, 420)
    d.contato_na(400, 420, "")
    d.texto(412, 438, "Relé S25 da placa", 10, peso="bold", cor=AZUL)
    d.texto(412, 452, "X3:1–2 (contato seco)", 10, cor=AZUL)
    d.linha(400, 460, 400, 560)
    d.linha(x, 520, x, 560)
    d.linha(x, 560, 400, 560)
    d.ponto(x, 560)
    d.linha(x, 560, x, 620)

    def bobina_rc(xx, rot):
        d.bobina(xx, 620, rot)
        d.ret(xx - 52, 628, 26, 24, w=1, preench="#fff7e0")
        d.texto(xx - 39, 645, "RC", 9, anc="middle", peso="bold")
        d.linha(xx - 39, 628, xx - 39, 622, w=1)
        d.linha(xx - 39, 622, xx, 622, w=1)
        d.linha(xx - 39, 652, xx - 39, 658, w=1)
        d.linha(xx - 39, 658, xx, 658, w=1)
        d.linha(xx, 660, xx, N)
        d.ponto(xx, N)

    bobina_rc(x, "K1 · contator da bomba (existente)")
    # Injetora
    x = 600
    d.ponto(x, A)
    d.linha(x, A, x, 290)
    d.contato_na(x, 290, "")
    d.texto(x + 12, 308, "Relé S26 da placa", 10, peso="bold", cor=AZUL)
    d.texto(x + 12, 322, "X3:3–4", 10, cor=AZUL)
    d.linha(x, 330, x, 380)
    d.contato_na(x, 380, "")
    d.texto(x + 12, 398, "K1 23-24 (bloco aux.)", 10, peso="bold")
    d.texto(x + 12, 412, "injetora SÓ com bomba", 10, cor=VERM)
    d.linha(x, 420, x, 620)
    bobina_rc(x, "K2 · injetora")
    # Agitadores
    x = 800
    d.ponto(x, A)
    d.linha(x, A, x, 290)
    d.contato_na(x, 290, "")
    d.texto(x + 12, 308, "Relés S30..S32", 10, peso="bold", cor=AZUL)
    d.texto(x + 12, 322, "X3:5–10", 10, cor=AZUL)
    d.linha(x, 330, x, 620)
    bobina_rc(x, "K3..K5")
    d.texto(230, 700, "RC = supressor nas bobinas (módulo do próprio contator", 10, cor=CINZA)
    d.texto(230, 714, "ou RC 0,22 µF + 100 Ω, 400 V): protege os contatos", 10, cor=CINZA)
    d.texto(230, 728, "dos relés da placa e reduz o ruído no quadro.", 10, cor=CINZA)

    # Sinais 24 V para a placa
    d.ret(960, 100, 500, 400, rx=6, preench="#f5f8fc", cor=AZUL)
    d.texto(980, 124, "Sinais para a placa CPU (24 V isolado, J8)", 11, peso="bold", cor=AZUL)
    d.linha(1000, 160, 1400, 160, cor=VERM)
    d.texto(1000, 152, "+24 V isolado (J8:1, sai da própria placa)", 10, cor=VERM)
    x = 1060
    d.ponto(x, 160)
    d.contato_na(x, 180, "")
    d.linha(x, 160, x, 180)
    d.texto(x + 12, 198, "K1 33-34 (bloco aux.)", 10, peso="bold")
    d.linha(x, 220, x, 260)
    d.borne(x, 264, "J8:2 · retorno do contator", lado="d")
    d.texto(980, 300, "fechado = bomba ligada (retorno)", 10, cor=CINZA)
    x = 1300
    d.ponto(x, 160)
    d.botao(x, 180, nf=True, cogumelo=True)
    d.linha(x, 160, x, 180)
    d.texto(x - 36, 248, "S0 21-22 (NF)", 10, peso="bold", cor=VERM, anc="end")
    d.linha(x, 220, x, 260)
    d.borne(x, 264, "J8:3 · emergência", lado="d")
    d.texto(1180, 300, "aberto ou fio rompido = emergência", 10, cor=CINZA)
    d.nota(980, 340, ["Não use outra fonte nestes contatos: o +24 V vem do J8:1",
                      "(isolado do resto da placa) e volta pelo optoacoplador.",
                      "S0 é UM botão com DOIS contatos NF: 11-12 corta o comando",
                      "em 220 V; 21-22 avisa a placa. A emergência funciona",
                      "mesmo com o controlador desligado ou travado.",
                      "Em K1: 13-14 (selo, já existe), 23-24 e 33-34",
                      "→ instale um bloco auxiliar 2NA frontal."], tam=11)

    d.ret(960, 530, 500, 290, rx=6, preench="#fffaf0", cor="#b26a00")
    d.texto(980, 554, "Falta de fase e outras partidas", 11, peso="bold", cor="#b26a00")
    d.nota(980, 578, ["RF (ex.: relé supervisor trifásico, ajustado para 220 V):",
                      "sem uma fase, com fase invertida ou tensão fora da faixa,",
                      "abre o comando de K1. A placa vê 'contator sem retorno',",
                      "suspende a fila e alarma. Se o quadro já tem RF, use o dele.",
                      "",
                      "Soft-starter ou inversor: S25 (via S1 AUT) na entrada de",
                      "partida (contato seco) e o relé 'em operação' no lugar de",
                      "K1 33-34. Comando em 380 V: NÃO ligar nos relés da placa",
                      "(máx. 250 V); use relé de interface com bobina 24 V.",
                      "Em MAN (ou controlador desligado) a bomba funciona como hoje;",
                      "a placa avisa 'bomba ligada sem comando'."], tam=11)
    d.salvar(os.path.join(SAIDA, "02_comando_bomba.svg"))


# =====================================================================================
def ligacoes_campo():
    d = Desenho(1500, 960, "03 · Ligações de campo: solenoides e sensores",
                "Saídas das placas de relés para as solenoides do cabeçal · bornes de sensores da placa CPU")
    # ---------------- solenoides
    B, R = 150, 640
    d.linha(90, B, 860, B, w=2.2, cor=VERM)
    d.texto(90, B - 8, "+ solenoides (X10:+, de G2 e F3: 24 Vcc · ou T1 e F3: 24 Vca)", 11, cor=VERM, peso="bold")
    d.linha(90, R, 860, R, w=2.2, cor=AZUL)
    d.texto(90, R + 18, "retorno comum (X10:−)", 11, cor=AZUL, peso="bold")
    saidas = [("S1", "Setor 1"), ("S2", "Setor 2"), ("S3", "Setor 3"), ("…", ""), ("S24", "Setor 24"),
              ("S27", "Válv. tanque 1"), ("S28", "Válv. tanque 2"), ("S29", "Válv. tanque 3"), ("S33", "Retrolavagem")]
    d.ret(110, 175, 750, 90, rx=6, tracejado=True, cor=CINZA)
    d.texto(120, 192, "Placas de relés (contato NA, 10 A / 250 V)", 10, cor=CINZA)
    for i, (sd, nome) in enumerate(saidas):
        x = 150 + i * 85
        if sd == "…":
            d.texto(x, 400, "…", 22, anc="middle")
            continue
        d.ponto(x, B)
        d.linha(x, B, x, 200)
        d.contato_na(x, 200, "")
        d.texto(x + 8, 222, sd, 11, peso="bold", cor=AZUL)
        d.linha(x, 240, x, 300)
        d.borne(x, 304, "")
        d.texto(x - 8, 290, "X10:" + sd[1:], 9, anc="end", cor=AZUL)
        d.linha(x, 309, x, 480, tracejado=True)
        d.solenoide(x, 480, "")
        d.texto(x, 545, nome, 9, anc="middle")
        d.linha(x, 520, x, R)
        d.ponto(x, R)
    d.ret(110, 460, 750, 100, rx=6, tracejado=True, cor=VERDE)
    d.texto(120, 575, "Painel de solenoides do cabeçal (comando hidráulico por microtubo até as válvulas dos setores)", 10, cor=VERDE)
    d.nota(90, 690, ["Cabo: multipolar 1,0 mm² (até 30 m) ou 1,5 mm² (até 60 m), um condutor por solenoide e",
                     "retorno comum dimensionado para 2 solenoides ao mesmo tempo (troca de setor).",
                     "Um setor que abre várias válvulas usa UMA saída: ligue as solenoides em paralelo.",
                     "Solenoides em Vcc: diodo 1N4007 em antiparalelo em cada bobina (na própria solenoide).",
                     "Solenoides latch (pulso) não são compatíveis com esta versão."], tam=11)

    # ---------------- sensores (tabela)
    x0, y0 = 900, 90
    d.texto(x0, y0, "Bornes de sensores da placa CPU", 13, peso="bold")
    linhas = [
        ("J3 PRESSÃO", "+24 · AI", "Transdutor 4–20 mA, 2 fios,", "após o filtro (limitado a 27 mA)", "par trançado blindado 2×0,5"),
        ("J4 CORRENTE", "TC1 · TC2", "SCT-013 numa fase do motor", "(no quadro da bomba)", "cabo do TC, até 5 m"),
        ("J5 RS485", "+24 · 0V · A · B", "Sensor de temperatura e UR", "no abrigo (até 10 m)", "2 pares tranç. blind. 0,5 mm²"),
        ("J6 1-WIRE", "3V3 · DQ · 0V", "DS18B20 (temp. reserva)", "no mesmo abrigo", "3 vias blindado 0,5 mm²"),
        ("J7 CHUVA", "+24i · IN", "Pluviômetro de báscula", "(contato seco, entrada isolada)", "2 vias 0,5 mm²"),
        ("J8 ENTRADAS", "+24i · CONT · EMERG", "Retorno K1 33-34 e", "emergência S0 21-22 (isoladas)", "ver diagrama 02"),
        ("J9 PAINEL", "8 vias, só 3,3 V", "OLED (I2C próprio, 3,3 V) e", "3 botões da porta", "multivias 0,5 mm², NÃO flat"),
        ("J11 SINALEIROS", "+24 · VD · AZ · VM", "3 sinaleiros 24 V 22 mm", "(borne de 4 vias: não troca com o J9)", "multivias 0,5 mm²"),
        ("J10 RELÉS", "JST-XH 8 vias", "Placas de relés 1..3, com o", "reset do watchdog (pino 8)", "até 50 cm no total"),
    ]
    yy = y0 + 16
    d.ret(x0, yy, 560, 26, preench="#eef4fb")
    for cx, t in [(x0 + 8, "Borne"), (x0 + 118, "Vias"), (x0 + 250, "Liga em"), (x0 + 420, "Cabo")]:
        d.texto(cx, yy + 18, t, 11, peso="bold")
    for i, (b, v, l1, l2, cabo) in enumerate(linhas):
        y = yy + 26 + i * 46
        d.ret(x0, y, 560, 46, preench="#fff" if i % 2 else "#fafbf9", w=0.8)
        d.texto(x0 + 8, y + 19, b, 11, peso="bold", cor=AZUL)
        d.texto(x0 + 118, y + 19, v, 10)
        d.texto(x0 + 250, y + 19, l1, 10)
        d.texto(x0 + 250, y + 34, l2, 10, cor=CINZA)
        d.texto(x0 + 420, y + 19, cabo, 9.5)
    d.nota(x0, yy + 26 + len(linhas) * 46 + 26, [
        "Todos os bornes são plugáveis: a placa sai sem soltar fios.",
        "Blindagens: ligadas ao PE só do lado do quadro.",
        "Cabos de sinal separados dos de 220 V (outro eletroduto",
        "ou, no mínimo, 20 cm de distância).",
        "RS485: resistor de terminação de 120 Ω ligado (jumper JP1)",
        "na placa; o sensor no abrigo é o outro extremo.",
        "Entradas de campo com DPS de sinal quando o cabo",
        "sai do quadro (abrigo, pluviômetro, transdutor).",
    ], tam=11)
    d.salvar(os.path.join(SAIDA, "03_ligacoes_campo.svg"))


# =====================================================================================
def layout_quadro():
    d = Desenho(1500, 960, "04 · Quadro de automação: porta e placa de montagem",
                "Caixa de policarbonato IP65, 600 × 400 × 200 mm (até 48 saídas) · antena Wi-Fi externa · proporções aproximadas")
    # ---------------- porta
    x0, y0 = 60, 110
    d.ret(x0, y0, 400, 600, w=2.2, rx=8, preench="#f4f6f3")
    d.texto(x0 + 200, y0 - 12, "PORTA (vista de frente)", 12, anc="middle", peso="bold")
    d.ret(x0 + 130, y0 + 40, 140, 80, rx=4, preench="#1d2a1f")
    d.texto(x0 + 200, y0 + 75, "OLED 128×64", 11, anc="middle", cor="#9fe39f")
    d.texto(x0 + 200, y0 + 92, "(janela de acrílico)", 9, anc="middle", cor="#9fe39f")
    for i, (cor, rot) in enumerate([("#2e7d32", "OK (24 V)"), ("#1565c0", "Irrigando"), ("#c62828", "Alarme")]):
        cx = x0 + 110 + i * 90
        d.circ(cx, y0 + 175, 14, preench=cor)
        d.texto(cx, y0 + 207, rot, 10, anc="middle")
    for i, (cor, rot) in enumerate([("#c62828", "PARAR / RETOMAR"), ("#333", "PULAR SETOR"), ("#1565c0", "TELA")]):
        cx = x0 + 110 + i * 90
        d.circ(cx, y0 + 260, 16, preench=cor)
        d.circ(cx, y0 + 260, 9, preench="#fff", w=0)
        d.texto(cx, y0 + 294, rot, 9, anc="middle")
    d.circ(x0 + 110, y0 + 390, 34, preench="#f5d000")
    d.circ(x0 + 110, y0 + 390, 22, preench="#c62828")
    d.texto(x0 + 110, y0 + 444, "EMERGÊNCIA S0", 10, anc="middle", peso="bold")
    d.texto(x0 + 110, y0 + 458, "(2 NF, com trava)", 9, anc="middle")
    d.circ(x0 + 290, y0 + 390, 22, preench="#333")
    d.linha(x0 + 290, y0 + 372, x0 + 290, y0 + 408, w=5, cor="#fff")
    d.texto(x0 + 250, y0 + 360, "MAN", 10, anc="middle")
    d.texto(x0 + 290, y0 + 356, "0", 10, anc="middle")
    d.texto(x0 + 330, y0 + 360, "AUT", 10, anc="middle")
    d.texto(x0 + 290, y0 + 444, "SELETORA S1", 10, anc="middle", peso="bold")
    d.ret(x0 + 40, y0 + 500, 150, 70, rx=4, preench="#fff")
    d.texto(x0 + 115, y0 + 530, "Etiqueta Wi-Fi", 10, anc="middle", peso="bold")
    d.texto(x0 + 115, y0 + 546, "QR code + senha", 9, anc="middle")
    d.ret(x0 + 220, y0 + 500, 140, 70, rx=4, preench="#fff")
    d.texto(x0 + 290, y0 + 530, "Identificação", 10, anc="middle", peso="bold")
    d.texto(x0 + 290, y0 + 546, "nº série · telefone", 9, anc="middle")

    # ---------------- placa de montagem
    x0, y0 = 540, 110
    W, H = 900, 600
    d.ret(x0, y0, W, H, w=2.2, rx=8, preench="#fbfbf8")
    d.texto(x0 + W / 2, y0 - 12, "PLACA DE MONTAGEM (interior)", 12, anc="middle", peso="bold")

    def trilho(y):
        d.ret(x0 + 20, y + 30, W - 40, 8, preench="#bbb", w=0.5)

    def canaleta(y, rot="canaleta 40×40"):
        d.ret(x0 + 20, y, W - 40, 28, preench="#e6e6e6", w=0.8)
        d.texto(x0 + W - 30, y + 18, rot, 9, anc="end", cor=CINZA)

    canaleta(y0 + 14)
    # fileira 1: proteção e fontes
    y = y0 + 52
    trilho(y)
    itens = [("Q1", 36, "#fff"), ("F1 DPS", 36, "#fff4e5"), ("Q2", 36, "#fff"), ("Q3", 36, "#fff"),
             ("Q4", 45, "#fff"), ("Q5", 45, "#fff"), ("Q6", 45, "#fff"), ("Q7", 45, "#fff"),
             ("G1 controle", 70, "#eef4fb"), ("G2 solenoides", 100, "#eef4fb"),
             ("F2", 18, "#fff"), ("F3", 18, "#fff"), ("DPS sinal", 54, "#fff4e5")]
    cx = x0 + 34
    for rot, l, cor in itens:
        d.ret(cx, y, l, 70, preench=cor, w=1, rx=2)
        d.texto(cx + l / 2, y + 40, rot, 9 if l < 40 else 10, anc="middle", rot=-90 if l < 40 else 0)
        cx += l + 8
    canaleta(y0 + 140)
    # fileira 2: placas
    y = y0 + 180
    d.ret(x0 + 34, y, 100, 100, preench="#e8f5e9", rx=3)
    d.texto(x0 + 84, y + 46, "Placa CPU", 11, anc="middle", peso="bold")
    d.texto(x0 + 84, y + 62, "100×100", 9, anc="middle")
    for i in range(3):
        bx = x0 + 160 + i * 240
        d.ret(bx, y, 220, 100, preench="#e8f5e9" if i == 0 else "#f1f8f1", rx=3, tracejado=i > 0)
        d.texto(bx + 110, y + 46, f"Placa de relés {i + 1} (S{i * 16 + 1}..S{i * 16 + 16})", 11, anc="middle", peso="bold")
        d.texto(bx + 110, y + 62, "220×100 · " + ("sempre" if i == 0 else "se > 16 saídas"), 9, anc="middle")
    d.texto(x0 + 34, y + 118, "Placas em suportes de trilho DIN (perfil para PCB) ou espaçadores M3 de 10 mm", 9, cor=CINZA)
    canaleta(y0 + 310)
    # fileira 3: contatores
    y = y0 + 352
    trilho(y)
    cx = x0 + 34
    for rot in ["K2 injetora", "K3 agit. 1", "K4 agit. 2", "K5 agit. 3"]:
        d.ret(cx, y, 60, 70, preench="#fff", w=1, rx=2)
        d.texto(cx + 30, y + 38, rot.split()[0], 11, anc="middle", peso="bold")
        d.texto(cx + 30, y + 54, " ".join(rot.split()[1:]), 8, anc="middle")
        cx += 70
    d.texto(cx + 10, y + 62, "minicontatores 9 A, bobina 220 Vca, com supressor RC (ou relés de interface 16 A para motores ≤ 0,5 cv)", 9, cor=CINZA)
    canaleta(y0 + 440)
    # fileira 4: bornes
    y = y0 + 480
    trilho(y)
    cx = x0 + 34
    grupos = [("X1", 3, "L1 · L2 · PE"), ("X3", 10, "comando K1..K5"), ("X5", 3, "retorno/emerg."),
              ("X10", 30, "solenoides S1..S33 + comuns")]
    for rot, n, desc in grupos:
        for k in range(n):
            d.ret(cx + k * 9, y, 8, 60, preench="#d9e6f5" if rot != "X1" else "#f5e0d9", w=0.6)
        d.texto(cx + n * 9 / 2, y + 76, rot, 10, anc="middle", peso="bold")
        d.texto(cx + n * 9 / 2, y + 90, desc, 8, anc="middle", cor=CINZA)
        cx += n * 9 + 22
    d.ret(cx + 10, y + 20, 120, 18, preench="#cfe8cf", w=1)
    d.texto(cx + 70, y + 33, "barra PE", 10, anc="middle", cor=VERDE, peso="bold")
    # prensa-cabos
    for k in range(9):
        d.circ(x0 + 80 + k * 95, y0 + H + 22, 10, preench="#ddd")
    d.texto(x0 + W / 2, y0 + H + 54, "Prensa-cabos na face de baixo (M20/M25), nenhum furo em cima · sinais de um lado, 220 V do outro", 10, anc="middle")
    d.nota(60, 760, ["Caixa de policarbonato (a metálica bloqueia o Wi-Fi): antena externa RP-SMA na lateral, ligada ao U.FL do ESP32.",
                     "Dissipação total ≈ 20 W: caixa IP65 sem ventilação, longe do sol direto; placas com verniz de proteção.",
                     "Separe fisicamente 220 V (fileiras 1 e 3) dos sinais (fileira 2) e use canaletas separadas para os sinais.",
                     "Identifique todos os fios com anilhas iguais aos nomes dos bornes (X10:3, J5:A...).",
                     "Até 16 saídas (ex.: 7 setores + bomba, injetora, tanques, agitador, retrolavagem): UMA placa de relés,",
                     "caixa 500 × 400 × 200 mm; as saídas auxiliares são escolhidas na Configuração (padrão S25..S33)."], tam=11)
    d.salvar(os.path.join(SAIDA, "04_layout_quadro.svg"))


# =====================================================================================
def instalacao_cabecal():
    d = Desenho(1500, 960, "05 · Instalação no cabeçal (planta, sem escala)",
                "Onde fica cada parte: casa de bomba, cabeçal hidráulico, tanques, sensores de clima e aterramento")
    # casa de bomba
    d.ret(60, 100, 820, 500, w=2.4, rx=4, preench="#fafaf7")
    d.texto(72, 122, "CASA DE BOMBA / CABEÇAL (coberta)", 12, peso="bold")
    # quadros na parede
    d.ret(80, 140, 150, 80, preench="#f5e0d9", rx=3)
    d.texto(155, 175, "Quadro de força", 11, anc="middle", peso="bold")
    d.texto(155, 191, "da bomba (existente)", 10, anc="middle")
    d.ret(250, 140, 150, 80, preench="#e8f5e9", rx=3)
    d.texto(325, 175, "Quadro de", 11, anc="middle", peso="bold")
    d.texto(325, 191, "automação (novo)", 11, anc="middle", peso="bold")
    d.linha(230, 180, 250, 180, w=3, cor="#b26a00")
    d.texto(240, 236, "comando + 220 V + TC", 9, anc="middle", cor="#b26a00")
    # bomba
    d.circ(160, 330, 34, preench="#fff")
    d.texto(160, 335, "BOMBA", 10, anc="middle", peso="bold")
    d.linha(160, 220, 160, 296, w=3, cor="#b26a00")
    # tubulação principal
    yt = 330
    d.linha(194, yt, 840, yt, w=8, cor="#5b8fc9")
    d.texto(840, yt - 14, "→ linha principal", 10, anc="end", cor=AZUL)
    # ponto de injeção
    xi = 280
    d.circ(xi, yt, 8, preench="#b26a00", w=0)
    d.texto(xi - 14, yt + 26, "ponto de injeção", 10, anc="end", peso="bold")
    d.texto(xi - 14, yt + 40, "(antes do filtro)", 9, anc="end")
    # filtro
    d.ret(360, yt - 40, 90, 80, preench="#fff", rx=6)
    d.texto(405, yt - 4, "FILTRO", 10, anc="middle", peso="bold")
    d.texto(405, yt + 12, "disco/areia", 9, anc="middle")
    d.texto(405, yt + 56, "retrolavagem S33", 9, anc="middle", cor=AZUL)
    # transdutor
    xp = 500
    d.linha(xp, yt, xp, yt - 60, w=2)
    d.circ(xp, yt - 72, 12, preench="#fff")
    d.texto(xp, yt - 68, "P", 11, anc="middle", peso="bold")
    d.texto(xp + 18, yt - 84, "transdutor 4–20 mA", 10, peso="bold")
    d.texto(xp + 18, yt - 70, "+ manômetro, após o filtro", 9)
    d.texto(xp + 18, yt - 56, "(registro de 1/4\" para trocar)", 9)
    # painel de solenoides
    d.ret(600, yt + 50, 240, 90, preench="#eef7ee", rx=4)
    d.texto(720, yt + 78, "Painel de solenoides", 11, anc="middle", peso="bold")
    d.texto(720, yt + 94, "S1..S24 (comando hidráulico)", 9, anc="middle")
    d.texto(720, yt + 110, "microtubos → válvulas dos setores", 9, anc="middle")
    d.linha(720, yt + 50, 720, yt, w=1.5, tracejado=True)
    # tanques
    for i in range(3):
        tx = 110 + i * 110
        d.ret(tx, 450, 80, 90, rx=10, preench="#fff")
        d.texto(tx + 40, 480, f"Tanque {i + 1}", 10, anc="middle", peso="bold")
        d.texto(tx + 40, 496, f"agitador K{i + 3}", 9, anc="middle")
        d.texto(tx + 40, 510, f"válvula S{27 + i}", 9, anc="middle", cor=AZUL)
        d.linha(tx + 40, 450, tx + 40, 430, w=2)
    d.linha(150, 430, 370, 430, w=2)
    d.ret(390, 410, 90, 40, preench="#fff", rx=4)
    d.texto(435, 434, "injetora K2", 10, anc="middle")
    d.linha(370, 430, 390, 430, w=2)
    d.linha(480, 430, 520, 430, w=2, cor="#b26a00")
    d.linha(520, 430, 520, 400, w=2, cor="#b26a00")
    d.linha(520, 400, xi, 400, w=2, cor="#b26a00")
    d.linha(xi, 400, xi, yt + 8, w=2, cor="#b26a00")
    d.texto(430, 490, "linha de injeção com válvula de", 9, cor="#b26a00")
    d.texto(430, 503, "retenção + registro até o ponto", 9, cor="#b26a00")
    d.texto(260, 566, "Calda preparada pelo produtor; cada tanque com sua válvula de saída.", 9, anc="middle", cor=CINZA)

    # área externa
    d.ret(940, 100, 500, 500, w=1.2, rx=4, tracejado=True, cor=CINZA)
    d.texto(952, 122, "ÁREA EXTERNA (gramado, sem sombra)", 12, peso="bold")
    d.ret(1060, 200, 90, 90, rx=6, preench="#fff")
    for k in range(5):
        d.linha(1065, 210 + k * 16, 1145, 210 + k * 16, w=1)
    d.texto(1105, 310, "Abrigo de sensores", 11, anc="middle", peso="bold")
    d.texto(1105, 326, "temp./UR RS485 + DS18B20", 9, anc="middle")
    d.texto(1105, 340, "a 1,5–2 m do solo", 9, anc="middle")
    d.circ(1320, 240, 26, preench="#fff")
    d.texto(1320, 245, "☂", 16, anc="middle")
    d.texto(1320, 290, "Pluviômetro", 11, anc="middle", peso="bold")
    d.texto(1320, 306, "boca a 1,5 m, nivelado", 9, anc="middle")
    d.texto(1320, 320, "longe de obstáculos", 9, anc="middle")
    # eletroduto
    d.linha(400, 180, 940, 180, w=2, tracejado=True, cor="#b26a00")
    d.linha(940, 180, 1105, 180, w=2, tracejado=True, cor="#b26a00")
    d.linha(1105, 180, 1105, 200, w=2, tracejado=True, cor="#b26a00")
    d.linha(1105, 180, 1320, 180, w=2, tracejado=True, cor="#b26a00")
    d.linha(1320, 180, 1320, 214, w=2, tracejado=True, cor="#b26a00")
    d.texto(670, 172, "eletroduto enterrado (sinais) · 5 a 10 m", 10, anc="middle", cor="#b26a00")
    # aterramento
    d.terra(500, 140)
    d.linha(400, 140, 500, 140, w=1.6, cor=VERDE)
    d.texto(512, 150, "haste de terra ≤ 10 Ω", 10, cor=VERDE)
    d.terra(1210, 360)
    d.linha(1105, 350, 1210, 350, cor=VERDE)
    d.linha(1210, 350, 1210, 360, cor=VERDE)
    d.texto(1222, 372, "mastro do abrigo aterrado", 10, cor=VERDE)

    # regras de posicionamento
    d.ret(940, 420, 500, 180, rx=6, preench="#fffaf0", cor="#b26a00")
    d.texto(956, 444, "Regras de posicionamento", 11, peso="bold", cor="#b26a00")
    d.nota(956, 466, ["Abrigo: sobre grama, a ≥ 3 m de paredes, longe de telhado,",
                      "  asfalto, bomba e saídas de ar quente; porta virada ao sul.",
                      "Pluviômetro: distância de qualquer obstáculo ≥ 2× a altura",
                      "  dele; boca nivelada, limpar a cada mês.",
                      "Transdutor: depois do filtro e antes do painel de solenoides,",
                      "  na parte de cima do tubo, protegido de golpe de aríete.",
                      "Injeção: antes do filtro, com válvula de retenção na linha."], tam=10.5)
    d.nota(60, 640, ["Altura dos quadros: borda inferior a 1,0 m do piso, porta abrindo sem obstáculo, longe de respingo do cabeçal.",
                     "Quadro de automação ao lado do quadro da bomba: cabo de comando curto (até 3 m) e o TC dentro do quadro da bomba.",
                     "Todos os cabos que saem da casa de bomba passam por DPS de sinal no quadro de automação.",
                     "Fotografe a instalação pronta e anote, no cadastro, a saída de cada setor e o tempo de avanço medido."], tam=11)
    d.salvar(os.path.join(SAIDA, "05_instalacao_cabecal.svg"))


# =====================================================================================
AGUA = "#5b8fc9"
CALDA = "#b26a00"
SINAL = "#777"


def instalacao_completa():
    d = Desenho(1800, 1180, "06 · Instalação completa: da captação ao gotejador (fluxograma, sem escala)",
                "Ordem das peças na linha de água, a estação de fertirrigação e qual saída (S) ou entrada (J) do "
                "controlador comanda ou lê cada parte")
    ym = 520  # linha principal

    # ------------------------------------------------------------ quadros (faixa de cima)
    d.ret(40, 92, 290, 210, preench="#f5e0d9", rx=6)
    d.texto(185, 114, "Quadro de força da bomba (existente)", 12, anc="middle", peso="bold")
    d.nota(56, 138, ["K1 · contator da bomba principal",
                     "Relé térmico e disjuntor-motor da bomba",
                     "RF · relé de falta de fase (ou no quadro novo)",
                     "TC (sensor de corrente) numa fase do motor",
                     "Bloco auxiliar 2NA em K1 (retorno)",
                     "Comando de K1 passa pela seletora",
                     "MAN/0/AUT e pela emergência S0"], tam=10.5)
    d.ret(350, 92, 740, 250, preench="#e8f5e9", rx=6)
    d.texto(720, 114, "Quadro de automação (novo): placa CPU + 1 a 3 placas de 16 relés", 12, anc="middle",
            peso="bold")
    d.texto(370, 138, "SAÍDAS (relés)", 11, peso="bold", cor=AZUL)
    saidas = [("S1..S24", "solenoides das válvulas dos setores"),
              ("S25", "K1 · bomba principal (via seletora, S0 e RF)"),
              ("S26", "K2 · injetora (só liga com K1 ligado)"),
              ("S27..S29", "válvula de saída dos tanques 1, 2, 3"),
              ("S30..S32", "K3..K5 · agitadores dos tanques 1, 2, 3"),
              ("S33", "retrolavagem do filtro")]
    for i, (s, t) in enumerate(saidas):
        d.etiqueta(370, 160 + i * 22, s, anc="start")
        d.texto(450, 163 + i * 22, t, 10.5)
    d.texto(760, 138, "ENTRADAS (placa CPU)", 11, peso="bold", cor=VERDE)
    entradas = [("J3", "transdutor de pressão 4–20 mA"), ("J4", "TC: corrente da bomba"),
                ("J5", "temperatura e UR (RS485)"), ("J6", "DS18B20: temperatura reserva"),
                ("J7", "pluviômetro (báscula)"), ("J8", "retorno de K1 + emergência S0"),
                ("J9/J11", "porta: display, botões, sinaleiros")]
    for i, (j, t) in enumerate(entradas):
        d.etiqueta(760, 160 + i * 22, j, cor=VERDE, preench="#e8f5e9", anc="start")
        d.texto(828, 163 + i * 22, t, 10.5)
    d.linha(330, 200, 350, 200, w=3, cor=CALDA)
    d.texto(340, 318, "220 V + comando de K1 + TC (cabo curto, até 3 m)", 10, anc="middle", cor=CALDA)

    # ------------------------------------------------------------ área externa
    d.ret(1110, 92, 650, 250, w=1.2, rx=6, tracejado=True, cor=CINZA)
    d.texto(1126, 114, "Área externa (gramado, sem sombra, a 5–10 m da casa de bomba)", 12, peso="bold")
    d.ret(1170, 150, 80, 86, rx=6, preench="#fff")
    for k in range(5):
        d.linha(1176, 160 + k * 15, 1244, 160 + k * 15, w=1)
    d.texto(1210, 256, "Abrigo de sensores", 11, anc="middle", peso="bold")
    d.texto(1210, 271, "temp./UR RS485 + DS18B20", 9.5, anc="middle")
    d.etiqueta(1290, 176, "J5", cor=VERDE, preench="#e8f5e9")
    d.etiqueta(1290, 200, "J6", cor=VERDE, preench="#e8f5e9")
    d.circ(1430, 190, 26, preench="#fff")
    d.texto(1430, 196, "☂", 16, anc="middle")
    d.texto(1430, 236, "Pluviômetro", 11, anc="middle", peso="bold")
    d.texto(1430, 251, "boca a 1,5 m, nivelado", 9.5, anc="middle")
    d.etiqueta(1480, 168, "J7", cor=VERDE, preench="#e8f5e9")
    d.terra(1600, 228)
    d.linha(1210, 236, 1210, 300, w=1.4, cor=VERDE)
    d.linha(1210, 300, 1600, 300, w=1.4, cor=VERDE)
    d.linha(1600, 300, 1600, 244, w=1.4, cor=VERDE)
    d.texto(1614, 262, "mastro e haste", 10, cor=VERDE)
    d.texto(1614, 276, "na malha de terra", 10, cor=VERDE)
    d.linha(1090, 193, 1170, 193, w=2, tracejado=True, cor=SINAL)
    d.texto(1130, 332, "eletroduto enterrado só de sinais (RS485, 1-Wire, pluviômetro)", 10, anc="middle",
            cor=SINAL)

    # ------------------------------------------------------------ captação e bomba
    d.ret(50, 410, 150, 240, w=1.8, preench="#fff", rx=4)
    d.ret(52, 470, 146, 178, w=0, preench="#d9e8f7", rx=3)
    d.texto(125, 432, "Captação", 12, anc="middle", peso="bold")
    d.texto(125, 448, "represa, poço ou caixa", 9.5, anc="middle")
    d.linha(150, 610, 150, ym, w=7, cor=AGUA)
    d.ret(138, 610, 24, 18, w=1.4, preench="#fff")
    for k in range(4):
        d.linha(141 + k * 6, 612, 141 + k * 6, 626, w=0.8)
    d.texto(170, 625, "crivo + válvula de pé", 9.5)
    d.linha(150, ym, 248, ym, w=7, cor=AGUA)
    d.bomba(270, ym, rot="B1 · bomba principal")
    d.etiqueta(270, ym - 48, "S25 → K1")
    d.etiqueta(270, ym + 62, "J4 TC", cor=VERDE, preench="#e8f5e9")
    d.etiqueta(270, ym + 84, "J8 retorno", cor=VERDE, preench="#e8f5e9")
    d.linha(270, 302, 270, ym - 60, w=1.4, tracejado=True, cor=CALDA)

    # ------------------------------------------------------------ cabeçal (linha principal)
    x = 292
    d.linha(x, ym, 1040, ym, w=7, cor=AGUA)
    d.valvula(335, ym, "retencao", "retenção")
    d.valvula(385, ym, "registro", "registro")
    d.manometro(425, ym, "PI")
    d.manometro(462, ym, "V")
    d.texto(462, ym - 64, "ventosa", 9.5, anc="middle")
    d.filtro(500, ym, 86, 74, "Filtro de areia")
    d.valvula(543, ym + 82, "solenoide", vertical=True)
    d.linha(543, ym + 37, 543, ym + 71, w=3, cor=AGUA)
    d.linha(543, ym + 93, 543, ym + 118, w=3, cor=AGUA)
    d.seta(543, ym + 122, 2, cor=AGUA)
    d.etiqueta(528, ym + 86, "S33 retrolavagem", anc="end")
    d.texto(556, ym + 140, "dreno", 9.5, cor="#333")
    xi = 640
    d.circ(xi, ym, 9, w=0, preench=CALDA)
    d.texto(xi, ym - 18, "injeção", 10.5, anc="middle", peso="bold", cor=CALDA)
    d.filtro(680, ym, 86, 74, "Filtro de disco/tela", "120 mesh, depois da injeção")
    d.manometro(806, ym, "P", cor=VERDE, preench="#e8f5e9")
    d.etiqueta(806, ym - 64, "J3 4–20 mA", cor=VERDE, preench="#e8f5e9")
    d.manometro(850, ym, "PI")
    d.texto(828, ym + 26, "transdutor + manômetro", 9.5, anc="middle")
    d.texto(828, ym + 39, "(registro de 1/4\")", 9.5, anc="middle")
    for xx in (220, 600, 960):
        d.seta(xx, ym, 1, cor="#fff", tam=5)

    # ------------------------------------------------------------ estação de fertirrigação
    d.ret(236, 668, 704, 396, w=1.2, rx=8, tracejado=True, cor=CALDA)
    d.texto(252, 690, "Estação de fertirrigação (coberta, piso com bacia de contenção)", 12, peso="bold",
            cor=CALDA)
    # água limpa para o preparo da calda (derivação depois do filtro de disco)
    d.ponto(900, ym)
    d.linha(900, ym, 900, 706, w=2.4, cor=AGUA)
    d.valvula(900, 640, "registro", vertical=True)
    d.texto(918, 644, "registro", 9.5)
    d.linha(900, 706, 350, 706, w=2.4, cor=AGUA)
    d.texto(890, 722, "água limpa para o preparo", 9.5, anc="end", cor=AZUL)
    tanques = [(270, "Tanque 1", "S27", "S30 → K3"), (390, "Tanque 2", "S28", "S31 → K4"),
               (510, "Tanque 3", "S29", "S32 → K5")]
    for tx, nome, sv, sa in tanques:
        d.tanque(tx, 790, 90, 110, agitador=True)
        d.texto(tx + 45, 812, nome, 11, anc="middle", peso="bold")
        d.etiqueta(tx + 40, 736, sa)
        d.linha(tx + 80, 706, tx + 80, 790, w=1.6, cor=AGUA)
        d.valvula(tx + 80, 760, "esfera", vertical=True, tam=7)
        d.linha(tx + 45, 900, tx + 45, 939, w=3, cor=CALDA)
        d.valvula(tx + 45, 950, "solenoide", vertical=True)
        d.etiqueta(tx + 36, 990, sv, anc="end")
        d.linha(tx + 45, 961, tx + 45, 1010, w=3, cor=CALDA)
    d.linha(315, 1010, 690, 1010, w=3, cor=CALDA)
    d.filtro(690, 1010, 40, 34)
    d.texto(710, 1043, "tela 120 mesh", 9.5, anc="middle")
    d.linha(730, 1010, 780, 1010, w=3, cor=CALDA)
    d.bomba(800, 1010, r=20)
    d.texto(800, 1048, "Injetora", 11, anc="middle", peso="bold")
    d.linha(820, 1010, 860, 1010, w=3, cor=CALDA)
    d.etiqueta(868, 1030, "S26 → K2", anc="start")
    d.linha(860, 1010, 860, 960, w=3, cor=CALDA)
    d.linha(860, 960, xi, 960, w=3, cor=CALDA)
    d.linha(xi, 960, xi, ym + 9, w=3, cor=CALDA)
    d.valvula(xi, 905, "retencao", vertical=True, cor=CALDA)
    d.texto(xi + 16, 909, "retenção", 9.5, cor=CALDA)
    d.valvula(xi, 860, "registro", vertical=True, cor=CALDA)
    d.texto(xi + 26, 864, "registro", 9.5, cor=CALDA)
    d.seta(xi, 790, -2, cor=CALDA)
    d.texto(xi + 14, 794, "linha de injeção", 9.5, cor=CALDA)
    d.nota(252, 1084, ["Ordem de cada aplicação: água (avanço) → agitador liga antes → injetora + válvula do tanque "
                       "→ limpeza só com água.",
                       "Injetora com pressão maior que a da linha; a calda nunca volta: retenção na linha de "
                       "injeção e registro para manutenção.",
                       "Filtro de areia só com água de represa ou rio; com água de poço, basta o filtro de disco."],
           tam=10.5, cor=CALDA)

    # ------------------------------------------------------------ setores
    d.linha(1040, ym, 1100, ym, w=7, cor=AGUA)
    d.linha(1100, 430, 1100, 940, w=7, cor=AGUA)
    d.texto(1100, 418, "Cabeçal dos setores", 11.5, anc="middle", peso="bold")
    setores = [(470, "S1", "Setor 1"), (590, "S2", "Setor 2"), (710, "S3", "Setor 3"), (890, "S24", "Setor 24")]
    for y, s, nome in setores:
        d.linha(1100, y, 1240, y, w=4, cor=AGUA)
        d.valvula(1150, y, "solenoide")
        d.etiqueta(1150, y + 30, s)
        d.ret(1240, y - 40, 400, 80, w=1.4, preench="#f3f8ef", rx=4)
        for k in range(5):
            yy = y - 30 + k * 15
            d.linha(1240, yy, 1610, yy, w=1.2, cor="#4f8a3a")
            for gx in range(1270, 1600, 40):
                d.circ(gx, yy, 1.8, w=0, preench="#4f8a3a")
        d.texto(1440, y - 46, f"{nome} · linhas de gotejadores", 10.5, anc="middle", peso="bold")
        d.valvula(1625, y, "registro", tam=7)
        d.texto(1645, y + 4, "final de linha", 9.5)
    d.texto(1440, 800, "⋮", 26, anc="middle")
    d.texto(1440, 830, "até 24 setores (S1..S24), um de cada vez", 10.5, anc="middle")

    # ------------------------------------------------------------ legenda
    lx, ly = 1180, 975
    d.ret(lx, ly, 580, 132, rx=6, preench="#fafafa", cor="#999")
    d.texto(lx + 14, ly + 20, "Legenda", 11, peso="bold")
    d.linha(lx + 20, ly + 42, lx + 70, ly + 42, w=7, cor=AGUA)
    d.texto(lx + 80, ly + 46, "água", 10)
    d.linha(lx + 20, ly + 66, lx + 70, ly + 66, w=3, cor=CALDA)
    d.texto(lx + 80, ly + 70, "calda (fertilizante)", 10)
    d.linha(lx + 20, ly + 90, lx + 70, ly + 90, w=2, tracejado=True, cor=SINAL)
    d.texto(lx + 80, ly + 94, "cabo de sinal / comando", 10)
    d.valvula(lx + 250, ly + 42, "registro", tam=8)
    d.texto(lx + 266, ly + 46, "registro", 10)
    d.valvula(lx + 250, ly + 74, "retencao", tam=8)
    d.texto(lx + 266, ly + 78, "retenção", 10)
    d.valvula(lx + 250, ly + 108, "solenoide", tam=8)
    d.texto(lx + 266, ly + 112, "válvula solenoide", 10)
    d.etiqueta(lx + 420, ly + 44, "S25")
    d.texto(lx + 444, ly + 47, "saída do relé", 10)
    d.etiqueta(lx + 420, ly + 72, "J3", cor=VERDE, preench="#e8f5e9")
    d.texto(lx + 444, ly + 75, "entrada da placa CPU", 10)
    d.manometro(lx + 420, ly + 124, "P", h=8)
    d.texto(lx + 444, ly + 108, "instrumento", 10)
    d.salvar(os.path.join(SAIDA, "06_instalacao_completa.svg"))


def sequencia_fertirrigacao():
    d = Desenho(1500, 760, "07 · Sequência das saídas numa fertirrigação (setor 1 com calda do tanque 1, depois setor 2)",
                "O que o controlador liga e desliga, nessa ordem; os tempos são do cadastro (avanço, injeção, limpeza, "
                "agitação antes)")
    x0, x1 = 300, 1440
    linhas = [("S1 · válvula do setor 1", AZUL), ("S25 · bomba principal (K1)", AZUL),
              ("S30 · agitador do tanque 1 (K3)", CALDA), ("S26 · injetora (K2)", CALDA),
              ("S27 · válvula do tanque 1", CALDA), ("S2 · válvula do setor 2", AZUL),
              ("S33 · retrolavagem", CINZA)]
    y0, dy = 150, 62
    # fases do setor 1
    fases = [(300, 640, "ÁGUA (avanço)", "#e8f0fb"), (640, 900, "INJEÇÃO", "#fdecd5"),
             (900, 1120, "LIMPEZA (só água)", "#e8f0fb"), (1120, 1440, "SETOR 2 (só água)", "#eef7ee")]
    for a, b, t, c in fases:
        d.ret(a, 92, b - a, 36, w=1, preench=c, cor="#999")
        d.texto((a + b) / 2, 115, t, 11.5, anc="middle", peso="bold")
        d.linha(a, 128, a, y0 + dy * len(linhas) - 30, w=0.8, tracejado=True, cor="#aaa")
    for i, (nome, cor) in enumerate(linhas):
        y = y0 + i * dy
        d.texto(40, y + 4, nome, 11.5, peso="bold")
        d.linha(x0, y + 12, x1, y + 12, w=0.8, cor="#ccc")

    def barra(i, a, b, cor, t=""):
        y = y0 + i * dy
        d.ret(a, y - 10, b - a, 22, w=0, preench=cor, rx=3)
        if t:
            d.texto((a + b) / 2, y + 5, t, 10, anc="middle", cor="#fff", peso="bold")

    barra(0, 300, 1160, AZUL, "aberta: avanço + injeção + limpeza")
    barra(1, 300, 1440, AZUL, "ligada enquanto houver setor aberto")
    barra(2, 560, 900, CALDA, "liga X min antes da injeção")
    barra(3, 640, 900, CALDA, "só com pressão na faixa")
    barra(4, 640, 900, CALDA, "abre junto")
    barra(5, 1120, 1440, AZUL, "abre antes de S1 fechar")
    barra(6, 1300, 1360, CINZA, "")
    # anotações
    d.texto(306, y0 + dy - 22, "bomba liga junto com a válvula do setor (nunca contra tudo fechado)", 9.5, cor="#333")
    d.texto(560, y0 + 2 * dy + 26, "agitação antes (padrão 5 min)", 9.5, cor=CALDA)
    d.texto(904, y0 + 3 * dy + 4, "→ fora da faixa por 2 s: para a injeção e vai para a limpeza", 9.5, cor=CALDA)
    d.texto(1124, y0 + 5 * dy + 26, "troca sem golpe de aríete: as duas abertas por alguns segundos", 9.5, cor="#333")
    d.texto(1290, y0 + 6 * dy + 26, "a cada X horas de bomba (se configurada)", 9.5, cor=CINZA)
    d.nota(40, 640, ["Intertravamentos: bomba só liga com algum setor aberto; injetora, válvulas dos tanques e "
                     "retrolavagem só com a bomba ligada (no software) e K2 só com K1 ligado (no quadro).",
                     "Emergência S0 ou falta de fase: tudo desliga na hora. Queda de energia no meio da injeção: o "
                     "setor refaz o avanço e injeta só o que faltava.",
                     "Fim da fila: a bomba desliga primeiro e a última válvula fecha alguns segundos depois "
                     "(alivia a pressão da linha)."], tam=11)
    d.salvar(os.path.join(SAIDA, "07_sequencia_fertirrigacao.svg"))


def fluxo_montagem():
    d = Desenho(1500, 1000, "08 · Fluxo de montagem: da compra à entrega (cada etapa só começa com o teste da anterior ok)",
                "Detalhes em docs/MONTAGEM.md · placas em hardware/README.md · quadro em docs/QUADRO.md · campo em "
                "docs/INSTALACAO.md")
    etapas = [
        ("1 · Levantamento", ["rede, bomba, filtro, tanques,", "solenoides, setores", "(INSTALACAO §1)"],
         "lista de material fechada"),
        ("2 · Compra", ["placas (Gerber + BOM),", "quadro, hidráulica,", "sensores e cabos"], "tudo conferido na nota"),
        ("3 · Placas", ["fabricação e montagem;", "verniz só depois do teste"], "TP1..TP4: 24 / 5 / 3,3 V; watchdog"),
        ("4 · Firmware", ["USB-C da placa (J12):", "atualizar_usb.bat do pacote"],
         "rede Irriga-XXXX no celular"),
        ("5 · Quadro na oficina", ["caixa, trilhos, fontes, placas,", "porta (J9, J11), rádio (J13)"],
         "isolação, emergência, seletora"),
        ("6 · Cabeçal hidráulico", ["captação, bomba, retenção,", "filtros, injeção, transdutor"],
         "teste de pressão sem vazamento"),
        ("7 · Fertirrigação", ["bacia, tanques, agitadores,", "válvulas, tela, injetora"], "injetora vence a pressão"),
        ("8 · Campo", ["válvulas e solenoides dos", "setores, gotejo, finais"], "cada setor abre e fecha"),
        ("9 · Elétrica no local", ["haste ≤ 10 Ω, eletrodutos,", "comando de K1, TC, DPS"], "falta de fase derruba K1"),
        ("10 · Sensores", ["abrigo, pluviômetro,", "DS18B20, transdutor"], "leituras coerentes na aba Agora"),
        ("11 · Comissionamento", ["13 passos da", "INSTALACAO §6"], "fertirrigação com água limpa"),
        ("12 · Entrega", ["etiqueta do Wi-Fi, produtor", "treinado, cadastro salvo"], "visita após 2 semanas"),
    ]
    cols, w, h = 4, 300, 170
    gx, gy = 70, 100
    dx, dy = 355, 260
    pos = []
    for k, (t, linhas_, teste) in enumerate(etapas):
        r, c = divmod(k, cols)
        if r % 2 == 1:
            c = cols - 1 - c
        x, y = gx + c * dx, gy + r * dy
        pos.append((x, y))
        cor = "#eef4fb" if k < 5 else ("#fdf3e6" if k < 8 else "#eef7ee")
        d.ret(x, y, w, h, preench=cor, rx=8)
        d.texto(x + w / 2, y + 26, t, 14, anc="middle", peso="bold")
        for i, l in enumerate(linhas_):
            d.texto(x + w / 2, y + 52 + i * 17, l, 11.5, anc="middle", cor="#333")
        d.ret(x + 12, y + h - 46, w - 24, 34, preench="#fff", cor=VERDE, rx=6)
        d.texto(x + w / 2, y + h - 24, "✓ " + teste, 11, anc="middle", peso="bold", cor=VERDE)
    for k in range(len(pos) - 1):
        (xa, ya), (xb, yb) = pos[k], pos[k + 1]
        if ya == yb:
            if xb > xa:
                d.linha(xa + w, ya + h / 2, xb - 8, yb + h / 2, w=2.2)
                d.seta(xb - 6, yb + h / 2, 1, cor="#111", tam=7)
            else:
                d.linha(xa, ya + h / 2, xb + w + 8, yb + h / 2, w=2.2)
                d.seta(xb + w + 6, yb + h / 2, -1, cor="#111", tam=7)
        else:
            d.linha(xa + w / 2, ya + h, xb + w / 2, yb - 8, w=2.2)
            d.seta(xb + w / 2, yb - 6, 2, cor="#111", tam=7)
    d.texto(70, 905, "Azul: oficina (pode ser feito antes de ir à propriedade) · laranja: obra hidráulica · "
                     "verde: no local, com o sistema completo.", 11.5, cor="#333")
    d.texto(70, 925, "As etapas 6 a 8 podem andar em paralelo com 3 a 5 se a obra hidráulica for de outra equipe.",
            11.5, cor="#333")
    d.salvar(os.path.join(SAIDA, "08_fluxo_montagem.svg"))


if __name__ == "__main__":
    os.makedirs(SAIDA, exist_ok=True)
    alimentacao()
    comando_bomba()
    ligacoes_campo()
    layout_quadro()
    instalacao_cabecal()
    instalacao_completa()
    sequencia_fertirrigacao()
    fluxo_montagem()
    print("ok")
